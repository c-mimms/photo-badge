package photobadge.app

import android.annotation.SuppressLint
import android.content.ContentValues
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ImageFormat
import android.graphics.Matrix
import android.graphics.Paint
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CaptureRequest
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.media.Image
import android.media.ImageReader
import android.media.MediaActionSound
import android.os.Environment
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.provider.MediaStore
import android.util.Log
import android.util.Size
import android.view.OrientationEventListener
import android.view.View
import android.widget.FrameLayout
import android.widget.TextView
import photobadge.CameraFrame
import photobadge.SIDE
import photobadge.Viewfinder
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.atomic.AtomicBoolean

/** One camera of the phone. onFrame runs on the camera's thread, and onPhoto gets a whole JPEG file. */
class Camera(context: Context, front: Boolean, private val onFrame: (Bitmap) -> Unit, private val onPhoto: (ByteArray) -> Unit, private val onProblem: () -> Unit) {
    private val manager = context.getSystemService(CameraManager::class.java)
    private val id = manager.cameraIdList.let { all -> all.find { isFront(it) == front } ?: all.firstOrNull() } ?: throw IOException("This phone has no camera.")
    private val facts = manager.getCameraCharacteristics(id)
    private val facesPerson = isFront(id)
    private val sensorTurn = facts.get(CameraCharacteristics.SENSOR_ORIENTATION)!!
    private val sizes = facts.get(CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP)!!
    private val thread = HandlerThread("camera").apply { start() }
    private val handler = Handler(thread.looper)
    private val live = sizes.getOutputSizes(ImageFormat.YUV_420_888).filter { minOf(it.width, it.height) >= SIDE }.minBy(::pixels)
        .let { ImageReader.newInstance(it.width, it.height, ImageFormat.YUV_420_888, 3) }
    private val photo = sizes.getOutputSizes(ImageFormat.JPEG).maxBy(::pixels)
        .let { ImageReader.newInstance(it.width, it.height, ImageFormat.JPEG, 2) }
    private var device: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    private var closed = false

    /** How far the phone is turned clockwise from upright: 0, 90, 180 or 270. */
    @Volatile var phoneTurn = 0

    private val turn get() = (sensorTurn + (if (facesPerson) -phoneTurn else phoneTurn) + 360) % 360

    private fun isFront(id: String) = manager.getCameraCharacteristics(id).get(CameraCharacteristics.LENS_FACING) == CameraCharacteristics.LENS_FACING_FRONT

    private fun pixels(size: Size) = size.width * size.height

    @SuppressLint("MissingPermission")
    fun open() {
        live.setOnImageAvailableListener({ reader -> reader.acquireLatestImage()?.use { onFrame(picture(it)) } }, handler)
        photo.setOnImageAvailableListener({ reader ->
            reader.acquireNextImage()?.use { image -> onPhoto(image.planes[0].buffer.let { data -> ByteArray(data.remaining()).also(data::get) }) }
        }, handler)
        manager.openCamera(id, object : CameraDevice.StateCallback() {
            override fun onOpened(camera: CameraDevice) {
                device = camera
                if (closed) camera.close() else start(camera)
            }
            override fun onDisconnected(camera: CameraDevice) = fail(camera, "taken by another app")
            override fun onError(camera: CameraDevice, error: Int) = fail(camera, "error $error")
        }, handler)
    }

    private fun fail(camera: CameraDevice, why: String) {
        Log.e(TAG, "camera: $why")
        camera.close()
        if (!closed) onProblem()
    }

    private fun start(camera: CameraDevice) {
        val outputs = listOf(live, photo).map { OutputConfiguration(it.surface) }
        camera.createCaptureSession(SessionConfiguration(SessionConfiguration.SESSION_REGULAR, outputs, handler::post, object : CameraCaptureSession.StateCallback() {
            override fun onConfigured(fresh: CameraCaptureSession) {
                if (closed) return
                try {
                    fresh.setRepeatingRequest(request(camera, CameraDevice.TEMPLATE_PREVIEW, live).build(), null, handler)
                    session = fresh
                } catch (e: Exception) {
                    fail(camera, "stopped while starting: $e")
                }
            }
            override fun onConfigureFailed(fresh: CameraCaptureSession) = fail(camera, "refused its settings")
        }))
    }

    private fun request(camera: CameraDevice, template: Int, target: ImageReader) = camera.createCaptureRequest(template).apply {
        addTarget(target.surface)
        val focus = facts.get(CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES) ?: intArrayOf()
        if (CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_PICTURE in focus) set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_PICTURE)
    }

    fun takePhoto() = handler.post {
        val now = session ?: return@post
        try {
            val still = request(now.device, CameraDevice.TEMPLATE_STILL_CAPTURE, photo)
            still.set(CaptureRequest.JPEG_ORIENTATION, turn)
            still.set(CaptureRequest.JPEG_QUALITY, 95)
            now.capture(still.build(), null, handler)
        } catch (e: Exception) {
            Log.e(TAG, "photo", e)
            onProblem()
        }
    }

    private fun picture(image: Image): Bitmap {
        val (y, u, v) = image.planes.map { plane -> ByteArray(plane.buffer.remaining()).also(plane.buffer::get) }
        val frame = CameraFrame(image.width, image.height, y, image.planes[0].rowStride, u, v, image.planes[1].rowStride, image.planes[1].pixelStride)
        return Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888).apply {
            setPixels(frame.square(SIDE, turn, facesPerson), 0, SIDE, 0, 0, SIDE, SIDE)
        }
    }

    fun close() {
        handler.post {
            closed = true
            device?.close()
            live.close()
            photo.close()
            thread.quitSafely()
        }
    }
}

/** Shows the camera on the badge. A tap on the badge takes the photo. */
class CameraScreen(private val activity: MainActivity) {
    private val session = activity.session
    private val viewfinder = Viewfinder(activity.assets.open("programs/viewfinder.bin").use { it.readBytes() })
    private val sending = AtomicBoolean()
    private val sound = MediaActionSound().apply { load(MediaActionSound.SHUTTER_CLICK) }
    private var camera: Camera? = null
    private var front = false
    private var timer = false
    private var taken = 0

    @Volatile private var touching = false
    @Volatile private var countTo = 0L
    @Volatile private var retryAt = 0L
    @Volatile private var result: Bitmap? = null
    @Volatile private var resultUntil = 0L

    private val finder = PictureView(activity).apply { keepScreenOn = true }
    private val says = activity.label("Tap the badge to take a photo.", 16f)
    private val timerButton: TextView = activity.button("Timer off") { timer = !timer; showTimer() }

    /** Android says GONE when this screen closes and when the whole app goes out of sight. */
    private val watcher = object : FrameLayout(activity) {
        override fun onWindowVisibilityChanged(visibility: Int) {
            super.onWindowVisibilityChanged(visibility)
            if (visibility == View.VISIBLE) open() else close()
        }
    }.apply { addView(finder) }

    private val level = object : OrientationEventListener(activity) {
        override fun onOrientationChanged(degrees: Int) {
            if (degrees == ORIENTATION_UNKNOWN) return
            val near = (degrees + 45) / 90 * 90 % 360
            val off = kotlin.math.abs(degrees - (camera?.phoneTurn ?: 0)).let { minOf(it, 360 - it) }
            if (off > 55) turnTo(near)
        }
    }

    val view = activity.column(
        watcher,
        says,
        activity.button("Take photo", main = true) { press() },
        activity.row(
            activity.button("Switch camera") { front = !front; close(leaving = false); open() },
            timerButton,
        ),
        activity.label("The badge shows the middle of the picture. The saved photo shows more. You find it in your gallery, in the album Photo Badge.", 13f, QUIET),
    ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }

    private fun open() {
        if (camera != null) return
        session.onInput = ::input
        viewfinder.startOver()
        try {
            camera = Camera(activity, front, ::frame, ::save) { post { activity.error("The camera stopped. Another app may be using it.") } }.also { it.open() }
        } catch (e: Exception) {
            Log.e(TAG, "camera", e)
            activity.error("The camera does not work: ${e.message}")
        }
        turnTo(0)
        level.enable()
    }

    private fun close(leaving: Boolean = true) {
        val open = camera ?: return
        level.disable()
        camera = null
        countTo = 0
        open.close()
        if (!leaving) return
        session.onInput = { _, _ -> }
        if (session.state == Session.State.ON) session.act { it.command(0x44, byteArrayOf(1)) }
    }

    private fun post(work: () -> Unit) = session.worker.ui(work = work)

    /** The badge always shows the picture upright. The phone's own view turns with the phone. */
    private fun turnTo(degrees: Int) {
        camera?.phoneTurn = degrees
        finder.rotation = -degrees.toFloat()
    }

    /** A button also makes the badge leave the camera picture, so that has to start over. */
    private fun input(command: Int, data: ByteArray) {
        if (command == 0x81) {
            val down = data.size > 4 && data[4].toInt() != 0
            if (down && !touching) post(::press)
            touching = down
        } else {
            session.worker.post { viewfinder.startOver() }
            if (data.firstOrNull()?.toInt() == CLICK) post(::press)
        }
    }

    private fun press() {
        val open = camera ?: return
        if (countTo != 0L) return
        if (!timer) return shoot(open)
        countTo = SystemClock.uptimeMillis() + 3000
        session.worker.ui(3000) {
            countTo = 0
            if (camera === open) shoot(open)
        }
    }

    private fun shoot(open: Camera) {
        sound.play(MediaActionSound.SHUTTER_CLICK)
        result = Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888).apply { eraseColor(Color.WHITE) }
        resultUntil = SystemClock.uptimeMillis() + 150
        open.takePhoto()
    }

    private fun showTimer() {
        timerButton.text = if (timer) "Timer 3 seconds" else "Timer off"
    }

    private fun frame(seen: Bitmap) {
        val now = SystemClock.uptimeMillis()
        val left = countTo - now
        val shown = when {
            now < resultUntil -> result ?: seen
            countTo != 0L && left > 0 -> seen.also { count(it, (left / 1000 + 1).toInt()) }
            else -> seen
        }
        post {
            if (camera == null) return@post
            finder.picture = shown
            send(shown)
        }
    }

    /** Skips pictures while the badge is still busy with the last one. */
    private fun send(picture: Bitmap) {
        if (session.state != Session.State.ON || SystemClock.uptimeMillis() < retryAt || !sending.compareAndSet(false, true)) return
        session.act { badge ->
            try {
                if (camera != null) viewfinder.show(badge, small(picture))
            } catch (e: IOException) {
                retryAt = SystemClock.uptimeMillis() + 2000
                throw e
            } finally {
                sending.set(false)
            }
        }
    }

    private fun count(picture: Bitmap, number: Int) {
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = Color.WHITE
            textSize = 200f
            textAlign = Paint.Align.CENTER
            setShadowLayer(12f, 0f, 0f, Color.BLACK)
        }
        Canvas(picture).drawText("$number", SIDE / 2f, SIDE / 2f + 72, paint)
    }

    private var quality = 70

    /** About 5 KB, so that Bluetooth can carry several pictures a second. */
    private fun small(picture: Bitmap): ByteArray {
        val half = Bitmap.createScaledBitmap(picture, Viewfinder.SIZE, Viewfinder.SIZE, true)
        while (true) {
            val jpeg = ByteArrayOutputStream().also { half.compress(Bitmap.CompressFormat.JPEG, quality, it) }.toByteArray().let(Viewfinder::lean)
            if (jpeg.size > 5500 && quality > 30) quality -= 5 else if (jpeg.size < 4000 && quality < 85) quality += 5
            if (jpeg.size <= ONE_MESSAGE || quality <= 30) return jpeg
        }
    }

    private fun save(jpeg: ByteArray) {
        try {
            val name = SimpleDateFormat("yyyyMMdd_HHmmss_SSS", Locale.US).format(Date())
            val about = ContentValues().apply {
                put(MediaStore.Images.Media.DISPLAY_NAME, "BADGE_$name.jpg")
                put(MediaStore.Images.Media.MIME_TYPE, "image/jpeg")
                put(MediaStore.Images.Media.RELATIVE_PATH, "${Environment.DIRECTORY_PICTURES}/Photo Badge")
                put(MediaStore.Images.Media.IS_PENDING, 1)
            }
            val files = activity.contentResolver
            val uri = files.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, about) ?: throw IOException("no place for it")
            (files.openOutputStream(uri) ?: throw IOException("no file")).use { it.write(jpeg) }
            files.update(uri, ContentValues().apply { put(MediaStore.Images.Media.IS_PENDING, 0) }, null, null)
            result = middle(jpeg)
            resultUntil = SystemClock.uptimeMillis() + 1500
            post {
                taken++
                says.text = if (taken == 1) "Saved 1 photo. Tap the badge for the next one." else "Saved $taken photos. Tap the badge for the next one."
            }
        } catch (e: Exception) {
            Log.e(TAG, "save", e)
            post { activity.error("The photo could not be saved.") }
        }
    }

    private fun middle(jpeg: ByteArray): Bitmap {
        val turn = when (android.media.ExifInterface(jpeg.inputStream()).getAttributeInt(android.media.ExifInterface.TAG_ORIENTATION, 1)) { 6 -> 90; 3 -> 180; 8 -> 270; else -> 0 }
        val size = BitmapFactory.Options().apply { inJustDecodeBounds = true }.also { BitmapFactory.decodeByteArray(jpeg, 0, jpeg.size, it) }
        val rough = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.size, BitmapFactory.Options().apply { inSampleSize = maxOf(1, minOf(size.outWidth, size.outHeight) / SIDE) })
        val side = minOf(rough.width, rough.height)
        val scale = SIDE.toFloat() / side
        val square = Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888)
        val place = Matrix().apply {
            setTranslate(-rough.width / 2f, -rough.height / 2f)
            postRotate(turn.toFloat())
            postScale(scale, scale)
            postTranslate(SIDE / 2f, SIDE / 2f)
        }
        Canvas(square).drawBitmap(rough, place, Paint(Paint.FILTER_BITMAP_FLAG))
        return square
    }

    private companion object {
        const val CLICK = 1
        const val ONE_MESSAGE = 8184
    }
}

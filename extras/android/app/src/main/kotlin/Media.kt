package photobadge.app

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ColorSpace
import android.graphics.ImageDecoder
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Typeface
import android.media.MediaMetadataRetriever
import android.net.Uri
import photobadge.SIDE
import java.io.IOException
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.sqrt

fun loadPhoto(context: Context, uri: Uri): Bitmap =
    ImageDecoder.decodeBitmap(ImageDecoder.createSource(context.contentResolver, uri)) { decoder, info, _ ->
        decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
        decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB))
        val scale = 2048f / max(info.size.width, info.size.height)
        if (scale < 1) decoder.setTargetSize(max(1, (info.size.width * scale).roundToInt()), max(1, (info.size.height * scale).roundToInt()))
    }

/** crop maps the picture onto the 360 by 360 screen. Drawing large and halving keeps fine detail from flickering. */
fun cropped(picture: Bitmap, crop: Matrix, halvings: Int): Bitmap {
    val factor = 1 shl halvings
    var out = Bitmap.createBitmap(SIDE * factor, SIDE * factor, Bitmap.Config.ARGB_8888)
    val canvas = Canvas(out)
    canvas.drawColor(Color.BLACK)
    canvas.scale(factor.toFloat(), factor.toFloat())
    canvas.drawBitmap(picture, crop, Paint(Paint.FILTER_BITMAP_FLAG))
    repeat(halvings) { out = Bitmap.createScaledBitmap(out, out.width / 2, out.height / 2, true) }
    return out
}

fun Bitmap.toRgb(): ByteArray {
    val pixels = IntArray(SIDE * SIDE)
    getPixels(pixels, 0, SIDE, 0, 0, SIDE, SIDE)
    val out = ByteArray(pixels.size * 3)
    pixels.forEachIndexed { i, p ->
        out[i * 3] = (p shr 16).toByte()
        out[i * 3 + 1] = (p shr 8).toByte()
        out[i * 3 + 2] = p.toByte()
    }
    return out
}

class Video(context: Context, uri: Uri) : AutoCloseable {
    private val reader = MediaMetadataRetriever().apply { setDataSource(context, uri) }
    val lengthMs = number(MediaMetadataRetriever.METADATA_KEY_DURATION)
    private val width = number(MediaMetadataRetriever.METADATA_KEY_VIDEO_WIDTH)
    private val height = number(MediaMetadataRetriever.METADATA_KEY_VIDEO_HEIGHT)

    init {
        if (lengthMs <= 0 || width <= 0 || height <= 0) throw IOException("This video cannot be read.")
    }

    private fun number(key: Int) = reader.extractMetadata(key)?.toIntOrNull() ?: 0

    fun frame(atMs: Int): Bitmap? {
        val scale = minOf(1f, 1280f / max(width, height))
        val turned = number(MediaMetadataRetriever.METADATA_KEY_VIDEO_ROTATION) % 180 != 0
        val w = max(1, ((if (turned) height else width) * scale).roundToInt())
        val h = max(1, ((if (turned) width else height) * scale).roundToInt())
        return reader.getScaledFrameAtTime(atMs * 1000L, MediaMetadataRetriever.OPTION_CLOSEST, w, h)
            ?.let { if (it.config == Bitmap.Config.ARGB_8888) it else it.copy(Bitmap.Config.ARGB_8888, false) }
    }

    override fun close() = reader.release()
}

/** Fits the words inside the round screen. */
fun textPicture(text: String, back: Int): Bitmap {
    val out = Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888)
    val canvas = Canvas(out)
    canvas.drawColor(back)
    val lines = text.trim().lines()
    val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = if (Color.luminance(back) > 0.35f) Color.BLACK else Color.WHITE
        typeface = Typeface.create("sans-serif-black", Typeface.NORMAL)
        textAlign = Paint.Align.CENTER
        textSize = 100f
    }
    val radius = lines.indices.maxOf { i ->
        val half = paint.measureText(lines[i]) / 2
        val away = maxOf(kotlin.math.abs(i - lines.size / 2f), kotlin.math.abs(i + 1 - lines.size / 2f)) * 105
        sqrt(half * half + away * away)
    }
    paint.textSize = minOf(150f, 100f * (SIDE / 2 - 14) / radius)
    val step = paint.textSize * 1.05f
    val middle = SIDE / 2 - (paint.ascent() + paint.descent()) / 2
    lines.forEachIndexed { i, line -> canvas.drawText(line, SIDE / 2f, middle + (i - (lines.size - 1) / 2f) * step, paint) }
    return out
}

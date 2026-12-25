package photobadge.app

import android.bluetooth.BluetoothDevice
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.Log
import photobadge.Badge
import photobadge.Busy
import photobadge.Closed
import photobadge.Codec
import photobadge.Item
import photobadge.Kind
import photobadge.Library
import photobadge.Mode
import photobadge.NoReply
import photobadge.SIDE
import photobadge.Status
import java.io.File
import java.io.IOException
import java.util.concurrent.CancellationException

/** The connection to one badge and what the app knows about it. Fields change on the main thread only. */
class Session(private val context: Context, private val screen: Screen) {
    interface Screen {
        fun changed()
        fun error(message: String)
        fun choose(badges: List<BluetoothDevice>)
        fun thumbnail(item: Item)
    }

    enum class State { OFF, CONNECTING, ON }

    val worker = Worker()
    var state = State.OFF
        private set
    var items = emptyList<Item>()
        private set
    var listed = false
        private set
    var status: Status? = null
        private set
    var showing: Item? = null
        private set
    val thumbnails = mutableMapOf<Item, Bitmap>()

    var visible = false
    @Volatile private var link: BleLink? = null
    private val settings = context.getSharedPreferences("badge", Context.MODE_PRIVATE)

    fun connect(chosen: BluetoothDevice? = null) {
        if (state != State.OFF) return
        state = State.CONNECTING
        visible = true
        screen.changed()
        worker.post {
            try {
                val saved = settings.getString("address", null)
                val found = chosen?.let { listOf(it) } ?: BleLink.scan(context, saved)
                if (found.isEmpty()) throw IOException("No badge found. Press a button on the badge to wake it, then tap Connect.")
                if (chosen == null && (found.size > 1 || saved != null && found[0].address != saved)) {
                    worker.ui { state = State.OFF; screen.changed(); screen.choose(found) }
                    return@post
                }
                open(found[0])
            } catch (e: Exception) {
                Log.e(TAG, "connect", e)
                link?.close()
                link = null
                worker.ui { state = State.OFF; screen.changed(); screen.error(explain(e)) }
            }
        }
    }

    private fun open(device: BluetoothDevice) {
        lateinit var fresh: BleLink
        fresh = BleLink(context, device) { worker.ui { if (link === fresh) lost() } }
        link = fresh
        fresh.connect()
        val badge = fresh.badge
        try {
            badge.status()
        } catch (e: NoReply) {
            throw IOException("This badge does not run the open firmware.")
        }
        badge.command(0x45)
        badge.command(0x12, byteArrayOf(1))
        settings.edit().putString("address", device.address).apply()
        worker.ui { state = State.ON; screen.changed() }
        refresh(badge)
    }

    private fun lost() {
        disconnect()
        if (visible) worker.ui { connect() }
    }

    fun disconnect() {
        val old = link
        link = null
        worker.dropBackground()
        worker.post { old?.close() }
        state = State.OFF
        status = null
        screen.changed()
    }

    fun forget() {
        settings.edit().remove("address").apply()
        disconnect()
        items = emptyList()
        listed = false
        showing = null
        connect()
    }

    fun close() {
        val old = link
        link = null
        worker.dropBackground()
        worker.finish { old?.close() }
    }

    /** Runs work on the badge thread and reports a failure on the screen. */
    fun act(work: (Badge) -> Unit) {
        val here = link
        if (here == null || state != State.ON) {
            screen.error("The badge is not connected.")
            connect()
            return
        }
        worker.post {
            try {
                work(here.badge)
            } catch (e: CancellationException) {
                worker.ui { screen.error("Cancelled.") }
            } catch (e: Exception) {
                Log.e(TAG, "action", e)
                worker.ui { screen.error(explain(e)) }
            }
        }
    }

    /** Notices when someone opens or stops something with the buttons on the badge. */
    fun checkMode() {
        val here = link ?: return
        if (state != State.ON) return
        worker.post(background = true) {
            val now = try {
                here.badge.status()
            } catch (e: IOException) {
                return@post
            }
            worker.ui {
                if (state == State.ON && link === here && now.mode != status?.mode) {
                    if (now.mode != Mode.ITEM && now.mode != Mode.PROGRAM) showing = null
                    refresh()
                }
            }
        }
    }

    fun refresh() = act { refresh(it) }

    private fun refresh(badge: Badge) {
        val now = badge.status()
        val list = if (now.mode == Mode.PROGRAM) null else Library(badge).items().sortedByDescending { it.sequence }
        worker.ui {
            status = now
            if (list != null) {
                items = list
                listed = true
                showing = showing?.takeIf { it in list }
                loadThumbnails(badge)
            }
            screen.changed()
        }
    }

    fun open(item: Item) = act { badge ->
        Library(badge).open(item)
        worker.ui { showing = item }
        Thread.sleep(300)
        refresh(badge)
    }

    fun stop() = act { badge ->
        badge.stopProgram()
        badge.command(0x44, byteArrayOf(1))
        worker.ui { showing = null }
        refresh(badge)
    }

    fun remove(item: Item) = act { badge ->
        badge.stopProgram()
        Library(badge).remove(item)
        badge.command(0x44, byteArrayOf(1))
        worker.ui { showing = null }
        refresh(badge)
    }

    fun add(kind: Kind, name: String, data: ByteArray, fps: Int, frames: Int, replace: String?, progress: (Float) -> Boolean, done: (Item) -> Unit) = act { badge ->
        try {
            badge.stopProgram()
            val library = Library(badge)
            val room = Library.largestGap(library.items())
            if (Library.space(data.size) > room) {
                throw IOException("This needs ${megabytes(Library.space(data.size))}. The largest free piece on the badge is ${megabytes(room)}.")
            }
            val item = library.add(kind, name, data, fps, frames, replace, progress)
            library.open(item)
            worker.ui { showing = item; done(item) }
            Thread.sleep(300)
        } finally {
            worker.ui { progress(-1f) }
        }
        refresh(badge)
    }

    private fun loadThumbnails(badge: Badge) {
        worker.dropBackground()
        val folder = File(context.cacheDir, "thumbnails").apply { mkdirs() }
        for (item in items) {
            if (item.kind != Kind.PACKED || item in thumbnails) continue
            worker.post(background = true) {
                try {
                    val file = File(folder, "${item.address}-${item.sequence}-${item.size}-${item.name.hashCode()}.png")
                    val picture = BitmapFactory.decodeFile(file.path) ?: draw(Library(badge).firstFrame(item)).also { small ->
                        file.outputStream().use { small.compress(Bitmap.CompressFormat.PNG, 100, it) }
                    }
                    worker.ui { thumbnails[item] = picture; screen.thumbnail(item) }
                } catch (e: Busy) {
                    worker.dropBackground()
                } catch (e: Closed) {
                    worker.dropBackground()
                }
            }
        }
    }

    private fun draw(frame: ByteArray): Bitmap {
        val pixels = IntArray(SIDE * SIDE) { 255 shl 24 }
        Codec.decodeFrame(frame, pixels)
        val full = Bitmap.createBitmap(pixels, SIDE, SIDE, Bitmap.Config.ARGB_8888)
        return Bitmap.createScaledBitmap(full, 240, 240, true)
    }

    private fun explain(e: Exception) = (e as? IOException)?.message ?: "Something went wrong: ${e.message ?: e.javaClass.simpleName}"
}

fun megabytes(bytes: Int) = if (bytes < 1024 * 1024) "${(bytes + 1023) / 1024} KB" else "%.1f MB".format(bytes / 1048576f)

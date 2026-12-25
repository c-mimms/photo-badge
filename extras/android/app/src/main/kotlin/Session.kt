package photobadge.app

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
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
import java.util.Timer
import java.util.concurrent.CancellationException
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.schedule

/** The connection to one badge and what the app knows about it. Fields change on the main thread only. */
class Session private constructor(private val context: Context) {
    interface Screen {
        fun changed()
        fun error(message: String)
        fun choose(badges: List<BluetoothDevice>)
        fun thumbnail(item: Item)
        fun printed()
    }

    /** Null while the app has no window. */
    var screen: Screen? = null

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
    /** What the last program that this app started has written to Serial. */
    val printed = Printed { worker.ui { screen?.printed() } }
    val thumbnails = mutableMapOf<Item, Bitmap>()

    var visible = false
        set(value) {
            field = value
            link?.rest(!value)
        }
    val ringer = Ringer(context)
    private val answering = AtomicBoolean()
    private var line = ""

    /** True while the app waits for the badge to come into range. */
    var waiting = false
        private set
    @Volatile private var hurried = false
    @Volatile private var attempt = 0
    @Volatile private var link: BleLink? = null
    private val settings = context.getSharedPreferences("badge", Context.MODE_PRIVATE)

    init {
        val restarted = object : BroadcastReceiver() {
            override fun onReceive(context: Context, intent: Intent) {
                if (waiting && intent.getIntExtra(BluetoothAdapter.EXTRA_STATE, 0) == BluetoothAdapter.STATE_ON) link?.cancel()
            }
        }
        context.registerReceiver(restarted, IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED))
    }

    /** Stay connected in the background, so that the badge can always find this phone. */
    var stays
        get() = settings.getBoolean("stays", false)
        set(value) {
            settings.edit().putBoolean("stays", value).apply()
            if (!value && waiting) disconnect()
        }

    fun connect(chosen: BluetoothDevice? = null) {
        if (waiting) {
            visible = true
            hurried = true
            link?.cancel()
        }
        if (state != State.OFF) return
        state = State.CONNECTING
        visible = true
        screen?.changed()
        worker.post {
            try {
                val saved = settings.getString("address", null)
                val found = chosen?.let { listOf(it) } ?: BleLink.scan(context, saved)
                if (found.isEmpty()) throw IOException("No badge found. Press a button on the badge to wake it, then tap Connect.")
                if (chosen == null && (found.size > 1 || saved != null && found[0].address != saved)) {
                    worker.ui { state = State.OFF; screen?.changed(); screen?.choose(found) }
                    return@post
                }
                openPatiently(found[0])
            } catch (e: Exception) {
                Log.e(TAG, "connect", e)
                link?.close()
                link = null
                worker.ui { state = State.OFF; screen?.changed(); screen?.error(explain(e)); if (stays) awaitBadge() }
            }
        }
    }

    /** Connects as soon as the saved badge comes into range. */
    fun awaitBadge() {
        val address = settings.getString("address", null)
        if (state != State.OFF || address == null) return
        val mine = ++attempt
        state = State.CONNECTING
        waiting = true
        hurried = false
        screen?.changed()
        worker.post {
            try {
                val bluetooth = context.getSystemService(BluetoothManager::class.java).adapter ?: throw IOException("Bluetooth is off.")
                open(bluetooth.getRemoteDevice(address)) { !hurried && attempt == mine }
            } catch (e: Exception) {
                Log.w(TAG, "still waiting", e)
                link?.close()
                link = null
                worker.ui {
                    if (attempt != mine) return@ui
                    waiting = false
                    state = State.OFF
                    if (hurried) connect() else worker.ui(15_000) { if (stays) awaitBadge() }
                }
            }
        }
    }

    private fun openPatiently(device: BluetoothDevice) {
        repeat(TRIES - 1) {
            try {
                return open(device)
            } catch (e: IOException) {
                if (link == null) throw e
                Log.w(TAG, "trying again", e)
                link?.close()
                link = null
                Thread.sleep(1000)
            }
        }
        open(device)
    }

    /** With wanted, it waits for the badge to come into range, unless wanted has become false. */
    private fun open(device: BluetoothDevice, wanted: (() -> Boolean)? = null) {
        lateinit var fresh: BleLink
        fresh = BleLink(context, device) { worker.ui { if (link === fresh && state == State.ON) lost() } }
        link = fresh
        if (wanted?.invoke() == false) throw IOException("No longer waiting.")
        fresh.connect(patient = wanted != null)
        val badge = fresh.badge
        badge.onText = { printed.add(it); hear(it) }
        badge.onInput = { command, data -> onInput(command, data) }
        try {
            Log.i(TAG, badge.status().health)
        } catch (e: NoReply) {
            throw IOException("The badge did not answer. Hold the phone close to it and tap Connect. A badge with the original firmware does not work with this app.")
        }
        badge.command(0x45)
        badge.command(0x12, byteArrayOf(1))
        settings.edit().putString("address", device.address).apply()
        refresh(badge)
        worker.ui {
            if (link !== fresh) return@ui
            state = State.ON
            waiting = false
            fresh.rest(!visible)
            screen?.changed()
        }
    }

    /** Buttons and touches on the badge. Runs on a Bluetooth thread. */
    @Volatile var onInput: (Int, ByteArray) -> Unit = { _, _ -> }

    /** The FindPhone sketch writes FIND, or FIND RING, and expects a line with the signal strength. */
    private fun hear(text: ByteArray) {
        line = (line + String(text)).takeLast(200)
        while ('\n' in line) {
            val said = line.substringBefore('\n').trim()
            line = line.substringAfter('\n')
            if (said != "FIND" && said != "FIND RING") continue
            context.stayAwake(10_000)
            worker.ui { ringer.asked(said == "FIND RING") }
            answer()
        }
    }

    private fun answer() {
        val here = link ?: return
        if (!answering.compareAndSet(false, true)) return
        worker.post {
            answering.set(false)
            try {
                here.badge.run(0x47, "${here.badge.status().signal}${if (ringer.found) " F" else ""}\n".toByteArray())
            } catch (e: IOException) {
                Log.w(TAG, "no answer to the finder", e)
            }
        }
    }

    private fun lost() {
        disconnect()
        if (visible) worker.ui { connect() } else if (stays) worker.ui { awaitBadge() }
    }

    fun disconnect() {
        attempt++
        val old = link
        link = null
        old?.cancel()
        waiting = false
        worker.dropBackground()
        worker.post { old?.close() }
        state = State.OFF
        status = null
        screen?.changed()
    }

    fun forget() {
        settings.edit().remove("address").apply()
        disconnect()
        items = emptyList()
        listed = false
        showing = null
        connect()
    }

    /** Runs work on the badge thread and reports a failure on the screen. */
    fun act(work: (Badge) -> Unit) {
        val here = link
        if (here == null || state != State.ON) {
            screen?.error("The badge is not connected.")
            connect()
            return
        }
        worker.post {
            try {
                work(here.badge)
            } catch (e: CancellationException) {
                worker.ui { screen?.error("Cancelled.") }
            } catch (e: Exception) {
                Log.e(TAG, "action", e)
                worker.ui { screen?.error(explain(e)) }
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
            } catch (e: Closed) {
                worker.ui { if (link === here && state == State.ON) lost() }
                return@post
            } catch (e: IOException) {
                return@post
            }
            Log.i(TAG, now.health)
            worker.ui {
                if (state == State.ON && link === here && now.sleeps != status?.sleeps) refresh()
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
            screen?.changed()
        }
    }

    fun open(item: Item) = act { badge ->
        printed.clear(item)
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

    /** Reaches the program as Serial input. */
    fun type(line: String) = act { it.run(0x47, "$line\n".toByteArray()) }

    fun add(kind: Kind, name: String, data: ByteArray, fps: Int, frames: Int, replace: String?, progress: (Float) -> Boolean, done: (Item) -> Unit) = act { badge ->
        try {
            badge.stopProgram()
            val library = Library(badge)
            val room = Library.largestGap(library.items())
            if (Library.space(data.size) > room) {
                throw IOException("This needs ${megabytes(Library.space(data.size))}. The largest free piece on the badge is ${megabytes(room)}.")
            }
            val item = library.add(kind, name, data, fps, frames, replace, progress)
            printed.clear(item)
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
                    worker.ui { thumbnails[item] = picture; screen?.thumbnail(item) }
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

    companion object {
        private const val TRIES = 3

        @SuppressLint("StaticFieldLeak")
        private var only: Session? = null

        /** The window and the background service share one session. */
        fun of(context: Context) = only ?: Session(context.applicationContext).also { only = it }
    }

    private fun explain(e: Exception) = (e as? IOException)?.message ?: "Something went wrong: ${e.message ?: e.javaClass.simpleName}"
}

fun megabytes(bytes: Int) = if (bytes < 1024 * 1024) "${(bytes + 1023) / 1024} KB" else "%.1f MB".format(bytes / 1048576f)

/** The last 8 KB of a program's text. Tells the screen at most ten times a second. */
class Printed(private val changed: () -> Unit) {
    private var bytes = ByteArray(0)
    private var waiting = false

    /** The key of the program that wrote the text. */
    @Volatile var source: String? = null
        private set

    @Synchronized
    fun clear(item: Item) {
        bytes = ByteArray(0)
        source = item.key
    }

    @Synchronized
    fun add(more: ByteArray) {
        bytes = (bytes + more).let { it.copyOfRange(maxOf(0, it.size - 8192), it.size) }
        if (waiting) return
        waiting = true
        timer.schedule(100) {
            synchronized(this@Printed) { waiting = false }
            changed()
        }
    }

    @Synchronized
    fun text() = String(bytes).replace("\r", "")

    private companion object {
        val timer = Timer(true)
    }
}

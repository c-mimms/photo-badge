package photobadge.app

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.MediaStore
import android.view.View
import android.view.ViewGroup
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.WindowInsets
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import photobadge.Item
import photobadge.Kind
import photobadge.Mode
import photobadge.Packer

class MainActivity : Activity(), Session.Screen {
    lateinit var session: Session
        private set
    private lateinit var heading: TextView
    private lateinit var connect: TextView
    private lateinit var content: FrameLayout
    private lateinit var message: TextView
    private lateinit var tabs: List<Pair<TextView, View>>
    private lateinit var library: LibraryScreen
    private lateinit var code: CodeScreen
    private lateinit var draw: DrawScreen
    private lateinit var controls: ControlsScreen
    private var editor: View? = null
    private var watch: () -> Unit = {}
    private lateinit var header: View
    private lateinit var footer: View
    var keyboardShown = false
        private set
    private var tab = 0
    private val main = Handler(Looper.getMainLooper())
    val compiler by lazy { Compiler(applicationContext) }
    private val leave = Runnable { if (!session.stays) session.disconnect() }
    private val look = object : Runnable {
        override fun run() {
            if (progress == null) session.checkMode()
            main.postDelayed(this, 4000)
        }
    }
    private var progress: ProgressDialog? = null
    private var asked = false

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        session = Session.of(this)
        session.screen = this
        library = LibraryScreen(this)
        code = CodeScreen(this)
        draw = DrawScreen(this)
        controls = ControlsScreen(this)
        heading = label("", 22f).apply { typeface = android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL) }
        connect = button("Connect", main = true) { start() }
        content = FrameLayout(this)
        message = label("", 15f).apply {
            background = pill(0xFF5A2A26.toInt(), dp(14).toFloat())
            setPadding(dp(16), dp(12), dp(16), dp(12))
            visibility = View.GONE
            accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE
            setOnClickListener { visibility = View.GONE }
        }
        tabs = listOf("Library" to library.view, "Add" to scroll(AddScreen(this).view), "Code" to code.view, "Draw" to scroll(draw.view), "Controls" to scroll(controls.view))
            .mapIndexed { i, (name, view) -> tabLabel(name, i) to view }
        header = LinearLayout(this).apply {
            gravity = android.view.Gravity.CENTER_VERTICAL
            minimumHeight = dp(56)
            addView(heading, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            addView(connect)
        }
        footer = row(*tabs.map { it.first }.toTypedArray(), gap = 0)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            addView(header)
            addView(content, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
            addView(message, LinearLayout.LayoutParams(MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(8) })
            addView(footer)
            setOnApplyWindowInsetsListener { v, insets ->
                val edge = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout() or WindowInsets.Type.ime())
                v.setPadding(edge.left + dp(16), edge.top + dp(4), edge.right + dp(16), edge.bottom)
                keyboardShown = insets.isVisible(WindowInsets.Type.ime())
                makeRoom()
                watch()
                WindowInsets.CONSUMED
            }
        }
        setContentView(root)
        window.insetsController?.setSystemBarsAppearance(0, android.view.WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS)
        select(LIBRARY)
        changed()
        if (saved == null) takeShared(intent)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        takeShared(intent)
    }

    override fun onStart() {
        super.onStart()
        main.removeCallbacks(leave)
        session.visible = true
        main.postDelayed(look, 4000)
        session.ringer.found()
        if (session.stays) FinderService.start(this)
        if ((session.state == Session.State.OFF || session.waiting) && !asked) start()
    }

    /** The badge accepts one phone at a time, so let go of it after two minutes in the background. */
    override fun onStop() {
        super.onStop()
        session.visible = false
        main.removeCallbacks(look)
        if (progress == null) main.postDelayed(leave, 120_000)
    }

    override fun onDestroy() {
        main.removeCallbacksAndMessages(null)
        draw.close()
        if (session.screen === this) {
            session.screen = null
            if (!session.stays) session.disconnect()
        }
        super.onDestroy()
    }

    @SuppressLint("MissingPermission")
    private fun start() {
        val wanted = arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        if (wanted.any { checkSelfPermission(it) != PackageManager.PERMISSION_GRANTED }) {
            asked = true
            requestPermissions(wanted, ASK_BLUETOOTH)
        } else if (getSystemService(BluetoothManager::class.java).adapter?.isEnabled != true) {
            asked = true
            startActivityForResult(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE), TURN_ON)
        } else {
            session.connect()
        }
    }

    override fun onRequestPermissionsResult(request: Int, permissions: Array<String>, results: IntArray) {
        if (request == ASK_CAMERA) {
            if (results.firstOrNull() == PackageManager.PERMISSION_GRANTED) openCamera()
            else error("The camera remote needs the Camera permission. You can allow it in the phone's settings for this app.")
        }
        if (request != ASK_BLUETOOTH || results.isEmpty()) return
        if (results.all { it == PackageManager.PERMISSION_GRANTED }) start()
        else error("The app needs the Nearby devices permission to reach the badge. You can allow it in the phone's settings for this app.")
    }

    fun openCamera() {
        if (!isConnected()) return
        if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) edit(CameraScreen(this).view)
        else requestPermissions(arrayOf(Manifest.permission.CAMERA), ASK_CAMERA)
    }

    /** Without this permission the background connection still works, but its notifications stay hidden. */
    fun askForNotifications() {
        if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), ASK_NOTIFICATIONS)
    }

    private fun tabLabel(name: String, i: Int) = label(name, 15f).apply {
        gravity = android.view.Gravity.CENTER
        minHeight = dp(60)
        setOnClickListener { select(i) }
    }

    private fun scroll(view: View) = ScrollView(this).apply {
        isVerticalScrollBarEnabled = false
        addView(view)
    }

    private fun select(i: Int) {
        editor = null
        watch = {}
        tab = i
        show(tabs[i].second)
        tabs.forEachIndexed { n, (label, _) ->
            label.setTextColor(if (n == i) accent else QUIET)
            label.isSelected = n == i
        }
        if (i == CODE) code.show()
        if (i == DRAW) draw.start()
        if (i == CONTROLS && session.state == Session.State.ON) session.refresh()
    }

    /** A small phone has little space above its keyboard, so an editor gets all of it. */
    private fun makeRoom() {
        val visible = if (keyboardShown && editor != null) View.GONE else View.VISIBLE
        header.visibility = visible
        footer.visibility = visible
    }

    fun hideKeyboard() {
        window.insetsController?.hide(WindowInsets.Type.ime())
    }

    private fun show(view: View) {
        content.removeAllViews()
        content.addView(view, FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        message.visibility = View.GONE
        makeRoom()
    }

    /** watch runs when the state of the badge changes, when a program writes text, and when the keyboard comes or goes. */
    fun edit(view: View, scrolls: Boolean = true, watch: () -> Unit = {}) {
        this.watch = watch
        editor = (if (scrolls) scroll(view) else view).also { show(it) }
    }

    fun closeEditor() = select(tab)

    @Suppress("OVERRIDE_DEPRECATION")
    override fun onBackPressed() {
        if (editor != null) select(tab) else if (tab != LIBRARY) select(LIBRARY) else super.onBackPressed()
    }

    fun pick(video: Boolean) {
        val type = if (video) "video/*" else "image/*"
        startActivityForResult(Intent(MediaStore.ACTION_PICK_IMAGES).setType(type), if (video) PICK_VIDEO else PICK_PHOTO)
    }

    fun pickProgram() {
        val ask = Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
        startActivityForResult(ask, PICK_PROGRAM)
    }

    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        if (request == TURN_ON) {
            if (result == RESULT_OK) start() else error("Bluetooth is off.")
            return
        }
        val uri = data?.data ?: return
        when (request) {
            PICK_PHOTO -> open(uri, false)
            PICK_VIDEO -> open(uri, true)
            PICK_PROGRAM -> AddScreen.addProgramFile(this, uri)
        }
    }

    private fun takeShared(intent: Intent) {
        if (intent.action != Intent.ACTION_SEND) return
        val uri = intent.getParcelableExtra(Intent.EXTRA_STREAM, Uri::class.java) ?: return
        open(uri, (intent.type ?: contentResolver.getType(uri) ?: "").startsWith("video"))
    }

    private fun open(uri: Uri, video: Boolean) {
        kotlin.concurrent.thread {
            val show: () -> Unit = try {
                if (video) Video(this, uri).let { { edit(VideoEditor(this, uri, it).view) } }
                else loadPhoto(this, uri).let { { edit(PhotoEditor(this, it).view) } }
            } catch (e: Exception) {
                android.util.Log.e(TAG, "open", e)
                val problem = { error("This file cannot be read.") }
                problem
            }
            main.post { if (!isDestroyed) show() }
        }
    }

    fun sendPicture(name: String, picture: Bitmap) {
        val rgb = picture.toRgb()
        send(name, Kind.PACKED, 1, 1) { Packer.stored(Packer().add(rgb)) }
    }

    /** Prepares and stores one item. make runs on a thread of its own and may report progress and stop early. */
    fun send(
        name: String, kind: Kind, fps: Int, frames: Int, replace: String? = null, done: (Item) -> Unit = { select(LIBRARY) },
        make: (report: (String, Float) -> Boolean) -> ByteArray,
    ) {
        if (!isConnected()) return
        prepare(make) { data ->
            if (!isConnected()) return@prepare
            val shown = showProgress()
            session.add(kind, name, data, fps, frames, replace, { part ->
                if (part < 0) finish(shown)
                shown.report("Sending ${megabytes(data.size)}", part)
            }, done)
        }
    }

    /** Compiles one of the example sketches and puts it on the badge in place of its last version. */
    fun addSketch(name: String, done: () -> Unit = { select(LIBRARY) }) {
        if (!isConnected()) return
        val sent = getSharedPreferences("tools", MODE_PRIVATE)
        prepare({ report ->
            val text = assets.open("examples/$name.ino").use { it.reader().readText() }
            compiler.build(name, text, report).let { it.program ?: throw java.io.IOException(it.problems.first().text) }
        }) { program ->
            send(name, Kind.PROGRAM, 0, 0, sent.getString(name, null), { sent.edit().putString(name, it.key).apply(); done() }) { program }
        }
    }

    private fun isConnected(): Boolean {
        if (session.state == Session.State.ON) return true
        error("The badge is not connected.")
        start()
        return false
    }

    /** Runs make on a thread of its own behind a progress window, then done on the main thread. */
    fun <T> prepare(make: (report: (String, Float) -> Boolean) -> T, done: (T) -> Unit) {
        val shown = showProgress()
        kotlin.concurrent.thread {
            val result = runCatching { make(shown::report) }
            main.post {
                if (!isDestroyed) {
                    if (shown.cancelled) error("Cancelled.")
                    else result.onSuccess(done).onFailure {
                        android.util.Log.e(TAG, "prepare", it)
                        error(it.message ?: "This could not be prepared.")
                    }
                }
                finish(shown)
            }
        }
    }

    /** Work that starts while the window is open shares it. The window closes when all of that work is finished. */
    private fun showProgress(): ProgressDialog {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        message.visibility = View.GONE
        return (progress ?: ProgressDialog(this).also { progress = it }).also { it.uses++ }
    }

    private fun finish(shown: ProgressDialog) {
        if (--shown.uses > 0) return
        shown.close()
        progress = null
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (!session.visible) main.postDelayed(leave, 120_000)
    }

    private var wasConnected = false

    override fun changed() {
        val connected = session.state == Session.State.ON
        if (connected && !wasConnected) message.visibility = View.GONE
        wasConnected = connected
        heading.text = when (session.state) {
            Session.State.OFF -> "No badge"
            Session.State.CONNECTING -> if (session.waiting) "Waiting for your badge…" else "Looking for your badge…"
            Session.State.ON -> session.showing?.name?.takeIf { session.status?.mode in listOf(Mode.ITEM, Mode.PROGRAM) } ?: "Badge connected"
        }
        connect.visibility = if (session.state == Session.State.OFF || session.waiting) View.VISIBLE else View.GONE
        library.changed()
        controls.changed()
        watch()
    }

    override fun printed() = watch()

    override fun error(text: String) {
        if (isDestroyed) return
        message.text = text
        message.visibility = View.VISIBLE
    }

    @SuppressLint("MissingPermission")
    override fun choose(badges: List<BluetoothDevice>) {
        if (isDestroyed) return
        AlertDialog.Builder(this).setTitle("Which badge is yours?")
            .setItems(badges.map { "${it.name ?: "Badge"}, ending ${it.address.takeLast(5)}" }.toTypedArray()) { _, i -> session.connect(badges[i]) }
            .setNegativeButton("Cancel", null).show()
    }

    override fun thumbnail(item: Item) = library.changed()

    companion object {
        private const val LIBRARY = 0
        private const val CODE = 2
        private const val DRAW = 3
        private const val CONTROLS = 4
        private const val ASK_BLUETOOTH = 1
        private const val TURN_ON = 2
        private const val PICK_PHOTO = 3
        private const val PICK_VIDEO = 4
        private const val PICK_PROGRAM = 5
        private const val ASK_CAMERA = 6
        private const val ASK_NOTIFICATIONS = 7
    }
}

class ProgressDialog(activity: Activity) {
    var uses = 0

    @Volatile var cancelled = false
        private set

    private val text = activity.label("Preparing", 16f)
    private val bar = ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal).apply { max = 1000 }
    private val dialog = AlertDialog.Builder(activity)
        .setView(activity.column(text, bar, gap = 16).apply { val p = activity.dp(24); setPadding(p, p, p, 0) })
        .setNegativeButton("Cancel") { _, _ -> cancelled = true }
        .setCancelable(false).show()

    /** Works from any thread. Returns false once the person taps Cancel. */
    fun report(what: String, part: Float): Boolean {
        text.post {
            text.text = what
            bar.progress = (part * 1000).toInt()
        }
        return !cancelled
    }

    fun close() = runCatching { dialog.dismiss() }.let { }
}

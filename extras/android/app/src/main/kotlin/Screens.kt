package photobadge.app

import android.app.AlertDialog
import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Shader
import android.net.Uri
import android.provider.OpenableColumns
import android.text.InputType
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.BaseAdapter
import android.widget.EditText
import android.widget.GridView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView
import photobadge.Item
import photobadge.Kind
import photobadge.Library
import photobadge.Mode
import photobadge.Packer
import java.util.concurrent.CancellationException
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

private val SWATCHES = listOf(0xFFFFFFFF, 0xFFE5484D, 0xFFFF8B3E, 0xFFFFD23F, 0xFF46A758, 0xFF3E9BFF, 0xFF8E5CF7, 0xFFF06BB2).map { it.toInt() }

fun MainActivity.nameField(hint: String) = EditText(this).apply {
    this.hint = hint
    setSingleLine()
    inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS
    filters = arrayOf(android.text.InputFilter.LengthFilter(14))
}

private fun EditText.orHint() = text.toString().ifBlank { hint.toString() }

private fun MainActivity.swatches(colors: List<Int>, first: Int, onPick: (Int) -> Unit): View {
    val dots = colors.map { View(this) }
    fun mark(chosen: Int) = dots.forEachIndexed { i, dot ->
        dot.background = pill(colors[i], dp(20).toFloat()).apply { setStroke(dp(3), if (i == chosen) accent else 0xFF3A3E46.toInt()) }
        dot.isSelected = i == chosen
    }
    dots.forEachIndexed { i, dot ->
        dot.contentDescription = "Color ${i + 1}"
        dot.setOnClickListener { mark(i); onPick(colors[i]) }
    }
    mark(first)
    return LinearLayout(this).apply {
        dots.forEachIndexed { i, dot -> addView(dot, LinearLayout.LayoutParams(0, dp(40), 1f).apply { if (i > 0) leftMargin = dp(6) }) }
    }
}

private fun MainActivity.slider(max: Int, start: Int, onMove: (Int) -> Unit) = SeekBar(this).apply {
    this.max = max
    progress = start
    minimumHeight = dp(40)
    setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
        override fun onProgressChanged(bar: SeekBar, value: Int, person: Boolean) { if (person) onMove(value) }
        override fun onStartTrackingTouch(bar: SeekBar) = Unit
        override fun onStopTrackingTouch(bar: SeekBar) = Unit
    })
}

class LibraryScreen(private val activity: MainActivity) {
    private val session get() = activity.session
    private val room = activity.label("", 14f, QUIET)
    private val used = View(activity).apply { background = pill(activity.accent, activity.dp(4).toFloat()) }
    private val free = View(activity)
    private val bar = LinearLayout(activity).apply {
        background = pill(0xFF2C2F36.toInt(), activity.dp(4).toFloat())
        addView(used, LinearLayout.LayoutParams(0, activity.dp(8), 0f))
        addView(free, LinearLayout.LayoutParams(0, activity.dp(8), 1f))
    }
    private val about = activity.label("", 14f, QUIET)
    private val delete = activity.button("Delete") { confirmDelete() }
    private val chosen = activity.column(about, activity.row(activity.button("Stop") { session.stop() }, delete)).apply {
        background = pill(PANEL, activity.dp(18).toFloat())
        val p = activity.dp(14)
        setPadding(p, p, p, p)
    }

    private val cells = object : BaseAdapter() {
        override fun getCount() = session.items.size
        override fun getItem(i: Int) = session.items[i]
        override fun getItemId(i: Int) = session.items[i].sequence.toLong()
        override fun getView(i: Int, old: View?, parent: ViewGroup): View {
            val cell = old as? LinearLayout ?: activity.column(Disc(activity), activity.label("", 13f), gap = 6).apply {
                (getChildAt(1) as TextView).apply { gravity = Gravity.CENTER; setSingleLine() }
            }
            val item = getItem(i)
            (cell.getChildAt(0) as Disc).show(item, session.thumbnails[item], item == session.showing)
            (cell.getChildAt(1) as TextView).text = item.name
            return cell
        }
    }
    private val empty = activity.label("", 16f, QUIET).apply {
        gravity = Gravity.CENTER
    }
    private val grid = GridView(activity).apply {
        numColumns = 3
        horizontalSpacing = activity.dp(14)
        verticalSpacing = activity.dp(16)
        isVerticalScrollBarEnabled = false
        adapter = cells
        setOnItemClickListener { _, _, i, _ -> session.open(session.items[i]) }
    }
    val view = LinearLayout(activity).apply {
        orientation = LinearLayout.VERTICAL
        fun gap(h: Int = WRAP_CONTENT, weight: Float = 0f) = LinearLayout.LayoutParams(MATCH_PARENT, h, weight).apply { topMargin = activity.dp(8) }
        addView(bar, gap())
        addView(room, gap())
        addView(empty, gap(0, 1f))
        addView(grid, gap(0, 1f))
        addView(chosen, gap())
    }

    fun changed() {
        val total = Library.END - Library.START
        val taken = session.items.sumOf { it.space }
        used.layoutParams = LinearLayout.LayoutParams(0, activity.dp(8), taken.toFloat())
        free.layoutParams = LinearLayout.LayoutParams(0, activity.dp(8), (total - taken).toFloat())
        room.text = if (session.listed) "${session.items.size} items. ${megabytes(total - taken)} of ${megabytes(total)} free." else ""
        bar.visibility = if (session.listed) View.VISIBLE else View.INVISIBLE
        empty.text = when {
            session.state != Session.State.ON || session.items.isNotEmpty() -> ""
            session.listed -> "Nothing here yet. Tap Add to put a photo, a video or a program on the badge."
            session.status?.mode == Mode.PROGRAM -> "The badge cannot show its library while a program runs. Tap Stop to see it."
            else -> ""
        }
        empty.visibility = if (empty.text.isNotEmpty()) View.VISIBLE else View.GONE
        grid.visibility = if (empty.visibility == View.VISIBLE) View.GONE else View.VISIBLE
        val item = session.showing
        chosen.visibility = if (item != null || session.status?.mode == Mode.PROGRAM) View.VISIBLE else View.GONE
        delete.visibility = if (item != null) View.VISIBLE else View.GONE
        about.text = item?.let { "${it.name}: ${kind(it)}, ${megabytes(it.size)}" } ?: "A program is running on the badge."
        cells.notifyDataSetChanged()
    }

    private fun kind(item: Item) = when {
        item.kind == Kind.PROGRAM -> "program"
        item.isVideo -> "video, ${item.frames} frames"
        else -> "photo"
    }

    private fun confirmDelete() {
        val item = session.showing ?: return
        AlertDialog.Builder(activity).setTitle("Delete ${item.name}?")
            .setMessage("This removes it from the badge. You cannot undo it.")
            .setPositiveButton("Delete") { _, _ -> session.remove(item) }
            .setNegativeButton("Keep", null).show()
    }
}

/** One item in the library, drawn as the badge shows it. */
class Disc(private val activity: MainActivity) : View(activity) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val sign = Paint(Paint.ANTI_ALIAS_FLAG).apply { textAlign = Paint.Align.CENTER; color = Color.WHITE }
    private var item: Item? = null
    private var picture: Bitmap? = null
    private var chosen = false

    fun show(item: Item, picture: Bitmap?, chosen: Boolean) {
        this.item = item
        this.picture = picture
        this.chosen = chosen
        contentDescription = item.name
        invalidate()
    }

    override fun onMeasure(w: Int, h: Int) = setMeasuredDimension(MeasureSpec.getSize(w), MeasureSpec.getSize(w))

    override fun onDraw(canvas: Canvas) {
        val item = item ?: return
        val middle = width / 2f
        val radius = middle - activity.dp(5)
        paint.style = Paint.Style.FILL
        val image = picture
        if (image != null) {
            paint.shader = BitmapShader(image, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP).apply {
                val s = radius * 2 / image.width
                setLocalMatrix(Matrix().apply { setScale(s, s); postTranslate(middle - radius, middle - radius) })
            }
        } else {
            paint.shader = null
            paint.color = if (item.kind == Kind.PROGRAM) Color.HSVToColor(floatArrayOf((item.name.hashCode() and 0xFFFF) % 360f, 0.55f, 0.45f)) else PANEL
        }
        canvas.drawCircle(middle, middle, radius, paint)
        paint.shader = null
        if (item.kind == Kind.PROGRAM) {
            sign.textSize = radius * 0.9f
            canvas.drawText(item.name.take(1), middle, middle - (sign.ascent() + sign.descent()) / 2, sign)
        }
        if (item.isVideo) {
            paint.color = 0xB0000000.toInt()
            canvas.drawCircle(middle, middle + radius * 0.62f, radius * 0.2f, paint)
            sign.textSize = radius * 0.22f
            canvas.drawText("▶", middle, middle + radius * 0.62f - (sign.ascent() + sign.descent()) / 2, sign)
        }
        if (chosen) {
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = activity.dp(3).toFloat()
            paint.color = activity.accent
            canvas.drawCircle(middle, middle, middle - activity.dp(2), paint)
        }
    }
}

class AddScreen(private val activity: MainActivity) {
    private val samples = listOf(
        "eye" to "An eye that follows your finger",
        "life" to "Cells that grow and die, the Game of Life",
        "orbit" to "Planets around a sun",
        "paint" to "Draw with a finger",
        "plasma" to "Slow waves of color",
        "sand" to "Falling sand",
        "tree" to "Christmas tree with lights",
        "globe" to "Snow globe",
        "flake" to "Snowflakes",
        "gifts" to "Unwrap the gifts",
        "fire" to "Fireplace",
    )

    val view = activity.column(
        activity.button("Photo", main = true) { activity.pick(video = false) },
        activity.button("Video", main = true) { activity.pick(video = true) },
        activity.button("Words", main = true) { activity.edit(WordsEditor(activity).view) },
        activity.label("Programs", 18f).apply { setPadding(0, activity.dp(16), 0, 0) },
        sample("Pet", "A pet that hatches from an egg") { activity.addSketch("Pet") },
        *samples.map { (file, about) ->
            sample(file.uppercase(), about) {
                activity.send(file, Kind.PROGRAM, 0, 0) { activity.assets.open("programs/$file.bin").use { it.readBytes() } }
            }
        }.toTypedArray(),
        activity.button("Program file from this phone") { activity.pickProgram() },
        activity.label("Only add program files you trust. A program can use the whole badge.", 13f, QUIET),
    ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }

    private fun sample(name: String, about: String, add: () -> Unit) = LinearLayout(activity).apply {
        gravity = Gravity.CENTER_VERTICAL
        val words = activity.column(activity.label(name.uppercase(), 15f), activity.label(about, 13f, QUIET), gap = 2)
        addView(words, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
        addView(activity.button("Add", onClick = add).apply { contentDescription = "Add $name" })
    }

    companion object {
        fun addProgramFile(activity: MainActivity, uri: Uri) {
            val name = activity.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
                ?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "program"
            if (!name.endsWith(".bin", ignoreCase = true)) {
                activity.error("Badge programs are .bin files.")
                return
            }
            activity.send(name.dropLast(4), Kind.PROGRAM, 0, 0) {
                val data = activity.contentResolver.openInputStream(uri)!!.use { it.readNBytes(Library.MAX_PROGRAM + 1) }
                if (data.isEmpty() || data.size > Library.MAX_PROGRAM) throw java.io.IOException("A badge program holds at most 48 KB.")
                data
            }
        }
    }
}

class PhotoEditor(activity: MainActivity, photo: Bitmap) {
    private val crop = CropView(activity).apply { show(photo) }
    private val name = activity.nameField("PHOTO")
    val view = activity.column(
        crop,
        activity.label("Drag to move. Pinch to zoom.", 14f, QUIET),
        name,
        activity.button("Put on the badge", main = true) { activity.sendPicture(name.orHint(), cropped(photo, crop.crop(photo), 2)) },
    )
}

class WordsEditor(activity: MainActivity) {
    private var back = SWATCHES[1]
    private val preview = PictureView(activity)
    private val words = EditText(activity).apply {
        hint = "Your words"
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
        maxLines = 4
        addTextChangedListener(object : android.text.TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
            override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
            override fun afterTextChanged(s: android.text.Editable?) = redraw()
        })
    }
    private val colors = SWATCHES + Color.BLACK
    val view = activity.column(
        words,
        activity.swatches(colors, 1) { back = it; redraw() },
        preview,
        activity.button("Put on the badge", main = true) {
            val text = words.text.toString()
            if (text.isBlank()) activity.error("Type some words first.") else activity.sendPicture(text.lines().first { it.isNotBlank() }, textPicture(text, back))
        },
    )

    init { redraw() }

    private fun redraw() {
        preview.picture = textPicture(words.text.toString().ifBlank { "Hello" }, back)
    }
}

class VideoEditor(private val activity: MainActivity, private val uri: Uri, private val video: Video) {
    private val reader = Executors.newSingleThreadExecutor()
    private val waiting = AtomicBoolean()
    private val crop = CropView(activity)
    private val name = activity.nameField("CLIP")
    private val about = activity.label("", 14f, QUIET)
    private val startLabel = activity.label("", 15f)
    private val lengthLabel = activity.label("", 15f)
    private var startMs = 0
    private var tenths = minOf(20, maxOf(2, video.lengthMs / 100))
    private var fps = 10
    private val speeds = listOf(5, 7, 10, 15)
    private val speedButtons: List<TextView> = speeds.map { n -> activity.button("$n") { fps = n; changed() } }
    private val boomerang = Switch(activity).apply {
        text = "Play forward, then backward"
        textSize = 15f
        minHeight = activity.dp(48)
        setOnCheckedChangeListener { _, _ -> changed() }
    }

    val view = activity.column(
        crop,
        activity.label("Drag to move. Pinch to zoom.", 14f, QUIET),
        startLabel,
        activity.slider(video.lengthMs, 0) { startMs = it; changed(); preview() },
        lengthLabel,
        activity.slider(78, tenths - 2) { tenths = it + 2; changed() },
        activity.label("Frames per second", 15f),
        activity.row(*speedButtons.toTypedArray()),
        boomerang,
        name,
        about,
        activity.button("Put on the badge", main = true) { send() },
    ).apply {
        setPadding(0, 0, 0, activity.dp(24))
        addOnAttachStateChangeListener(object : View.OnAttachStateChangeListener {
            override fun onViewAttachedToWindow(v: View) = Unit
            override fun onViewDetachedFromWindow(v: View) {
                reader.execute { video.close() }
                reader.shutdown()
            }
        })
    }

    init {
        changed()
        preview()
    }

    private val lengthMs get() = minOf(tenths * 100, video.lengthMs - startMs).coerceAtLeast(1)
    private val taken get() = maxOf(1, lengthMs * fps / 1000)
    private val total get() = if (boomerang.isChecked && taken > 2) taken * 2 - 2 else taken

    private fun changed() {
        startLabel.text = "Start at %.1f seconds".format(startMs / 1000f)
        lengthLabel.text = "Length %.1f seconds".format(lengthMs / 1000f)
        speedButtons.forEachIndexed { i, b ->
            b.setTextColor(if (speeds[i] == fps) activity.accent else Color.WHITE)
            b.isSelected = speeds[i] == fps
        }
        val room = Library.largestGap(activity.session.items)
        about.text = "$total frames, about ${megabytes(total * TYPICAL_FRAME)}. The largest free piece on the badge is ${megabytes(room)}."
    }

    private fun preview() {
        if (!waiting.compareAndSet(false, true)) return
        reader.execute {
            waiting.set(false)
            val frame = runCatching { video.frame(startMs) }.getOrNull() ?: return@execute
            activity.runOnUiThread { crop.show(frame) }
        }
    }

    private fun send() {
        val from = startMs
        val count = taken
        val rate = fps
        val back = total > count
        activity.send(name.orHint(), Kind.PACKED, rate, total) { report ->
            Video(activity, uri).use { source ->
                val frames = mutableListOf<ByteArray>()
                for (i in 0 until count) {
                    val picture = source.frame(from + i * 1000 / rate)
                    frames += if (picture != null) cropped(picture, crop.crop(picture), 1).toRgb()
                              else frames.lastOrNull() ?: throw java.io.IOException("This part of the video cannot be read.")
                    if (!report("Reading the video", (i + 1f) / count)) throw CancellationException()
                }
                if (back) frames += frames.subList(1, count - 1).reversed()
                val packer = Packer(8)
                val out = java.io.ByteArrayOutputStream()
                frames.forEachIndexed { i, rgb ->
                    out.write(Packer.stored(packer.add(rgb)))
                    if (!report("Packing", (i + 1f) / frames.size)) throw CancellationException()
                }
                out.toByteArray()
            }
        }
    }

    companion object {
        /** Bytes. Camera clips took 34 to 41 KB for each frame when packed with tools/rw.py. */
        private const val TYPICAL_FRAME = 38 * 1024
    }
}

class DrawScreen(private val activity: MainActivity) {
    private val waiting = AtomicBoolean()
    private val page = DrawView(activity) { changed() }
    private var packer = Packer()
    private var fresh = true
    private val sizes = listOf("Thin" to 6f, "Medium" to 14f, "Thick" to 34f)
    private val sizeButtons: List<TextView> = sizes.map { (name, size) -> activity.button(name) { page.size = size; markSize() } }

    val view = activity.column(
        page,
        activity.swatches(SWATCHES + Color.BLACK, 0) { page.color = it },
        activity.row(*sizeButtons.toTypedArray()),
        activity.row(
            activity.button("Clear") { page.clear() },
            activity.button("Save on the badge", main = true) { activity.sendPicture("DRAWING", page.picture) },
        ),
    ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }

    init { markSize() }

    private fun markSize() = sizeButtons.forEachIndexed { i, b ->
        b.setTextColor(if (sizes[i].second == page.size) activity.accent else Color.WHITE)
    }

    /** The badge may show something else by now, so the next stroke sends the whole picture. */
    fun start() {
        fresh = true
    }

    /** Strokes drawn while the badge is still busy with the last ones go together in the next message. */
    private fun changed() {
        if (activity.session.state != Session.State.ON || !waiting.compareAndSet(false, true)) return
        activity.session.act { badge ->
            waiting.set(false)
            if (fresh) {
                badge.stopProgram()
                packer = Packer()
                fresh = false
            }
            try {
                badge.draw(packer.add(page.picture.toRgb()))
            } catch (e: java.io.IOException) {
                fresh = true
                throw e
            }
        }
    }

    fun close() = waiting.set(true)
}

class ControlsScreen(private val activity: MainActivity) {
    private val session get() = activity.session
    private val waiting = AtomicBoolean()

    @Volatile private var level = 255
    private val power = activity.label("", 14f, QUIET)
    private val sleep = Switch(activity).apply {
        text = "Sleep after 1 minute"
        textSize = 16f
        minHeight = activity.dp(48)
        setOnClickListener { val on = isChecked; session.act { it.command(0x43, byteArrayOf(if (on) 1 else 0)) }; session.refresh() }
    }

    val view = activity.column(
        power,
        activity.label("Use the badge with this phone", 16f),
        activity.row(
            activity.button("Camera remote", main = true) { activity.openCamera() },
            activity.button("Find my phone", main = true) { FinderScreen(activity).let { activity.edit(it.view, watch = it::changed) } },
        ),
        activity.label("Brightness", 16f),
        activity.slider(245, 245) { level = it + 10; bright() },
        sleep,
        activity.label("Show on the badge", 16f),
        activity.row(
            activity.button("QR code") { screen(0) },
            activity.button("Library") { screen(1) },
        ),
        activity.label("Power", 16f).apply { setPadding(0, activity.dp(16), 0, 0) },
        activity.row(
            activity.button("Restart") { session.act { it.command(0x41) } },
            activity.button("Power off") { confirmOff() },
        ),
        activity.button("Use a different badge") { session.forget() },
    ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }

    fun changed() {
        val now = session.status
        power.text = when {
            now == null -> "Connect a badge to control it."
            now.hasUsbPower -> "Plugged in."
            else -> "Running on its battery."
        }
        now?.let { sleep.isChecked = it.sleeps }
    }

    private fun bright() {
        if (session.state != Session.State.ON || !waiting.compareAndSet(false, true)) return
        session.act { waiting.set(false); it.command(0x14, byteArrayOf(level.toByte())) }
    }

    private fun screen(which: Int) {
        session.act { badge ->
            badge.stopProgram()
            badge.command(0x44, byteArrayOf(which.toByte()))
        }
        session.refresh()
    }

    private fun confirmOff() {
        AlertDialog.Builder(activity).setTitle("Turn the badge off?")
            .setMessage("To turn it on again, press the bottom button on the badge.")
            .setPositiveButton("Turn off") { _, _ -> session.visible = false; session.act { it.command(0x42) } }
            .setNegativeButton("Cancel", null).show()
    }
}

package photobadge.app

import android.app.AlertDialog
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Typeface
import android.text.Editable
import android.text.InputType
import android.text.Spannable
import android.text.SpannableString
import android.text.Spanned
import android.text.TextWatcher
import android.text.format.DateUtils
import android.text.style.ForegroundColorSpan
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.EditText
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.PopupMenu
import android.widget.ScrollView
import photobadge.Colouring
import photobadge.Kind
import photobadge.Library
import photobadge.Part
import photobadge.Piece
import photobadge.Problem
import java.io.File

private const val FRESH = """void setup() {
  Screen.setTextSize(4);
  Screen.printCentered("Hello", 164);
}

void loop() {
}
"""

private val SERIAL = Regex("\\bSerial\\b|\\bprintf\\b")

/** The sketches on this phone, and the examples. */
class CodeScreen(private val activity: MainActivity) {
    private val folder = File(activity.filesDir, "sketches").apply { mkdirs() }
    private val compiler = Compiler(activity.applicationContext)
    private val list = activity.column()
    val view = ScrollView(activity).apply {
        isVerticalScrollBarEnabled = false
        addView(list)
    }

    fun show() {
        val sketches = folder.listFiles()!!.sortedByDescending { it.lastModified() }
        val examples = activity.assets.list("examples")!!
            .map { it.removeSuffix(".ino") to activity.assets.open("examples/$it").use { file -> file.reader().readText() } }
            .sortedBy { it.second.length }
        list.removeAllViews()
        list.addView(
            activity.column(
                activity.row(
                    activity.button("New sketch", main = true) { askName(activity, "Name the sketch", "Create") { create(it, FRESH) } },
                    activity.button("Help") { HelpWindow(activity).show() },
                ),
                section("Your sketches"),
                *sketches.map { file ->
                    line(file.nameWithoutExtension, "Changed " + DateUtils.getRelativeTimeSpanString(file.lastModified(), System.currentTimeMillis(), 0).toString().replaceFirstChar(Char::lowercase)) { open(file) }
                }.toTypedArray(),
                *(if (sketches.isEmpty()) arrayOf(activity.label("You have no sketches yet. Tap New sketch, or tap an example to make your own copy of it.", 14f, QUIET)) else emptyArray()),
                section("Examples, shortest first"),
                *examples.map { (name, text) ->
                    line(name, text.lineSequence().first().removePrefix("// ")) { create(name, text) }
                }.toTypedArray(),
                gap = 8,
            ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) },
        )
    }

    private fun section(name: String) = activity.label(name, 18f).apply { setPadding(0, activity.dp(16), 0, 0) }

    private fun line(name: String, about: String, onClick: () -> Unit) = activity.card(onClick).apply {
        addView(activity.label(name, 16f))
        addView(activity.label(about, 13f, QUIET))
    }

    private fun create(name: String, text: String) {
        val file = folder.free(name)
        file.writeText(text)
        open(file)
    }

    private fun open(file: File) = SketchEditor(activity, compiler, file, ::open).let { activity.edit(it.view, scrolls = false, watch = it::changed) }
}

private fun File.free(name: String): File {
    val clean = Library.clean(name.filter { it.isLetterOrDigit() || it in " -_" })
    return File(this, Library.unique(clean, listFiles()!!.map { it.nameWithoutExtension }) + ".ino")
}

private fun askName(activity: MainActivity, title: String, action: String, then: (String) -> Unit) {
    val field = activity.nameField("SKETCH")
    val edge = activity.dp(24)
    AlertDialog.Builder(activity).setTitle(title)
        .setView(activity.column(field).apply { setPadding(edge, edge / 2, edge, 0) })
        .setPositiveButton(action) { _, _ -> then(field.text.toString().ifBlank { "SKETCH" }) }
        .setNegativeButton("Cancel", null).show()
        .window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE)
    field.requestFocus()
}

private val KEYS = listOf("{", "}", "(", ")", ";", ",", ".", "=", "\"", "<", ">", "+", "-", "*", "/", "[", "]", "&", "|", "!", "_", "'", "%", "#")

class SketchEditor(private val activity: MainActivity, private val compiler: Compiler, private val file: File, private val open: (File) -> Unit) {
    private val name = file.nameWithoutExtension
    private val code = CodeView(activity).apply {
        setText(SpannableString(file.readText()).also(::colour))
        onEdit = { file.writeText(it) }
    }
    private val problems = activity.column(gap = 0).apply {
        background = pill(0xFF5A2A26.toInt(), activity.dp(14).toFloat())
        val p = activity.dp(12)
        setPadding(p, p / 2, p, p / 2)
        visibility = View.GONE
    }
    private val sent = activity.getSharedPreferences("sent", Context.MODE_PRIVATE)
    private val printed = activity.label("", 12f).apply { typeface = Typeface.MONOSPACE; setTextIsSelectable(true) }
    private val printedScroll = ScrollView(activity).apply { addView(printed) }
    private val typed = EditText(activity).apply {
        hint = "Send text to the sketch"
        setSingleLine()
        textSize = 14f
        setTextColor(0xFFFFFFFF.toInt())
        setHintTextColor(QUIET)
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        imeOptions = EditorInfo.IME_ACTION_SEND
        setOnEditorActionListener { _, _, key -> if (key == null || key.action == KeyEvent.ACTION_DOWN) type(); true }
    }
    private val serial = activity.column(gap = 0).apply {
        background = pill(PANEL, activity.dp(14).toFloat())
        val p = activity.dp(12)
        setPadding(p, p / 2, p, p / 2)
        addView(printedScroll, LinearLayout.LayoutParams(MATCH_PARENT, activity.dp(110)))
        addView(LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(typed, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(activity.button("Send") { type() })
        })
        visibility = View.GONE
    }
    private val keys = HorizontalScrollView(activity).apply {
        isHorizontalScrollBarEnabled = false
        addView(LinearLayout(activity).apply {
            fun key(name: String, act: () -> Unit) = addView(
                activity.button(name, onClick = act).apply {
                    typeface = Typeface.MONOSPACE
                    minWidth = activity.dp(48)
                    setPadding(activity.dp(12), 0, activity.dp(12), 0)
                },
                LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { rightMargin = activity.dp(4) },
            )
            key("Undo") { code.onTextContextMenuItem(android.R.id.undo) }
            key("Redo") { code.onTextContextMenuItem(android.R.id.redo) }
            key("Tab") { code.insert("  ") }
            for (symbol in KEYS) key(symbol) { code.insert(symbol) }
        })
        visibility = View.GONE
    }
    val view = LinearLayout(activity).apply {
        orientation = LinearLayout.VERTICAL
        val buttons = LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(activity.label(name, 17f).apply { setSingleLine() }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(activity.button("Help") { help() })
            addView(activity.button("⋮") { }.apply {
                contentDescription = "More"
                setOnClickListener { more(it) }
            }, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { leftMargin = activity.dp(8) })
            addView(activity.button("Run", main = true) { run() }, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { leftMargin = activity.dp(8) })
        }
        addView(buttons, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        addView(problems, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
        addView(code, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f).apply { topMargin = activity.dp(8) })
        addView(serial, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
        addView(keys, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
    }

    init {
        changed()
    }

    /** While you type code, its symbols take the place of the text from the badge. */
    fun changed() {
        val coding = activity.keyboardShown && code.hasFocus()
        keys.visibility = if (coding) View.VISIBLE else View.GONE
        showPrinted(coding)
    }

    /** Only for a sketch that uses Serial, after this app has started it. */
    private fun showPrinted(coding: Boolean) {
        val source = activity.session.printed.source
        val ours = source != null && source == sent.getString(name, null)
        serial.visibility = if (ours && !coding && SERIAL.containsMatchIn(code.text)) View.VISIBLE else View.GONE
        if (!ours) return
        val text = activity.session.printed.text()
        if (text == printed.text.toString()) return
        val atEnd = !printedScroll.canScrollVertically(1)
        printed.text = text
        if (atEnd) printedScroll.post { printedScroll.scrollTo(0, printed.height) }
    }

    private fun type() {
        activity.session.type(typed.text.toString())
        typed.text.clear()
    }

    private fun help() = HelpWindow(activity, code::insertExample).show()

    private fun more(button: View) {
        PopupMenu(activity, button).apply {
            fun item(name: String, act: () -> Unit) = menu.add(name).setOnMenuItemClickListener { act(); true }
            item("Rename") { askName(activity, "Rename $name", "Rename", ::rename) }
            item("Make a copy") { open(file.parentFile!!.free(name).apply { writeText(code.text.toString()) }) }
            item("Delete") { confirmDelete() }
        }.show()
    }

    /** The program on the badge keeps its old name until the next run, which replaces it. */
    private fun rename(to: String) {
        val renamed = file.parentFile!!.free(to)
        if (!file.renameTo(renamed)) return activity.error("The sketch could not be renamed.")
        sent.edit().putString(renamed.nameWithoutExtension, sent.getString(name, null)).remove(name).apply()
        open(renamed)
    }

    private fun run() {
        activity.hideKeyboard()
        val text = code.text.toString()
        show(emptyList())
        activity.prepare({ report -> compiler.build(name, text, report) }) { result ->
            show(result.problems)
            val program = result.program ?: return@prepare
            activity.send(name, Kind.PROGRAM, 0, 0, sent.getString(name, null), { sent.edit().putString(name, it.key).apply(); changed() }) { program }
        }
    }

    private fun show(found: List<Problem>) {
        problems.removeAllViews()
        code.mark(found.map { it.line })
        problems.visibility = if (found.isEmpty()) View.GONE else View.VISIBLE
        for (problem in found.take(3)) {
            val where = if (problem.line > 0) "Line ${problem.line}: " else ""
            problems.addView(activity.label(where + problem.text, 14f).apply {
                minHeight = activity.dp(40)
                gravity = Gravity.CENTER_VERTICAL
                if (problem.line > 0) setOnClickListener { code.select(problem.line) }
            })
        }
        found.firstOrNull { it.line > 0 }?.let { code.select(it.line) }
    }

    private fun confirmDelete() {
        AlertDialog.Builder(activity).setTitle("Delete the sketch $name?")
            .setMessage("This removes the code from this phone. You cannot undo it. The program stays on the badge.")
            .setPositiveButton("Delete") { _, _ -> file.delete(); sent.edit().remove(name).apply(); activity.closeEditor() }
            .setNegativeButton("Keep", null).show()
    }
}

/**
 * A text field with line numbers and colours. A new line starts below the start of the line before it, or two spaces
 * further after a {. A } at the start of a line moves two spaces back.
 */
class CodeView(context: Context) : EditText(context) {
    var onEdit: (String) -> Unit = {}
    private val gutter = context.dp(34)
    private val numbers = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.RIGHT
        typeface = Typeface.MONOSPACE
        textSize = context.dp(11).toFloat()
    }
    private var marked = emptyList<Int>()
    private var undoing = false
    private var closed = -1

    init {
        typeface = Typeface.MONOSPACE
        textSize = 13f
        setTextColor(0xFFFFFFFF.toInt())
        gravity = Gravity.TOP
        background = pill(PANEL, context.dp(14).toFloat())
        setPadding(gutter + context.dp(8), context.dp(12), context.dp(10), context.dp(12))
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        typeface = Typeface.MONOSPACE
        contentDescription = "Sketch"
        filters = arrayOf(android.text.InputFilter { new, from, to, old, at, _ ->
            if (undoing || new.subSequence(from, to).toString() != "\n") return@InputFilter null
            val line = old.substring(0, at).substringAfterLast('\n')
            "\n" + line.takeWhile { it == ' ' || it == '\t' } + if (line.trimEnd().endsWith('{')) "  " else ""
        })
        addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) = Unit
            override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) {
                closed = if (!undoing && before == 0 && count == 1 && s[start] == '}') start else -1
            }
            override fun afterTextChanged(s: Editable) {
                val at = closed
                closed = -1
                if (at >= 2 && s.substring(0, at).substringAfterLast('\n').let { it.length >= 2 && it.isBlank() }) {
                    s.delete(at - 2, at)
                    return
                }
                marked = emptyList()
                colour(s)
                onEdit(s.toString())
            }
        })
    }

    override fun onTextContextMenuItem(id: Int): Boolean {
        undoing = id == android.R.id.undo || id == android.R.id.redo
        return try { super.onTextContextMenuItem(id) } finally { undoing = false }
    }

    fun insert(what: String) {
        val from = selectionStart.coerceAtLeast(0)
        val to = selectionEnd.coerceAtLeast(0)
        val line = text.substring(0, minOf(from, to)).substringAfterLast('\n')
        val indent = line.takeWhile { it == ' ' }
        text.replace(minOf(from, to), maxOf(from, to), what.replace("\n", "\n$indent"))
        requestFocus()
    }

    /** A whole statement gets a line of its own. A value goes where the cursor is. */
    fun insertExample(example: String) {
        if (!example.endsWith(';') && !example.endsWith('}')) return insert(example)
        val all = text.toString()
        val before = all.substring(0, selectionStart.coerceAtLeast(0)).substringAfterLast('\n')
        val after = all.substring(selectionEnd.coerceAtLeast(0)).substringBefore('\n')
        val deeper = if (before.trimEnd().endsWith('{')) "  " else ""
        insert((if (before.isBlank()) "" else "\n$deeper") + example.replace("\n", "\n$deeper") + if (after.isBlank()) "" else "\n")
    }

    fun mark(lines: List<Int>) {
        marked = lines
        invalidate()
    }

    fun select(line: Int) {
        val all = text.toString()
        var start = 0
        repeat(line - 1) { start = all.indexOf('\n', start).let { if (it < 0) return@repeat else it + 1 } }
        val end = all.indexOf('\n', start).let { if (it < 0) all.length else it }
        requestFocus()
        setSelection(start, end)
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val shown = layout ?: return
        val all = text
        var number = 1
        for (i in 0 until shown.lineCount) {
            val start = shown.getLineStart(i)
            if (start > 0 && all[start - 1] != '\n') continue
            numbers.color = if (number in marked) 0xFFFF8A80.toInt() else QUIET
            canvas.drawText("$number", gutter.toFloat(), (extendedPaddingTop + shown.getLineBaseline(i)).toFloat(), numbers)
            number++
        }
    }
}

private class Colour(val part: Part) : ForegroundColorSpan(
    when (part) {
        Part.COMMENT -> 0xFF8E96A3
        Part.TEXT -> 0xFFA8D89A
        Part.NUMBER -> 0xFFF5B87A
        Part.WORD -> 0xFFCBA6F7
        Part.BUILT_IN -> 0xFF7FD1E8
        Part.COMMAND -> 0xFFF0A3C4
    }.toInt(),
)

/** Changes only the colours that differ, so typing stays quick in a long sketch. */
fun colour(text: Spannable) {
    val wanted = Colouring.pieces(text.toString()).toMutableSet()
    for (span in text.getSpans(0, text.length, Colour::class.java)) {
        if (!wanted.remove(Piece(text.getSpanStart(span), text.getSpanEnd(span), span.part))) text.removeSpan(span)
    }
    for (piece in wanted) text.setSpan(Colour(piece.part), piece.start, piece.end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
}

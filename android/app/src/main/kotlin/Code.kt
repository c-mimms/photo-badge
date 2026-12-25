package photobadge.app

import android.app.AlertDialog
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Typeface
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import photobadge.Kind
import photobadge.Library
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
        val examples = activity.assets.list("examples")!!.map { it.removeSuffix(".ino") }
        list.removeAllViews()
        list.addView(
            activity.column(
                activity.button("New sketch", main = true) { askName() },
                *sketches.map { file -> line(file.nameWithoutExtension, "Edit") { open(file) } }.toTypedArray(),
                activity.label("Examples", 18f).apply { setPadding(0, activity.dp(16), 0, 0) },
                *examples.map { name -> line(name, "Copy") { create(name, activity.assets.open("examples/$name.ino").use { it.reader().readText() }) } }.toTypedArray(),
            ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) },
        )
    }

    private fun line(name: String, action: String, onClick: () -> Unit) = LinearLayout(activity).apply {
        gravity = Gravity.CENTER_VERTICAL
        addView(activity.label(name, 16f), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
        addView(activity.button(action, onClick = onClick).apply { contentDescription = "$action $name" })
    }

    private fun askName() {
        val field = activity.nameField("SKETCH")
        val edge = activity.dp(24)
        AlertDialog.Builder(activity).setTitle("Name the sketch")
            .setView(activity.column(field).apply { setPadding(edge, edge / 2, edge, 0) })
            .setPositiveButton("Create") { _, _ -> create(field.text.toString().ifBlank { "SKETCH" }, FRESH) }
            .setNegativeButton("Cancel", null).show()
    }

    private fun create(name: String, text: String) {
        val clean = Library.clean(name.filter { it.isLetterOrDigit() || it in " -_" })
        val file = File(folder, Library.unique(clean, folder.listFiles()!!.map { it.nameWithoutExtension }) + ".ino")
        file.writeText(text)
        open(file)
    }

    private fun open(file: File) = SketchEditor(activity, compiler, file).let { activity.edit(it.view, scrolls = false, watch = it::showPrinted) }
}

class SketchEditor(private val activity: MainActivity, private val compiler: Compiler, private val file: File) {
    private val name = file.nameWithoutExtension
    private val code = CodeView(activity).apply {
        setText(file.readText())
        addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) = Unit
            override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) = Unit
            override fun afterTextChanged(s: Editable) = file.writeText(s.toString())
        })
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
        hint = "Type to the sketch"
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
    val view = LinearLayout(activity).apply {
        orientation = LinearLayout.VERTICAL
        val buttons = LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(activity.label(name, 17f).apply { setSingleLine() }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(activity.button("Delete") { confirmDelete() })
            addView(activity.button("Run", main = true) { run() }, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { leftMargin = activity.dp(8) })
        }
        addView(buttons, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        addView(problems, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
        addView(code, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f).apply { topMargin = activity.dp(8) })
        addView(serial, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
    }

    init {
        showPrinted()
    }

    /** Only for a sketch that uses Serial, after this app has started it. */
    fun showPrinted() {
        val source = activity.session.printed.source
        val ours = source != null && source == sent.getString(name, null)
        serial.visibility = if (ours && SERIAL.containsMatchIn(code.text)) View.VISIBLE else View.GONE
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

    private fun run() {
        val text = code.text.toString()
        show(emptyList())
        activity.prepare({ report -> compiler.build(name, text, report) }) { result ->
            show(result.problems)
            val program = result.program ?: return@prepare
            activity.send(name, Kind.PROGRAM, 0, 0, sent.getString(name, null), { sent.edit().putString(name, it.key).apply(); showPrinted() }) { program }
        }
    }

    private fun show(found: List<Problem>) {
        problems.removeAllViews()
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

/** A text field with line numbers. A new line starts below the start of the line before it, or two spaces further after a {. */
class CodeView(context: Context) : EditText(context) {
    private val gutter = context.dp(34)
    private val numbers = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = QUIET
        textAlign = Paint.Align.RIGHT
        typeface = Typeface.MONOSPACE
        textSize = context.dp(11).toFloat()
    }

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
            if (new.subSequence(from, to).toString() != "\n") return@InputFilter null
            val line = old.substring(0, at).substringAfterLast('\n')
            "\n" + line.takeWhile { it == ' ' || it == '\t' } + if (line.trimEnd().endsWith('{')) "  " else ""
        })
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
            canvas.drawText("$number", gutter.toFloat(), (extendedPaddingTop + shown.getLineBaseline(i)).toFloat(), numbers)
            number++
        }
    }
}

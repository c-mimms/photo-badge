package photobadge.app

import android.app.Dialog
import android.graphics.Typeface
import android.text.Editable
import android.text.InputType
import android.text.SpannableString
import android.text.TextWatcher
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import photobadge.Entry
import photobadge.Reference

/** Everything a sketch can use. It covers the editor, so the code and the cursor stay as they are. */
class HelpWindow(private val activity: MainActivity, private val insert: ((String) -> Unit)? = null) {
    private val dialog = Dialog(activity, R.style.App)
    private val list = activity.column(gap = 8).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }
    private val scroll = ScrollView(activity).apply {
        isVerticalScrollBarEnabled = false
        addView(list)
    }
    private val field = EditText(activity).apply {
        hint = "Search the help"
        setSingleLine()
        setTextColor(0xFFFFFFFF.toInt())
        setHintTextColor(QUIET)
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) = Unit
            override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) = Unit
            override fun afterTextChanged(s: Editable) = fill()
        })
    }

    fun show() {
        val top = LinearLayout(activity).apply {
            gravity = android.view.Gravity.CENTER_VERTICAL
            minimumHeight = activity.dp(56)
            addView(activity.label("Help", 22f), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(activity.button("Close") { dialog.dismiss() })
        }
        dialog.setContentView(LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            isFocusableInTouchMode = true
            addView(top)
            addView(field, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
            addView(scroll, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
            setOnApplyWindowInsetsListener { v, insets ->
                val edge = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout() or WindowInsets.Type.ime())
                v.setPadding(edge.left + activity.dp(16), edge.top + activity.dp(4), edge.right + activity.dp(16), edge.bottom)
                WindowInsets.CONSUMED
            }
        })
        dialog.window!!.setLayout(MATCH_PARENT, MATCH_PARENT)
        dialog.window!!.setDecorFitsSystemWindows(false)
        fill()
        dialog.show()
    }

    private fun fill() {
        list.removeAllViews()
        val found = Reference.search(field.text.toString())
        if (found.isEmpty()) add(activity.label("No results. Try a shorter or different word.", 15f, QUIET))
        else if (insert != null) add(activity.label("Tap a function to add an example of it to your sketch.", 14f, QUIET))
        for (topic in found) {
            add(activity.label(topic.title, 18f).apply {
                setPadding(0, activity.dp(16), 0, 0)
                isAccessibilityHeading = true
            })
            for (entry in topic.entries) add(card(entry))
        }
        scroll.scrollTo(0, 0)
    }

    private fun card(entry: Entry): View {
        val example = entry.example
        val use = if (insert == null || example == null) null else {
            { insert.invoke(example); dialog.dismiss() }
        }
        return activity.card(use).apply {
            val title = activity.label("", 14f)
            if ('(' !in entry.title) title.text = entry.title
            else {
                title.typeface = Typeface.MONOSPACE
                title.text = SpannableString(entry.title).also(::colour)
            }
            addView(title)
            addView(activity.label(entry.text, 14f, QUIET).apply { setPadding(0, activity.dp(4), 0, 0) })
        }
    }

    private fun add(view: View) = list.addView(view, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = activity.dp(8) })
}

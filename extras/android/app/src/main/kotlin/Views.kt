package photobadge.app

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PointF
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.LinearLayout
import android.widget.TextView
import photobadge.SIDE
import kotlin.math.max

const val PANEL = 0xFF1B1D22.toInt()
const val QUIET = 0xFFA3A8B0.toInt()

fun Context.dp(v: Int) = (v * resources.displayMetrics.density).toInt()
val Context.accent get() = getColor(android.R.color.system_accent1_200)

fun pill(color: Int, radius: Float) = GradientDrawable().apply { setColor(color); cornerRadius = radius }

fun Context.label(text: String, size: Float = 15f, color: Int = Color.WHITE) = TextView(this).apply {
    this.text = text
    textSize = size
    setTextColor(color)
}

fun Context.button(text: String, main: Boolean = false, onClick: () -> Unit) = label(text, 15f, if (main) Color.BLACK else Color.WHITE).apply {
    gravity = Gravity.CENTER
    minHeight = dp(48)
    setPadding(dp(18), dp(10), dp(18), dp(10))
    val shape = pill(if (main) accent else 0xFF2C2F36.toInt(), dp(24).toFloat())
    background = android.graphics.drawable.RippleDrawable(android.content.res.ColorStateList.valueOf(0x40FFFFFF), shape, null)
    accessibilityDelegate = object : View.AccessibilityDelegate() {
        override fun onInitializeAccessibilityNodeInfo(host: View, info: android.view.accessibility.AccessibilityNodeInfo) {
            super.onInitializeAccessibilityNodeInfo(host, info)
            info.className = "android.widget.Button"
        }
    }
    setOnClickListener { onClick() }
}

/** A panel that you can tap as a whole. */
fun Context.card(onClick: (() -> Unit)?) = LinearLayout(this).apply {
    orientation = LinearLayout.VERTICAL
    setPadding(dp(14), dp(10), dp(14), dp(10))
    val shape = pill(PANEL, dp(14).toFloat())
    background = if (onClick == null) shape else android.graphics.drawable.RippleDrawable(android.content.res.ColorStateList.valueOf(0x40FFFFFF), shape, null)
    if (onClick != null) setOnClickListener { onClick() }
}

fun Context.column(vararg views: View, gap: Int = 12) = stack(LinearLayout.VERTICAL, gap, views)

/** Shares the width evenly. */
fun Context.row(vararg views: View, gap: Int = 8) = stack(LinearLayout.HORIZONTAL, gap, views).apply {
    for (v in views) (v.layoutParams as LinearLayout.LayoutParams).apply { width = 0; weight = 1f }
}

private fun Context.stack(direction: Int, gap: Int, views: Array<out View>) = LinearLayout(this).apply {
    orientation = direction
    views.forEachIndexed { i, v ->
        val wide = if (direction == LinearLayout.VERTICAL) MATCH_PARENT else WRAP_CONTENT
        addView(v, LinearLayout.LayoutParams(wide, WRAP_CONTENT).apply {
            if (i > 0) if (direction == LinearLayout.VERTICAL) topMargin = dp(gap) else leftMargin = dp(gap)
        })
    }
}

/** A square that shows the round screen and darkens what the badge cannot show. */
abstract class ScreenView(context: Context) : View(context) {
    private val outside = Path()
    private val shade = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0xB0000000.toInt() }
    private val rim = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFF5B606A.toInt()
        style = Paint.Style.STROKE
        strokeWidth = context.dp(2).toFloat()
    }

    protected val unit get() = width / SIDE.toFloat()

    override fun onMeasure(w: Int, h: Int) {
        val limit = if (MeasureSpec.getMode(h) == MeasureSpec.UNSPECIFIED) Int.MAX_VALUE else MeasureSpec.getSize(h)
        val side = minOf(MeasureSpec.getSize(w), limit)
        setMeasuredDimension(side, side)
    }

    override fun onSizeChanged(w: Int, h: Int, oldW: Int, oldH: Int) {
        outside.reset()
        outside.fillType = Path.FillType.EVEN_ODD
        outside.addRect(0f, 0f, w.toFloat(), h.toFloat(), Path.Direction.CW)
        outside.addCircle(w / 2f, h / 2f, w / 2f, Path.Direction.CW)
    }

    protected fun drawGlass(canvas: Canvas) {
        canvas.drawPath(outside, shade)
        canvas.drawCircle(width / 2f, height / 2f, width / 2f - rim.strokeWidth / 2, rim)
    }
}

class PictureView(context: Context) : ScreenView(context) {
    var picture: Bitmap? = null
        set(value) { field = value; invalidate() }

    override fun onDraw(canvas: Canvas) {
        picture?.let { canvas.drawBitmap(it, Matrix().apply { setScale(unit * SIDE / it.width, unit * SIDE / it.height) }, Paint(Paint.FILTER_BITMAP_FLAG)) }
        drawGlass(canvas)
    }
}

/** Drag to move, pinch to zoom. The picture always covers the screen. */
class CropView(context: Context) : ScreenView(context) {
    private var picture: Bitmap? = null
    private var zoom = 1f
    private var x = SIDE / 2f
    private var y = SIDE / 2f
    private var lastX = 0f
    private var lastY = 0f

    private val pinch = ScaleGestureDetector(context, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
        override fun onScale(d: ScaleGestureDetector): Boolean {
            val next = (zoom * d.scaleFactor).coerceIn(1f, 8f)
            val by = next / zoom
            x = d.focusX / unit + (x - d.focusX / unit) * by
            y = d.focusY / unit + (y - d.focusY / unit) * by
            zoom = next
            settle()
            return true
        }
    })

    fun show(bitmap: Bitmap) {
        picture = bitmap
        settle()
    }

    private fun scale(p: Bitmap) = SIDE.toFloat() / minOf(p.width, p.height) * zoom

    private fun settle() {
        val p = picture ?: return
        val w = p.width * scale(p) / 2
        val h = p.height * scale(p) / 2
        x = x.coerceIn(SIDE - w, max(w, SIDE - w))
        y = y.coerceIn(SIDE - h, max(h, SIDE - h))
        invalidate()
    }

    /** Maps a picture of the same shape onto the 360 by 360 screen. */
    fun crop(p: Bitmap) = Matrix().apply {
        val s = scale(p)
        setScale(s, s)
        postTranslate(x - p.width * s / 2, y - p.height * s / 2)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        parent.requestDisallowInterceptTouchEvent(true)
        pinch.onTouchEvent(e)
        var cx = 0f
        var cy = 0f
        val lifted = if (e.actionMasked == MotionEvent.ACTION_POINTER_UP) e.actionIndex else -1
        val fingers = (0 until e.pointerCount).filter { it != lifted }
        for (i in fingers) { cx += e.getX(i) / fingers.size; cy += e.getY(i) / fingers.size }
        if (e.actionMasked == MotionEvent.ACTION_MOVE) {
            x += (cx - lastX) / unit
            y += (cy - lastY) / unit
            settle()
        }
        lastX = cx
        lastY = cy
        return true
    }

    override fun onDraw(canvas: Canvas) {
        picture?.let {
            canvas.save()
            canvas.scale(unit, unit)
            canvas.drawBitmap(it, crop(it), Paint(Paint.FILTER_BITMAP_FLAG))
            canvas.restore()
        }
        drawGlass(canvas)
    }
}

class DrawView(context: Context, private val onChange: () -> Unit) : ScreenView(context) {
    val picture: Bitmap = Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888).apply { eraseColor(Color.BLACK) }
    private val page = Canvas(picture)
    private val brush = Paint(Paint.ANTI_ALIAS_FLAG).apply { strokeCap = Paint.Cap.ROUND }
    private val fingers = mutableMapOf<Int, PointF>()
    var color = Color.WHITE
    var size = 14f

    fun clear() {
        picture.eraseColor(Color.BLACK)
        invalidate()
        onChange()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        parent.requestDisallowInterceptTouchEvent(true)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val i = e.actionIndex
                fingers[e.getPointerId(i)] = PointF(e.getX(i) / unit, e.getY(i) / unit)
                lineTo(e.getPointerId(i), e.getX(i), e.getY(i))
            }
            MotionEvent.ACTION_MOVE -> for (i in 0 until e.pointerCount) {
                for (h in 0 until e.historySize) lineTo(e.getPointerId(i), e.getHistoricalX(i, h), e.getHistoricalY(i, h))
                lineTo(e.getPointerId(i), e.getX(i), e.getY(i))
            }
        }
        invalidate()
        onChange()
        return true
    }

    private fun lineTo(finger: Int, px: Float, py: Float) {
        val from = fingers[finger] ?: return
        brush.color = color
        brush.strokeWidth = size
        page.drawLine(from.x, from.y, px / unit, py / unit, brush)
        from.set(px / unit, py / unit)
    }

    override fun onDraw(canvas: Canvas) {
        canvas.save()
        canvas.scale(unit, unit)
        canvas.drawBitmap(picture, 0f, 0f, Paint(Paint.FILTER_BITMAP_FLAG))
        canvas.restore()
        drawGlass(canvas)
    }
}

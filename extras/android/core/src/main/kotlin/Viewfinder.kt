package photobadge

import java.io.ByteArrayOutputStream
import java.io.IOException

/** Shows JPEG pictures of 180 by 180 on the badge without saving them. programs/viewfinder.c does the work there. */
class Viewfinder(private val program: ByteArray) {
    private var ready = false
    private var area = 0
    private var functions = 0

    /** The badge may show or run something else by now, so the next picture starts over. */
    fun startOver() {
        ready = false
    }

    fun show(badge: Badge, jpeg: ByteArray) {
        try {
            if (!ready) prepare(badge)
            write(badge, area + PICTURE, le32(jpeg.size) + jpeg)
            val result = badge.command(0x22, le32(area) + le32(functions))
            if (result.size != 4) throw Busy()
            val problem = u32(result, 0)
            if (problem != 0) throw IOException("The badge could not show the picture (error $problem).")
        } catch (e: IOException) {
            ready = false
            throw e
        }
    }

    private fun prepare(badge: Badge) {
        if (program.size > PICTURE) throw IOException("The viewfinder program is too big.")
        badge.stopProgram()
        val now = badge.status()
        area = now.programArea
        functions = now.functions
        badge.run(0x10, le16(0) + le16(0) + le16(SIDE) + le16(SIDE) + le16(0))
        write(badge, area, program)
        ready = true
    }

    private fun write(badge: Badge, address: Int, data: ByteArray) {
        for (at in data.indices step PIECE) badge.run(0x21, le32(address + at) + data.copyOfRange(at, minOf(at + PIECE, data.size)))
    }

    companion object {
        const val SIZE = SIDE / 2
        const val MAX_JPEG = 16 * 1024 - 4
        private const val PICTURE = 0x8000
        private const val PIECE = 8188

        /** Removes the parts of a JPEG that a decoder does not need, such as its color profile. */
        fun lean(jpeg: ByteArray): ByteArray {
            val out = ByteArrayOutputStream(jpeg.size)
            out.write(jpeg, 0, 2)
            var at = 2
            while (at + 4 <= jpeg.size) {
                val marker = jpeg[at + 1].toInt() and 255
                if (marker == 0xDA) break
                val size = 2 + ((jpeg[at + 2].toInt() and 255) shl 8) + (jpeg[at + 3].toInt() and 255)
                if (marker !in 0xE0..0xEF && marker != 0xFE) out.write(jpeg, at, size)
                at += size
            }
            out.write(jpeg, at, jpeg.size - at)
            return out.toByteArray()
        }
    }
}

/** One picture from a camera: brightness for each pixel, and color for each block of 2 by 2 pixels. */
class CameraFrame(
    private val width: Int, private val height: Int,
    private val y: ByteArray, private val yRow: Int,
    private val u: ByteArray, private val v: ByteArray, private val colorRow: Int, private val colorStep: Int,
) {
    /** The square in the middle as opaque ARGB pixels, turned clockwise by 0, 90, 180 or 270 degrees and then mirrored. */
    fun square(side: Int, turn: Int, mirror: Boolean): IntArray {
        val from = minOf(width, height)
        val left = (width - from) / 2
        val top = (height - from) / 2
        val steps = IntArray(side) { it * from / side }
        val out = IntArray(side * side)
        for (row in 0 until side) for (column in 0 until side) {
            val across = steps[if (mirror) side - 1 - column else column]
            val down = steps[row]
            val px = left + when (turn) { 90 -> down; 180 -> from - 1 - across; 270 -> from - 1 - down; else -> across }
            val py = top + when (turn) { 90 -> from - 1 - across; 180 -> from - 1 - down; 270 -> across; else -> down }
            out[row * side + column] = pixel(px, py)
        }
        return out
    }

    private fun pixel(px: Int, py: Int): Int {
        val light = y[py * yRow + px].toInt() and 255
        val at = py / 2 * colorRow + px / 2 * colorStep
        val cb = (u[at].toInt() and 255) - 128
        val cr = (v[at].toInt() and 255) - 128
        val red = light + (359 * cr shr 8)
        val green = light - (88 * cb + 183 * cr shr 8)
        val blue = light + (454 * cb shr 8)
        return (255 shl 24) or (red.coerceIn(0, 255) shl 16) or (green.coerceIn(0, 255) shl 8) or blue.coerceIn(0, 255)
    }
}

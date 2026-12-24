package photobadge

import kotlin.math.abs
import kotlin.math.max

const val SIDE = 360
private const val COLS = SIDE / 4
private const val BAND_ROWS = 4

/** Packs pictures the way firmware/src/badge_codec.c unpacks them. A port of tools/rwenc.c and tools/rwvideo.py. */
object Codec {
    private fun mix(a: Int, b: Int): Int {
        val r = (2 * (a shr 11) + (b shr 11)) / 3
        val g = (2 * (a shr 5 and 63) + (b shr 5 and 63)) / 3
        val l = (2 * (a and 31) + (b and 31)) / 3
        return r shl 11 or (g shl 5) or l
    }

    /** rgb holds 3 bytes for each pixel. Every 4 by 4 block becomes 8 bytes: two colours and 2 bits for each pixel. */
    fun encodeBlocks(rgb: ByteArray, w: Int, h: Int): ByteArray {
        val out = ByteArray(w * h / 2)
        val p = FloatArray(48)
        val mean = FloatArray(3)
        val v = FloatArray(3)
        val c = IntArray(4)
        var o = 0
        for (by in 0 until h step 4) for (bx in 0 until w step 4) {
            mean.fill(0f)
            for (i in 0 until 16) for (k in 0 until 3) {
                val x = (rgb[((by + i / 4) * w + bx + i % 4) * 3 + k].toInt() and 255).toFloat()
                p[i * 3 + k] = x
                mean[k] += x / 16
            }
            var c0 = 0f; var c1 = 0f; var c2 = 0f; var c3 = 0f; var c4 = 0f; var c5 = 0f
            for (i in 0 until 16) {
                val r = p[i * 3] - mean[0]
                val g = p[i * 3 + 1] - mean[1]
                val b = p[i * 3 + 2] - mean[2]
                c0 += r * r; c1 += r * g; c2 += r * b
                c3 += g * g; c4 += g * b; c5 += b * b
            }
            if (c0 >= c3 && c0 >= c5) { v[0] = c0; v[1] = c1; v[2] = c2 }
            else if (c3 >= c5) { v[0] = c1; v[1] = c3; v[2] = c4 }
            else { v[0] = c2; v[1] = c4; v[2] = c5 }
            for (pass in 0 until 6) {
                val a = c0 * v[0] + c1 * v[1] + c2 * v[2]
                val b = c1 * v[0] + c3 * v[1] + c4 * v[2]
                val d = c2 * v[0] + c4 * v[1] + c5 * v[2]
                val m = max(abs(a), max(abs(b), abs(d)))
                if (m < 1e-6f) break
                v[0] = a / m; v[1] = b / m; v[2] = d / m
            }
            val vv = v[0] * v[0] + v[1] * v[1] + v[2] * v[2]
            var lo = 0f
            var hi = 0f
            if (vv > 0) for (i in 0 until 16) {
                val t = ((p[i * 3] - mean[0]) * v[0] + (p[i * 3 + 1] - mean[1]) * v[1] + (p[i * 3 + 2] - mean[2]) * v[2]) / vv
                if (t < lo) lo = t
                if (t > hi) hi = t
            }
            val inset = (hi - lo) / 16
            lo += inset
            hi -= inset
            for (e in 0 until 2) {
                var colour = 0
                for (k in 0 until 3) {
                    val top = if (k == 1) 63f else 31f
                    val x = mean[k] + v[k] * (if (e == 1) hi else lo)
                    val q = ((if (x < 0) 0f else if (x > 255) 255f else x) * top / 255 + 0.5f).toInt()
                    colour = colour or (q shl (if (k == 0) 11 else if (k == 1) 5 else 0))
                }
                c[e] = colour
            }
            c[2] = mix(c[0], c[1])
            c[3] = mix(c[1], c[0])
            out[o] = c[0].toByte(); out[o + 1] = (c[0] shr 8).toByte()
            out[o + 2] = c[1].toByte(); out[o + 3] = (c[1] shr 8).toByte()
            for (y in 0 until 4) {
                var bits = 0
                for (x in 0 until 4) {
                    val i = (y * 4 + x) * 3
                    var best = 0
                    var least = 1e9f
                    for (j in 0 until 4) {
                        val r = (c[j] shr 11) * 255f / 31 - p[i]
                        val g = (c[j] shr 5 and 63) * 255f / 63 - p[i + 1]
                        val b = (c[j] and 31) * 255f / 31 - p[i + 2]
                        val d = r * r + g * g + b * b
                        if (d < least - 0.01f) { least = d; best = j }
                    }
                    bits = bits or (best shl (x * 2))
                }
                out[o + 4 + y] = bits.toByte()
            }
            o += 8
        }
        return out
    }

    private class Output(size: Int) {
        val bytes = ByteArray(size)
        var n = 0
        fun put(v: Int) { bytes[n++] = v.toByte() }
        fun putLength(length: Int) {
            var left = length - 15
            while (left >= 255) { put(255); left -= 255 }
            put(left)
        }
        fun copy(from: ByteArray, at: Int, count: Int) {
            from.copyInto(bytes, n, at, at + count)
            n += count
        }
    }

    private fun word(b: ByteArray, i: Int) =
        (b[i].toInt() and 255) or (b[i + 1].toInt() and 255 shl 8) or (b[i + 2].toInt() and 255 shl 16) or (b[i + 3].toInt() shl 24)

    private fun hash(b: ByteArray, i: Int) = word(b, i) * -1640531535 ushr 16

    fun lz4Encode(data: ByteArray): ByteArray {
        val n = data.size
        val out = Output(n + n / 255 + 16)
        val head = IntArray(65536) { -1 }
        val prev = IntArray(n)
        var literal = 0
        var i = 0
        while (i < n) {
            var best = 0
            var from = 0
            if (i + 12 < n) {
                var tries = 64
                var j = head[hash(data, i)]
                while (j >= 0 && tries-- > 0) {
                    var k = 0
                    while (i + k < n - 5 && data[j + k] == data[i + k]) k++
                    if (k > best) { best = k; from = j }
                    j = prev[j]
                }
            }
            val step = if (best >= 4) best else 1
            for (k in i until i + step) if (k + 4 <= n) {
                val h = hash(data, k)
                prev[k] = head[h]
                head[h] = k
            }
            if (best >= 4) {
                val l = i - literal
                val m = best - 4
                out.put((if (l < 15) l else 15) shl 4 or (if (m < 15) m else 15))
                if (l >= 15) out.putLength(l)
                out.copy(data, literal, l)
                out.put(i - from)
                out.put(i - from shr 8)
                if (m >= 15) out.putLength(m)
                literal = i + best
            }
            i += step
        }
        val l = n - literal
        out.put((if (l < 15) l else 15) shl 4)
        if (l >= 15) out.putLength(l)
        out.copy(data, literal, l)
        return out.bytes.copyOf(out.n)
    }

    private fun lz4Decode(data: ByteArray, start: Int, end: Int, size: Int): ByteArray {
        val out = ByteArray(size)
        var i = start
        var pos = 0
        fun length(first: Int): Int {
            var n = first
            if (n == 15) do { val c = data[i++].toInt() and 255; n += c } while (c == 255)
            return n
        }
        while (i < end) {
            val token = data[i++].toInt() and 255
            val l = length(token shr 4)
            data.copyInto(out, pos, i, i + l)
            i += l
            pos += l
            if (i >= end) break
            val back = u16(data, i)
            i += 2
            repeat(length(token and 15) + 4) { out[pos] = out[pos - back]; pos++ }
        }
        return out
    }

    /** Draws one stored frame into 360 by 360 ARGB pixels. */
    fun decodeFrame(frame: ByteArray, pixels: IntArray) {
        var at = 0
        while (at + 2 <= frame.size) {
            val n = u16(frame, at)
            at += 2
            val (x0, y0, w, h) = List(4) { u16(frame, at + it * 2) }
            require(x0 + w <= SIDE && y0 + h <= SIDE) { "damaged picture" }
            val size = w * h / 2
            val blocks = if (frame[at + 8].toInt() and 2 != 0) lz4Decode(frame, at + 9, at + n, size)
                         else frame.copyOfRange(at + 9, at + 9 + size)
            at += n
            val c = IntArray(4)
            for (b in 0 until size / 8) {
                c[0] = u16(blocks, b * 8)
                c[1] = u16(blocks, b * 8 + 2)
                c[2] = mix(c[0], c[1])
                c[3] = mix(c[1], c[0])
                for (y in 0 until 4) for (x in 0 until 4) {
                    val v = c[blocks[b * 8 + 4 + y].toInt() shr (x * 2) and 3]
                    pixels[(y0 + b / (w / 4) * 4 + y) * SIDE + x0 + b % (w / 4) * 4 + x] =
                        (255 shl 24) or ((v shr 11) * 255 / 31 shl 16) or ((v shr 5 and 63) * 255 / 63 shl 8) or ((v and 31) * 255 / 31)
                }
            }
        }
    }
}

/** Turns frames into lists of rectangles. Each frame holds only the blocks that changed since the one before. */
class Packer(private val tolerance: Int = 0) {
    private var drawn: ByteArray? = null

    fun add(rgb: ByteArray): List<ByteArray> {
        val changed = changes(rgb)
        val blocks = Codec.encodeBlocks(rgb, SIDE, SIDE)
        val out = mutableListOf<ByteArray>()
        for (y in 0 until COLS step BAND_ROWS) {
            val h = minOf(BAND_ROWS, COLS - y)
            var first = -1
            var last = -1
            for (x in 0..COLS) {
                val here = x < COLS && (y until y + h).any { changed[it * COLS + x] && ON_GLASS[it * COLS + x] }
                if (here && first >= 0 && x - last > 3 || x == COLS && first >= 0) {
                    out += piece(blocks, first, y, last - first + 1, h)
                    first = -1
                }
                if (here) {
                    if (first < 0) first = x
                    last = x
                }
            }
        }
        return out
    }

    private fun changes(rgb: ByteArray): BooleanArray {
        val before = drawn ?: return BooleanArray(COLS * COLS) { true }.also { drawn = rgb.copyOf() }
        return BooleanArray(COLS * COLS) { block ->
            val rows = (0 until 4).map { ((block / COLS * 4 + it) * SIDE + block % COLS * 4) * 3 }
            val moved = rows.any { at ->
                (at until at + 12).any { abs((rgb[it].toInt() and 255) - (before[it].toInt() and 255)) > tolerance }
            }
            if (moved) rows.forEach { rgb.copyInto(before, it, it, it + 12) }
            moved
        }
    }

    private fun piece(blocks: ByteArray, x: Int, y: Int, w: Int, h: Int): ByteArray {
        val raw = ByteArray(w * h * 8)
        for (r in 0 until h) {
            val at = ((y + r) * COLS + x) * 8
            blocks.copyInto(raw, r * w * 8, at, at + w * 8)
        }
        val small = Codec.lz4Encode(raw)
        val packed = small.size < raw.size
        return le16(x * 4) + le16(y * 4) + le16(w * 4) + le16(h * 4) + byteArrayOf(if (packed) 3 else 1) + if (packed) small else raw
    }

    companion object {
        /** The screen is round. True where any part of the block shows. */
        private val ON_GLASS = BooleanArray(COLS * COLS) {
            fun away(v: Int) = max(abs(v * 4 + 2 - SIDE / 2) - 2, 0)
            val dx = away(it % COLS)
            val dy = away(it / COLS)
            dx * dx + dy * dy < (SIDE / 2 + 2) * (SIDE / 2 + 2)
        }

        /** The form a frame has inside a library item. */
        fun stored(rects: List<ByteArray>): ByteArray {
            val size = rects.sumOf { it.size + 2 }
            val out = java.io.ByteArrayOutputStream(size + 4)
            out.write(le32(size))
            for (r in rects) {
                out.write(le16(r.size))
                out.write(r)
            }
            return out.toByteArray()
        }
    }
}

fun le16(v: Int) = byteArrayOf(v.toByte(), (v shr 8).toByte())
fun le32(v: Int) = le16(v) + le16(v shr 16)
fun u16(b: ByteArray, i: Int) = (b[i].toInt() and 255) or (b[i + 1].toInt() and 255 shl 8)
fun u32(b: ByteArray, i: Int) = u16(b, i) or (u16(b, i + 2) shl 16)

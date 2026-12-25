package photobadge

import java.io.IOException
import java.util.concurrent.CancellationException

enum class Kind(val code: Int) { PROGRAM(1), RAW_PHOTO(2), RAW_VIDEO(3), PACKED(4) }

data class Item(val address: Int, val kind: Kind, val size: Int, val sequence: Int, val name: String, val fps: Int, val frames: Int) {
    val space get() = Library.space(size)

    /** Tells this item from every other one, also from a later one of the same name. */
    val key get() = "$address $sequence $name"

    val isVideo get() = kind == Kind.RAW_VIDEO || kind == Kind.PACKED && frames > 1
}

class Library(private val badge: Badge) {
    fun items(): List<Item> {
        val count = badge.command(0x33)
        if (count.firstOrNull() == 0xFE.toByte()) throw Busy()
        val found = mutableListOf<Item>()
        var index = 0
        do {
            val r = badge.command(0x35, byteArrayOf(index.toByte()))
            val total = r[0].toInt() and 255
            val here = (r.size - 1) / ENTRY
            if (here == 0 && index < total) throw IOException("The badge sent only part of its library list.")
            for (i in 0 until here) {
                val at = 1 + i * ENTRY
                val name = String(r, at + 20, 24, Charsets.ISO_8859_1).substringBefore('\u0000')
                Kind.entries.find { it.code == u32(r, at + 8) }?.let {
                    found += Item(u32(r, at), it, u32(r, at + 12), u32(r, at + 16), name, u32(r, at + 44), u32(r, at + 48))
                }
            }
            index += here
        } while (index < total)
        return found
    }

    fun read(address: Int, size: Int): ByteArray {
        val out = java.io.ByteArrayOutputStream(size)
        while (out.size() < size) {
            val n = minOf(SECTOR, size - out.size())
            val r = badge.command(0x30, le32(address + out.size()) + le16(n))
            if (r.size != n) throw if (r.firstOrNull() == 0xFE.toByte()) Busy() else IOException("The badge sent only part of its data.")
            out.write(r)
        }
        return out.toByteArray()
    }

    /** The first picture of a packed photo or video. */
    fun firstFrame(item: Item): ByteArray {
        val start = item.address + HEADER
        val size = u32(read(start, 4), 0)
        if (size !in 1..minOf(item.size - 4, SIDE * SIDE)) throw IOException("damaged picture")
        return read(start + 4, size)
    }

    fun open(item: Item) {
        badge.stopProgram()
        val index = items().indexOfFirst { it.address == item.address && it.sequence == item.sequence }
        if (index < 0) throw IOException("${item.name} is no longer on the badge.")
        badge.post(0x34, byteArrayOf(index.toByte()))
    }

    fun remove(item: Item) {
        if (items().none { it.address == item.address && it.sequence == item.sequence }) return
        badge.run(0x31, le32(item.address))
        badge.command(0x33)
    }

    /**
     * Keeps the names unique. The new item takes the place of the one whose key is in replace.
     * Progress runs from 0 to 1 and returns false to cancel.
     */
    fun add(
        kind: Kind, name: String, data: ByteArray, fps: Int = 0, frames: Int = 0, replace: String? = null,
        progress: (Float) -> Boolean = { true },
    ): Item {
        val items = items()
        val old = items.find { it.key == replace }
        if (items.size >= MAX_ITEMS) throw IOException("The badge holds $MAX_ITEMS items at most. Delete one first.")
        val finalName = unique(clean(name), items.filter { it != old }.map { it.name })
        val sequence = (items.maxOfOrNull { it.sequence } ?: 0) + 1
        val address = findSpace(items, space(data.size))
        val header = "BDG1".toByteArray() + le32(kind.code) + le32(data.size) + le32(sequence) +
            finalName.toByteArray(Charsets.US_ASCII).copyOf(24) + le32(fps) + le32(frames) + ByteArray(16)
        val first = data.copyOf(minOf(data.size, SECTOR - HEADER))
        val sectors = space(data.size) / SECTOR + 1
        var written = 0

        fun store(at: Int, bytes: ByteArray) {
            storeSector(at, bytes)
            written++
            if (!progress(written.toFloat() / sectors)) throw CancellationException()
        }

        store(address, ByteArray(HEADER) { 0xFF.toByte() } + first)
        for (i in SECTOR - HEADER until data.size step SECTOR) {
            store(address + HEADER + i, data.copyOfRange(i, minOf(i + SECTOR, data.size)))
        }
        store(address, header + first)
        if (old != null) badge.run(0x31, le32(old.address))
        badge.command(0x33)
        return Item(address, kind, data.size, sequence, finalName, fps, frames)
    }

    /** Erases, writes and checks one sector. After a lost packet it does that sector again. */
    private fun storeSector(at: Int, data: ByteArray) {
        repeat(8) {
            try {
                badge.run(0x31, le32(at), 4000)
                for (i in data.indices step CHUNK) {
                    badge.run(0x32, le32(at + i) + data.copyOfRange(i, minOf(i + CHUNK, data.size)), 4000)
                }
                if (badge.command(0x30, le32(at) + le16(data.size), 4000).contentEquals(data)) return
            } catch (e: Closed) {
                throw e
            } catch (e: Busy) {
                throw e
            } catch (e: IOException) {
                badge.resync()
            }
        }
        throw IOException("The badge did not store the data correctly.")
    }

    companion object {
        const val START = 0x250000
        const val END = 0x7E0000
        const val SECTOR = 4096
        const val HEADER = 64
        const val MAX_PROGRAM = 48 * 1024
        const val MAX_ITEMS = 64
        private const val CHUNK = 2048
        private const val ENTRY = 52

        fun space(size: Int) = (HEADER + size + SECTOR - 1) / SECTOR * SECTOR

        fun findSpace(items: List<Item>, need: Int): Int {
            var at = START
            for (it in items.sortedBy { it.address }) {
                if (it.address - at >= need) return at
                at = it.address + it.space
            }
            if (END - at < need) throw IOException("There is not enough room on the badge. Delete something first.")
            return at
        }

        /** The largest item that still fits. */
        fun largestGap(items: List<Item>): Int {
            var at = START
            var best = 0
            for (it in items.sortedBy { it.address }) {
                best = maxOf(best, it.address - at)
                at = it.address + it.space
            }
            return maxOf(best, END - at)
        }

        /** The badge draws capitals, digits and common signs only. */
        fun clean(name: String) = name.uppercase().filter { it in ' '..'_' }.trim().take(NAME_MAX).ifEmpty { "ITEM" }

        fun unique(name: String, taken: List<String>): String {
            if (name !in taken) return name
            return generateSequence(2) { it + 1 }.map { " $it" }.map { name.take(NAME_MAX - it.length) + it }.first { it !in taken }
        }

        private const val NAME_MAX = 14
    }
}

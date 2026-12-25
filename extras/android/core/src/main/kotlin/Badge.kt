package photobadge

import java.io.ByteArrayOutputStream
import java.io.IOException
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

class NoReply(command: Int) : IOException("The badge did not answer (command %02x).".format(command))
class Busy : IOException("A program is running on the badge. Stop it first.")
class Closed : IOException("The badge is no longer connected.")

/** The message format in docs/protocol.md. One thread sends commands. Any thread may deliver received bytes. */
class Badge(private val send: (ByteArray) -> Unit) {
    private class Reply(val command: Int, val payload: ByteArray)

    private val replies = LinkedBlockingQueue<Reply>()
    private var input = ByteArray(0)

    @Volatile private var closed = false

    /** Gets what the running program writes to Serial. Runs on the thread that delivers received bytes. */
    @Volatile var onText: (ByteArray) -> Unit = {}

    /** Gets each press of a button (0x80) and each touch (0x81). Runs on the same thread as onText. */
    @Volatile var onInput: (Int, ByteArray) -> Unit = { _, _ -> }

    fun close() {
        closed = true
        replies.put(Reply(-1, ByteArray(0)))
    }

    @Synchronized
    fun receive(data: ByteArray) {
        input += data
        var at = 0
        while (at < input.size) {
            if (input[at] != 0xB5.toByte()) {
                at++
                continue
            }
            if (input.size - at < 4) break
            val n = u16(input, at + 2)
            if (input.size - at < 4 + n) break
            val command = input[at + 1].toInt() and 255
            val payload = input.copyOfRange(at + 4, at + 4 + n)
            when (command) {
                0x91 -> onText(payload)
                0x80, 0x81 -> onInput(command, payload)
                in 0x82..0x90 -> Unit
                else -> replies.put(Reply(command, payload))
            }
            at += 4 + n
        }
        input = input.copyOfRange(at, input.size)
    }

    fun post(command: Int, payload: ByteArray = ByteArray(0)) {
        if (closed) throw Closed()
        send(byteArrayOf(0xB5.toByte(), command.toByte()) + le16(payload.size) + payload)
    }

    fun command(command: Int, payload: ByteArray = ByteArray(0), timeoutMs: Long = 5000): ByteArray {
        replies.clear()
        post(command, payload)
        return await(command, timeoutMs)
    }

    private fun await(command: Int, timeoutMs: Long): ByteArray {
        val end = System.nanoTime() + timeoutMs * 1_000_000
        while (true) {
            if (closed) throw Closed()
            val r = replies.poll(end - System.nanoTime(), TimeUnit.NANOSECONDS) ?: throw NoReply(command)
            if (r.command == command) return r.payload
        }
    }

    /** For commands that answer with one status byte. */
    fun run(command: Int, payload: ByteArray = ByteArray(0), timeoutMs: Long = 5000) {
        val r = command(command, payload, timeoutMs)
        if (r.size == 1 && r[0] == 0xFE.toByte()) throw Busy()
        if (r.size != 1 || r[0] != 0.toByte()) throw IOException("The badge refused command %02x.".format(command))
    }

    /** After a lost packet the badge waits for the rest of a message. Filler ends it. */
    fun resync() {
        send(ByteArray(8400) { 0xFF.toByte() })
        Thread.sleep(500)
        synchronized(this) { input = ByteArray(0) }
        replies.clear()
    }

    fun status() = Status(command(0x02))

    /** Draws on the screen without saving anything. */
    fun draw(rects: List<ByteArray>) {
        if (rects.isEmpty()) return
        val out = ByteArrayOutputStream()
        rects.forEachIndexed { i, r ->
            out.write(byteArrayOf(0xB5.toByte(), 0x16) + le16(r.size + 1) + byteArrayOf(if (i == rects.lastIndex) 1 else 0))
            out.write(r)
        }
        if (closed) throw Closed()
        replies.clear()
        send(out.toByteArray())
        val r = await(0x16, 5000)
        if (r.firstOrNull() == 0xFE.toByte()) throw Busy()
    }

    fun stopProgram() {
        if (status().mode != Mode.PROGRAM) return
        command(0x46)
        repeat(20) {
            Thread.sleep(200)
            if (status().mode != Mode.PROGRAM) return
        }
        throw IOException("The program did not stop. Press both bottom buttons on the badge.")
    }
}

enum class Mode { QR, LIBRARY, ITEM, PROGRAM, DRAWING }

class Status(p: ByteArray) {
    init {
        if (p.size < 37) throw IOException("This badge runs different software.")
    }

    val mode = Mode.entries.getOrElse(p[26].toInt()) { Mode.QR }
    val sleeps = p[27].toInt() == 1
    val items = p[25].toInt() and 255
    val programArea = u32(p, 6)
    val functions = u32(p, 28)

    /** How strongly the badge hears this phone, in dBm. 0 means that it does not know. */
    val signal = if (p.size < 42) 0 else p[41].toInt()
    val hasUsbPower = p[36].toInt() and 3 != 0

    /** Tells a restarted badge from a weak signal in the log. */
    val health = if (p.size < 42) "" else "up ${u16(p, 37) + (u16(p, 39) shl 16)} s, signal $signal dBm, battery ${u16(p, 34)}, usb $hasUsbPower"
}

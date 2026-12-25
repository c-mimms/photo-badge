package photobadge

import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import kotlin.concurrent.thread

/**
 * pack,FRAMES.rgb,TOLERANCE,OUT   packs raw 360 by 360 frames, to compare with tools/rwvideo.py
 * reference   prints a sketch with every example of the help, to prove that they compile
 * colours,SKETCH.ino   lists what the editor colours
 * badge,/dev/cu.usbmodemNNN,FRAMES.rgb   stores, reads back and deletes a test photo on a real badge
 */
fun main(args: Array<String>) {
    val size = SIDE * SIDE * 3
    fun frames(path: String) = File(path).readBytes().let { all -> List(all.size / size) { all.copyOfRange(it * size, (it + 1) * size) } }
    when (args[0]) {
        "pack" -> {
            val packer = Packer(args[2].toInt())
            val all = frames(args[1])
            val start = System.nanoTime()
            File(args[3]).outputStream().use { out -> all.forEach { out.write(Packer.stored(packer.add(it))) } }
            println("${all.size} frames, ${(System.nanoTime() - start) / 1_000_000 / all.size} ms each")
        }
        "sketch" -> print(Sketch.toCpp(File(args[1]).name, File(args[1]).readText()))
        "reference" -> Reference.topics.flatMap { it.entries }.mapNotNull { it.example }.forEachIndexed { i, example ->
            println(if (example.startsWith("void setup")) example else "void example$i() {\n${example.removeSuffix(";")};\n}")
        }
        "colours" -> File(args[1]).readText().let { text -> Colouring.pieces(text).forEach { println("${it.part} ${text.substring(it.start, it.end)}") } }
        "problems" -> Sketch.problems(args[1], File(args[2]).readText()).forEach(::println)
        "badge" -> {
            val input = FileInputStream(args[1])
            val output = FileOutputStream(args[1])
            ProcessBuilder("stty", "-f", args[1], "raw", "-echo").inheritIO().start().waitFor()
            val badge = Badge { output.write(it) }
            thread(isDaemon = true) {
                val b = ByteArray(4096)
                while (true) { val n = input.read(b); if (n > 0) badge.receive(b.copyOf(n)) }
            }
            badge.command(0x45, byteArrayOf(10))
            badge.stopProgram()
            println("status ${badge.status().mode}, ${badge.status().items} items")
            val library = Library(badge)
            val before = library.items()
            before.forEach { println("${it.name.padEnd(16)} ${it.kind} ${it.size} bytes, ${it.frames} frames") }
            println("largest gap ${Library.largestGap(before) / 1024} KB")
            val frame = Packer().add(frames(args[2]).first())
            badge.draw(frame)
            println("drew it live")
            val data = Packer.stored(frame)
            val start = System.nanoTime()
            val item = library.add(Kind.PACKED, "check photo", data, 1, 1)
            println("stored ${item.name}: ${data.size} bytes in ${(System.nanoTime() - start) / 1_000_000} ms")
            val second = library.add(Kind.PACKED, "check photo", data, 1, 1)
            check(second.name == "CHECK PHOTO 2")
            library.remove(second)
            check(library.firstFrame(item).contentEquals(data.copyOfRange(4, data.size)))
            library.open(item)
            Thread.sleep(1000)
            println("open: ${badge.status().mode}")
            library.items().find { it.kind == Kind.PROGRAM }?.let {
                library.open(it)
                Thread.sleep(1500)
                println("${it.name}: ${badge.status().mode}")
                val refused = runCatching { library.items() }.exceptionOrNull()
                check(refused is Busy) { "expected busy, got $refused" }
                badge.stopProgram()
                println("stopped: ${badge.status().mode}")
            }
            library.remove(item)
            check(library.items() == before) { "the library changed" }
            badge.command(0x44, byteArrayOf(0))
            println("ALL PASSED, library as before")
        }
    }
    System.exit(0)
}

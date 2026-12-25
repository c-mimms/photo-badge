package photobadge.app

import android.content.Context
import photobadge.Library
import photobadge.Problem
import photobadge.Sketch
import java.io.File
import java.io.IOException
import java.util.concurrent.CancellationException
import java.util.concurrent.TimeUnit
import java.util.zip.ZipInputStream

/** Builds Arduino sketches on the phone, with the same settings as extras/arduino/hardware/photobadge/br28/platform.txt. */
class Compiler(private val context: Context) {
    class Result(val program: ByteArray?, val problems: List<Problem>)

    private val programs = File(context.applicationInfo.nativeLibraryDir)
    private val home = File(context.noBackupFilesDir, "arduino")
    private val core = File(home, "cores/badge")
    private val objects = File(home, "objects")
    private val clang = listOf(
        "$programs/libclang.so", "--target=pi32v2", "-mcpu=r3", "-resource-dir", "$home/lib/clang/23", "-c",
        "-fno-caret-diagnostics", "-ferror-limit=10",
    )
    private val flags = listOf(
        "-Os", "-g", "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing", "-nostdlibinc", "-isystem$home/libc/include", "-w",
        "-DF_CPU=240000000L", "-DARDUINO=10607", "-DARDUINO_PHOTO_BADGE", "-DARDUINO_ARCH_BR28",
        "-I$core", "-I$home/variants/badge", "-I$home/libraries/PhotoBadge/src",
    )
    private val cpp = listOf("-x", "c++", "-std=gnu++17", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics", "-fno-use-cxa-atexit")

    /** Runs on a thread of its own. report returns false to cancel. */
    @Synchronized
    fun build(name: String, text: String, report: (String, Float) -> Boolean): Result {
        prepare(report)
        val file = "$name.ino"
        val source = File(home, "sketch.cpp").apply { writeText(Sketch.toCpp(file, text)) }
        val compiled = File(home, "sketch.o")
        val going = { report("Compiling $name", 0.5f) }
        val said = run(clang + flags + cpp + listOf("$source", "-o", "$compiled"), going)
        if (said != null) return failed(file, said)

        val program = File(home, "sketch.bin")
        val linked = run(
            listOf("$programs/liblld.so", "-flavor", "gnu", "-T", "$home/variants/badge/sketch.ld", "-e", "badge_entry", "-u", "badge_entry") +
                listOf("--gc-sections", "--oformat=binary", "--threads=1", "$compiled", "--start-lib") + objects.listFiles()!!.map { it.path } +
                listOf("--end-lib", "--start-group", "$home/libc/lib/libc.a", "$home/lib/clang/23/lib/pi32v2/libclang_rt.builtins.a") +
                listOf("--end-group", "-o", "$program"),
            going,
        )
        if (linked != null) return failed(file, linked)
        if (program.length() > Library.MAX_PROGRAM) {
            return Result(null, listOf(Problem(0, "The sketch needs ${megabytes(program.length().toInt())}, with its variables. A badge program holds at most 48 KB.")))
        }
        return Result(program.readBytes(), emptyList())
    }

    private fun failed(file: String, output: String): Result {
        val problems = Sketch.problems(file, output)
        return Result(null, problems.ifEmpty { listOf(Problem(0, output.trim().take(300).ifEmpty { "The compiler stopped without a message." })) })
    }

    /** Unpacks the Arduino files and compiles the core, once after each install or update of the app. */
    private fun prepare(report: (String, Float) -> Boolean) {
        val version = context.packageManager.getPackageInfo(context.packageName, 0).lastUpdateTime.toString()
        val ready = File(home, "ready")
        if (ready.exists() && ready.readText() == version) return
        home.deleteRecursively()
        ZipInputStream(context.assets.open("arduino.zip").buffered()).use { zip ->
            generateSequence { zip.nextEntry }.filter { !it.isDirectory }.forEach { entry ->
                val file = File(home, entry.name)
                file.parentFile!!.mkdirs()
                file.outputStream().use { zip.copyTo(it) }
            }
        }
        objects.mkdirs()
        val sources = core.listFiles { f -> f.extension in listOf("c", "cpp", "S") }!!.sorted()
        sources.forEachIndexed { i, source ->
            val language = when (source.extension) {
                "S" -> emptyList()
                "c" -> flags + "-std=gnu11"
                else -> flags + cpp
            }
            run(clang + language + listOf("$source", "-o", "$objects/${source.name}.o")) {
                report("Preparing Arduino, first time only", i.toFloat() / sources.size)
            }?.let { throw IOException("The Arduino files did not compile: ${it.take(300)}") }
        }
        ready.writeText(version)
    }

    /** Returns what the program printed if it failed, or null if it succeeded. */
    private fun run(command: List<String>, going: () -> Boolean): String? {
        val output = File(home, "output.txt")
        val process = ProcessBuilder(command).directory(home).redirectErrorStream(true).redirectOutput(output)
            .apply { environment()["TMPDIR"] = context.cacheDir.path }.start()
        val end = System.nanoTime() + TimeUnit.SECONDS.toNanos(60)
        while (!process.waitFor(50, TimeUnit.MILLISECONDS)) {
            val late = System.nanoTime() > end
            if (going() && !late) continue
            process.destroyForcibly().waitFor()
            throw if (late) IOException("The compiler took more than a minute, so the app stopped it.") else CancellationException()
        }
        return if (process.exitValue() == 0) null else output.readText().ifEmpty { "The compiler stopped with code ${process.exitValue()}." }
    }
}

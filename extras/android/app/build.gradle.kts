import java.nio.ByteBuffer
import java.nio.ByteOrder

plugins {
    id("com.android.application")
}

android {
    namespace = "photobadge.app"
    compileSdk = 35

    defaultConfig {
        applicationId = "io.github.cmimms.photobadge"
        minSdk = 33
        targetSdk = 35
        versionCode = 1
        versionName = "1.0"
    }

    packaging {
        // The compiler is a program of its own, so Android must unpack it.
        jniLibs {
            useLegacyPackaging = true
            keepDebugSymbols += "**/*.so"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation(project(":core"))
}

val samples = tasks.register<Sync>("samplePrograms") {
    from(rootDir.resolve("../../programs")) { include("*.bin") }
    from(rootDir.resolve("../../programs/xmas")) { include("*.bin") }
    into(layout.buildDirectory.dir("samples/programs"))
}
android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("samples").get().asFile)

val compiler = rootDir.resolve("compiler")
val arduino = rootDir.resolve("../arduino/hardware/photobadge/br28")

/**
 * Android stops an app that makes a Linux system call outside its list. The C library inside the compiler makes some
 * of those, and has another way when the system lacks them. So each one becomes the answer "not supported" (-ENOSYS).
 */
fun avoidForbiddenCalls(program: File) {
    val setRobustList = 99
    val rseq = 293
    val clone3 = 435
    val closeRange = 436
    val faccessat2 = 439
    val forbidden = listOf(setRobustList, rseq, clone3, closeRange, faccessat2)
    val supervisorCall = 0xD4000001.toInt()
    val answerNotSupported = 0x928004A0.toInt()
    val code = ByteBuffer.wrap(program.readBytes()).order(ByteOrder.LITTLE_ENDIAN)
    var changed = 0
    for (at in 32..code.capacity() - 4 step 4) {
        if (code.getInt(at) != supervisorCall) continue
        val setsNumber = (1..8).map { code.getInt(at - 4 * it) }.firstOrNull { it and 0xFFE0001F.toInt() == 0xD2800008.toInt() } ?: continue
        if ((setsNumber shr 5 and 0xFFFF) !in forbidden) continue
        code.putInt(at, answerNotSupported)
        changed++
    }
    if (changed != 8) throw GradleException("${program.name} has $changed forbidden system calls, not the 8 of the known release.")
    program.writeBytes(code.array())
}

val checkCompiler = tasks.register("checkCompiler") {
    doLast { if (!compiler.resolve("bin/clang-23").exists()) throw GradleException("First run: sh extras/android/get-compiler.sh") }
}
val compilerPrograms = tasks.register<Sync>("compilerPrograms") {
    dependsOn(checkCompiler)
    from(compiler.resolve("bin")) {
        include("clang-23", "lld")
        rename("clang-23", "libclang.so")
        rename("lld", "liblld.so")
    }
    into(layout.buildDirectory.dir("compiler/arm64-v8a"))
    doLast { destinationDir.listFiles()!!.forEach(::avoidForbiddenCalls) }
}
val arduinoFiles = tasks.register<Zip>("arduinoFiles") {
    dependsOn(checkCompiler)
    from(arduino) { include("cores/**", "variants/**", "libc/**", "libraries/PhotoBadge/src/**") }
    from(compiler) {
        include("lib/clang/23/lib/pi32v2/**", "LICENSE.TXT")
        val headers = listOf("std*.h", "__std*.h", "float.h", "inttypes.h", "iso646.h", "limits.h", "tgmath.h", "varargs.h")
        include(headers.map { "lib/clang/23/include/$it" })
    }
    archiveFileName = "arduino.zip"
    destinationDirectory = layout.buildDirectory.dir("arduino")
}
val examples = tasks.register<Sync>("arduinoExamples") {
    from(fileTree(arduino.resolve("libraries/PhotoBadge/examples")).files)
    into(layout.buildDirectory.dir("arduino/examples"))
}
android.sourceSets["main"].jniLibs.srcDir(layout.buildDirectory.dir("compiler").get().asFile)
android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("arduino").get().asFile)
tasks.named("preBuild") { dependsOn(samples, compilerPrograms, arduinoFiles, examples) }

plugins {
    id("org.jetbrains.kotlin.jvm")
}

kotlin { compilerOptions { jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17) } }
java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

val check: SourceSet = sourceSets.create("check") {
    compileClasspath += sourceSets["main"].output + configurations["runtimeClasspath"]
    runtimeClasspath += sourceSets["main"].output + configurations["runtimeClasspath"]
}
configurations["checkImplementation"].extendsFrom(configurations["implementation"])

/// Compares the encoder with tools/rwenc.c, or drives a real badge: see core/src/check.
tasks.register<JavaExec>("compare") {
    classpath = check.runtimeClasspath
    mainClass = "photobadge.CheckKt"
    args = (findProperty("with") as String? ?: "").split(",")
}

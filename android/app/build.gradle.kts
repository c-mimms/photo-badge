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

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation(project(":core"))
}

val samples = tasks.register<Sync>("samplePrograms") {
    from(rootDir.resolve("../programs")) { include("*.bin") }
    from(rootDir.resolve("../programs/xmas")) { include("*.bin") }
    into(layout.buildDirectory.dir("samples/programs"))
}
android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("samples").get().asFile)
tasks.named("preBuild") { dependsOn(samples) }

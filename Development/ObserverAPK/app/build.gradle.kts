import java.nio.file.Files

plugins {
    alias(libs.plugins.android.application)
}

val nativeWork = file(providers.environmentVariable("MOWSIE_ANDROID_BUILD")
    .orElse(System.getProperty("user.home") + "/.cache/mowsie-android").get())
layout.buildDirectory.set(nativeWork.resolve("app"))

// Stage only the public template and license notices. Never expose the repository
// or a user profile as an Android asset directory.
abstract class StagePublicInvoke : DefaultTask() {
    @get:InputFile @get:PathSensitive(PathSensitivity.NONE)
    abstract val template: RegularFileProperty
    @get:InputFiles @get:PathSensitive(PathSensitivity.NAME_ONLY)
    abstract val notices: ConfigurableFileCollection
    @get:OutputDirectory abstract val output: DirectoryProperty
    @TaskAction fun stage() {
        val file = template.get().asFile
        require(file.isFile && !Files.isSymbolicLink(file.toPath()))
        val rows = file.readLines()
        require(rows.all { line -> line.all { it == '\t' || it >= ' ' } && '\uFFFD' !in line })
        require(rows.filter { it.startsWith("[") }.all { it in setOf("[Photons]", "[Glass]", "[Scribes]") })
        val target = output.file("Invoke").get().asFile
        target.parentFile.mkdirs()
        file.copyTo(target, overwrite = true)
        notices.files.forEach { notice ->
            require(notice.isFile && !Files.isSymbolicLink(notice.toPath()))
            notice.copyTo(target.resolveSibling(notice.name), overwrite = true)
        }
    }
}
val stagePublicInvoke = tasks.register<StagePublicInvoke>("stagePublicInvoke") {
    template.set(rootProject.layout.projectDirectory.file("../Relic/Invoke"))
    notices.from(rootProject.file("../../LICENSE"), rootProject.file("../../NOTICE.md"))
    output.set(layout.buildDirectory.dir("generated/publicInvoke"))
}
androidComponents.onVariants { variant ->
    variant.sources.assets?.addGeneratedSourceDirectory(stagePublicInvoke, StagePublicInvoke::output)
}

android {
    ndkVersion = "29.0.14206865"
    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.31.6"
            buildStagingDirectory = nativeWork.resolve("cxx")
        }
    }
    namespace = "com.mowsie.app"
    compileSdk {
        version = release(37)
    }

    defaultConfig {
        // Separate sandbox: never update or migrate the installed V88 demo.
        applicationId = "com.mowsie.app.relic"
        ndk { abiFilters += "arm64-v8a" }
        externalNativeBuild {
            cmake {
                arguments += "-DRELIC_DEPS=" + nativeWork.resolve("deps").absolutePath
            }
        }
        minSdk = 24
        targetSdk = 37
        versionCode = 13
        versionName = "0.0.4"

    }

    // Direct APK downloads: compress the native library and let Android extract it at install.
    packaging.jniLibs.useLegacyPackaging = true

    buildTypes {
        release {
            // Shrink all code and resources. Relic is @Keep for the JNI bridge.
            optimization.enable = true
        }
        // Local size/upgrade tests only. The release variant remains unsigned.
        create("preview") {
            initWith(getByName("release"))
            matchingFallbacks += "release"
            signingConfig = signingConfigs.getByName("debug")
            isDebuggable = false
            optimization.enable = true
        }
        // Disposable LAN profile alongside, never over, the regular app.
        create("lan") {
            initWith(getByName("preview"))
            applicationIdSuffix = ".lan"
            matchingFallbacks += listOf("preview", "release")
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
}

dependencies {
    implementation(libs.androidx.activity.ktx)
    implementation(libs.androidx.appcompat)
    implementation(libs.androidx.core.ktx)
    implementation(libs.material)
    // Material declares an older ConstraintLayout; keep the known compatible resolution.
    constraints { implementation(libs.androidx.constraintlayout) }
    implementation("com.google.zxing:core:3.5.4")
}

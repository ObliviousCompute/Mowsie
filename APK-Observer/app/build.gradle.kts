import java.nio.file.Files

plugins {
    alias(libs.plugins.android.application)
}

val nativeWork = file(providers.environmentVariable("MOWSIE_ANDROID_BUILD")
    .orElse(System.getProperty("user.home") + "/.cache/mowsie-android").get())
layout.buildDirectory.set(nativeWork.resolve("app"))

// Copy only the public extensionless template. Never expose the repository
// or a user profile as an Android asset directory.
abstract class StagePublicInvoke : DefaultTask() {
    @get:InputFile @get:PathSensitive(PathSensitivity.NONE)
    abstract val template: RegularFileProperty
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
    }
}
val stagePublicInvoke = tasks.register<StagePublicInvoke>("stagePublicInvoke") {
    template.set(rootProject.layout.projectDirectory.file("../Invoke"))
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
        versionCode = 3
        versionName = "1.0"

        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }

    // Direct APK downloads: compress the native library and let Android extract it at install.
    packaging.jniLibs.useLegacyPackaging = true

    buildTypes {
        release {
            optimization {
                enable = true
                packageScope = setOf("androidx.**", "kotlin.**", "kotlinx.**")
            }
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
    implementation(libs.androidx.constraintlayout)
    implementation(libs.androidx.core.ktx)
    implementation(libs.material)
    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.espresso.core)
    androidTestImplementation(libs.androidx.junit)
    implementation("com.google.zxing:core:3.5.4")
    implementation("cash.z.ecc.android:kotlin-bip39:1.0.9")
    implementation("org.bouncycastle:bcprov-jdk15to18:1.86")
}

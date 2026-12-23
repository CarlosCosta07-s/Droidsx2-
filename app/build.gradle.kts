import org.gradle.api.GradleException
import org.gradle.api.tasks.Exec
plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}


val armsx2ShadercDirectory = rootProject.layout.projectDirectory.dir(
    "external/ARMSX2/platforms/android/app/src/main/cpp/3rdparty/shaderc"
)
val armsx2ShadercDependencyDirectories = listOf(
    armsx2ShadercDirectory.dir("third_party/abseil_cpp"),
    armsx2ShadercDirectory.dir("third_party/effcee"),
    armsx2ShadercDirectory.dir("third_party/glslang"),
    armsx2ShadercDirectory.dir("third_party/googletest"),
    armsx2ShadercDirectory.dir("third_party/re2"),
    armsx2ShadercDirectory.dir("third_party/spirv-headers"),
    armsx2ShadercDirectory.dir("third_party/spirv-tools")
)
val armsx2ShadercDependencyFiles = armsx2ShadercDependencyDirectories.map {
    it.file("CMakeLists.txt")
}
val armsx2ShadercSyncMarker = layout.buildDirectory.file("shaderc-dependencies/synced.marker")

val syncArmsx2ShadercDependencies by tasks.registering(Exec::class) {
    group = "build setup"
    description = "Fetches the exact shaderc dependencies pinned by the ARMSX2 DEPS file."

    workingDir(armsx2ShadercDirectory.asFile)
    val python = if (System.getProperty("os.name").startsWith("Windows", ignoreCase = true)) {
        "python"
    } else {
        "python3"
    }
    commandLine(python, "utils/git-sync-deps")

    inputs.file(armsx2ShadercDirectory.file("DEPS"))
    inputs.file(armsx2ShadercDirectory.file("utils/git-sync-deps"))
    outputs.file(armsx2ShadercSyncMarker)
    outputs.upToDateWhen {
        armsx2ShadercSyncMarker.get().asFile.isFile &&
            armsx2ShadercDependencyFiles.all { it.asFile.isFile }
    }

    // Remove only stale directories that are not Git checkouts. Keep valid clones
    // so the official script can fetch/checkout the exact DEPS revisions incrementally.
    doFirst {
        val incomplete = armsx2ShadercDependencyDirectories
            .filter { it.asFile.exists() && !it.file(".git").asFile.exists() }
            .map { it.asFile }
        project.delete(incomplete)
    }

    doLast {
        val missing = armsx2ShadercDependencyFiles.filterNot { it.asFile.isFile }
        if (missing.isNotEmpty()) {
            throw GradleException(
                "Shaderc dependency sync did not produce required CMake files: " +
                    missing.joinToString { it.asFile.path }
            )
        }
        val marker = armsx2ShadercSyncMarker.get().asFile
        marker.parentFile.mkdirs()
        marker.writeText("Synced from ARMSX2 shaderc DEPS.\n")
    }
}

// The Android native build also compiles the shader runtime through Cargo.
// Install the Android target into the active Rust toolchain before CMake/Ninja
// reaches that dependency. The command is idempotent when the target is present.
val ensureAndroidRustTarget by tasks.registering(Exec::class) {
    group = "build setup"
    description = "Ensures Rust can compile native Android dependencies for arm64-v8a."
    workingDir(rootProject.projectDir)
    commandLine("rustup", "target", "add", "aarch64-linux-android")
}

// Native unit tests do not need shaderc. Prepare its pinned dependencies only
// immediately before AGP configures the Android CMake project.
tasks.configureEach {
    if (name.startsWith("configureCMake")) {
        dependsOn(syncArmsx2ShadercDependencies, ensureAndroidRustTarget)
    }
}


val armsx2Root = rootProject.layout.projectDirectory.dir("external/ARMSX2")

// SDL3 is part of the integrated ARMSX2 native runtime. Its JNI layer also
// requires the matching Android Java host. Copy only the SDL package into a
// generated source root: adding the complete upstream Java tree would collide
// with Droidsx2's NativeApp compatibility class in the same application.
val generateArmsx2SdlJava by tasks.registering(Sync::class) {
    from(armsx2Root.dir("platforms/android/app/src/main/java/org/libsdl/app")) {
        include("*.java")
        into("org/libsdl/app")
    }
    into(layout.buildDirectory.dir("generated/armsx2SdlJava"))

    doLast {
        val controllerManager = layout.buildDirectory
            .file("generated/armsx2SdlJava/org/libsdl/app/SDLControllerManager.java")
            .get().asFile
        if (!controllerManager.isFile) {
            throw GradleException(
                "ARMSX2 SDL3 Android sources are missing SDLControllerManager.java."
            )
        }
    }
}

// The Android patch catalog is stored beside the upstream Android assets, not in bin/resources.
val armsx2AndroidPatchArchive = armsx2Root.file(
    "platforms/android/app/src/main/assets/resources/patches.zip"
).get().asFile
val packagedArmsx2PatchArchive = layout.buildDirectory.file(
    "generated/armsx2SharedResources/resources/patches.zip"
).get().asFile

val generateArmsx2SharedResources by tasks.registering(Sync::class) {
    from(armsx2Root.dir("bin/resources")) {
        exclude("shaders/**")
        exclude("GameIndex.yaml")
        exclude("fonts/Twemoji*")
        into("resources")
    }
    from(armsx2Root.file("bin/resources/GameIndex.yaml"))
    from(armsx2AndroidPatchArchive) {
        into("resources")
    }
    into(layout.buildDirectory.dir("generated/armsx2SharedResources"))

    doLast {
        if (!armsx2AndroidPatchArchive.isFile || armsx2AndroidPatchArchive.length() == 0L) {
            throw GradleException(
                "The pinned ARMSX2 Android assets are missing resources/patches.zip."
            )
        }
        if (!packagedArmsx2PatchArchive.isFile ||
            packagedArmsx2PatchArchive.length() != armsx2AndroidPatchArchive.length()
        ) {
            throw GradleException(
                "ARMSX2 resources/patches.zip was not copied into the Droidsx2 Android assets."
            )
        }
    }
}
val generateArmsx2LicenseDocs by tasks.registering(Sync::class) {
    from(armsx2Root.dir("bin/docs")) {
        include("GPL.html", "ThirdPartyLicenses.html")
    }
    into(layout.buildDirectory.dir("generated/armsx2LicenseDocs/licenses"))
}

tasks.matching { task ->
    task.name == "preBuild" || task.name.endsWith("Assets") || task.name.contains("Lint")
}.configureEach {
    dependsOn(
        generateArmsx2SharedResources,
        generateArmsx2LicenseDocs,
        generateArmsx2SdlJava
    )
}


android {
    namespace = "org.droidsx2"
    compileSdk {
        version = release(37) {
            minorApiLevel = 0
        }
    }
    ndkVersion = "29.0.14206865"

    defaultConfig {
        applicationId = "org.droidsx2"
        minSdk = 29
        targetSdk = 37
        versionCode = 1
        versionName = "0.1.0"

        ndk {
            abiFilters += "arm64-v8a"
        }

        externalNativeBuild {
            cmake {
                arguments += listOf(
                    "-DANDROID=true",
                    "-DANDROID_STL=c++_static",
                    "-DCMAKE_PROJECT_INCLUDE=${rootProject.projectDir}/app/src/main/cpp/droids2_upstream_attach.cmake"
                )
                targets += "droids2-core"
            }
        }
    }

    buildFeatures {
        compose = true
    }

    externalNativeBuild {
        cmake {
            path = file("../external/ARMSX2/platforms/android/app/src/main/cpp/CMakeLists.txt")
            version = "3.31.6"
        }
    }

    sourceSets {
        named("main") {
            java.directories.add(
                layout.buildDirectory.dir("generated/armsx2SdlJava").get().asFile.absolutePath
            )
            assets.directories.add(
                layout.buildDirectory.dir("generated/armsx2SharedResources").get().asFile.absolutePath
            )
            assets.directories.add(
                layout.buildDirectory.dir("generated/armsx2LicenseDocs").get().asFile.absolutePath
            )
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation(libs.androidx.activity.compose)
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.ui.tooling.preview)
    implementation(libs.androidx.compose.material3)
    debugImplementation(libs.androidx.compose.ui.tooling)
    testImplementation(libs.junit)
}

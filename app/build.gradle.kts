import org.gradle.api.GradleException
import org.gradle.api.tasks.Exec
plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}


val armsx2ShadercDirectory = rootProject.layout.projectDirectory.dir(
    "external/ARMSX2/platforms/android/app/src/main/cpp/3rdparty/shaderc"
)
val armsx2ShadercDependencyFiles = listOf(
    armsx2ShadercDirectory.file("third_party/abseil_cpp/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/effcee/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/glslang/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/googletest/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/re2/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/spirv-headers/CMakeLists.txt"),
    armsx2ShadercDirectory.file("third_party/spirv-tools/CMakeLists.txt")
)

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
    // Declare files rather than output directories: Gradle must not create empty
    // dependency folders before git-sync-deps checks whether it needs to clone them.
    outputs.files(armsx2ShadercDependencyFiles)

    doLast {
        val missing = armsx2ShadercDependencyFiles.filterNot { it.asFile.isFile }
        if (missing.isNotEmpty()) {
            throw GradleException(
                "Shaderc dependency sync did not produce required CMake files: " +
                    missing.joinToString { it.asFile.path }
            )
        }
    }
}

tasks.named("preBuild").configure {
    dependsOn(syncArmsx2ShadercDependencies)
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

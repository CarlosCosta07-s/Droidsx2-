import org.gradle.api.GradleException

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

// Diagnostic shell is the default. Enable the real ARMSX2 native CMake project
// only after running tools/prepare_armsx2.py to fetch Shaderc's pinned sources.
val useArmsx2Core = providers.gradleProperty("droidsx2.useArmsx2Core")
    .orNull
    ?.toBoolean() ?: false

val armsx2CppDir = file("../external/ARMSX2/platforms/android/app/src/main/cpp")
val nativeCmakeFile = if (useArmsx2Core) {
    armsx2CppDir.resolve("CMakeLists.txt")
} else {
    file("src/main/cpp/CMakeLists.txt")
}

if (useArmsx2Core) {
    if (!nativeCmakeFile.isFile) {
        throw GradleException(
            "ARMSX2 submodule is missing. Run: git submodule update --init --recursive"
        )
    }

    val shadercThirdParty = armsx2CppDir.resolve("3rdparty/shaderc/third_party")
    val requiredShadercSources = listOf(
        shadercThirdParty.resolve("glslang/CMakeLists.txt"),
        shadercThirdParty.resolve("spirv-tools/CMakeLists.txt"),
        shadercThirdParty.resolve("spirv-headers/CMakeLists.txt")
    )
    val missingShadercSources = requiredShadercSources.filterNot { it.isFile }
    if (missingShadercSources.isNotEmpty()) {
        throw GradleException(
            "Dependências do shaderc ausentes. Execute primeiro: " +
                "python tools/prepare_armsx2.py"
        )
    }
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

        buildConfigField("boolean", "ARMSX2_CORE_ENABLED", useArmsx2Core.toString())

        ndk {
            abiFilters += "arm64-v8a"
        }

        // Per-variant CMake flags and target selection belong to defaultConfig.
        externalNativeBuild {
            cmake {
                arguments += listOf(
                    "-DANDROID=true",
                    "-DANDROID_STL=c++_static"
                )
                targets += if (useArmsx2Core) {
                    listOf("emucore")
                } else {
                    listOf("droidsx2_android")
                }
            }
        }
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    // Link the module to the selected CMake project. Arguments and target
    // selection are configured per variant in defaultConfig above.
    externalNativeBuild {
        cmake {
            path = nativeCmakeFile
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
}


// In ARMSX2 mode, ship the same runtime resources the native core expects under
// assets/resources. They are copied into DataRoot/resources before initialize().
if (useArmsx2Core) {
    val armsx2RuntimeResources = rootProject.file("external/ARMSX2/bin/resources")
    val generatedArmsx2Assets = layout.buildDirectory.dir("generated/armsx2SharedAssets")

    if (!armsx2RuntimeResources.isDirectory) {
        throw GradleException(
            "Recursos de runtime do ARMSX2 ausentes em ${armsx2RuntimeResources.path}."
        )
    }

    val generateArmsx2ResourceTree = tasks.register<org.gradle.api.tasks.Sync>(
        "generateArmsx2ResourceTree"
    ) {
        from(armsx2RuntimeResources) {
            exclude("shaders/**")
            exclude("GameIndex.yaml")
            exclude("fonts/Twemoji*")
            into("resources")
        }
        into(generatedArmsx2Assets)
    }

    android.sourceSets.getByName("main").assets.srcDir(generatedArmsx2Assets.get().asFile)

    // This task name intentionally does not end in "Assets": the dependency
    // matcher must attach it to merge tasks, not to itself.
    tasks.matching { task ->
        task.name == "preBuild" || task.name.endsWith("Assets") || task.name.contains("Lint")
    }.configureEach {
        dependsOn(generateArmsx2ResourceTree)
    }
}

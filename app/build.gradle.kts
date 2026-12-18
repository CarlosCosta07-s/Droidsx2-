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
    compileSdk = 37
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
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    externalNativeBuild {
        cmake {
            path = nativeCmakeFile
            version = "3.31.6"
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

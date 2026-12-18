import org.gradle.api.GradleException

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

// The default build remains the small JNI diagnostic shell. Enable the real ARMSX2
// native build explicitly after initializing the external/ARMSX2 submodule:
//   ./gradlew -Pdroidsx2.useArmsx2Core=true :app:assembleDebug
val useArmsx2Core = providers.gradleProperty("droidsx2.useArmsx2Core")
    .orNull
    ?.toBoolean() ?: false

val nativeCmakeFile = if (useArmsx2Core) {
    file("../external/ARMSX2/platforms/android/app/src/main/cpp/CMakeLists.txt")
} else {
    file("src/main/cpp/CMakeLists.txt")
}

if (useArmsx2Core && !nativeCmakeFile.isFile) {
    throw GradleException(
        "ARMSX2 submodule is missing. Run: git submodule update --init --recursive"
    )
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
            version = "3.22.1"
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


import org.gradle.api.tasks.Exec
plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

tasks.named("preBuild").configure {\n    dependsOn(syncArmsx2ShadercDependencies)\n}\n\nandroid {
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

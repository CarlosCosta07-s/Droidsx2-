package org.droidsx2

import android.os.Build
import android.os.Bundle
import android.os.PowerManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.lifecycle.Lifecycle
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.droidsx2.engine.AndroidPerformancePolicy
import org.droidsx2.engine.NativeEmulator
import org.droidsx2.engine.NativeSession
import org.droidsx2.ui.Droidsx2App
import org.droidsx2.ui.theme.Ps2Theme
import java.io.File

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // Tela cheia imersiva: o menu e a abertura ocupam a tela inteira, como num console.
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }

        // Android can load uncompressed native libraries directly from the APK.
        // Check both extracted and APK/split locations without loading native code.
        val apkFiles = buildList {
            add(File(applicationInfo.sourceDir))
            applicationInfo.splitSourceDirs?.forEach { add(File(it)) }
        }
        val nativeStatus = NativeEmulator.inspect(
            nativeLibraryDirectory = File(applicationInfo.nativeLibraryDir),
            apkFiles = apkFiles,
            supportedAbis = Build.SUPPORTED_ABIS.toList()
        )

        setContent {
            Ps2Theme {
                Droidsx2App(
                    engineStatus = nativeStatus.message,
                    nativeCoreAvailable = nativeStatus.available
                )
            }
        }
    }

    private fun updateSustainedPerformanceMode() {
        val userEnabled = getSharedPreferences("droidsx2", MODE_PRIVATE)
            .getBoolean("sustained_performance_enabled", false)
        val deviceSupported = runCatching {
            getSystemService(PowerManager::class.java)
                ?.isSustainedPerformanceModeSupported() == true
        }.getOrDefault(false)
        val thermalStatus = runCatching {
            getSystemService(PowerManager::class.java)?.currentThermalStatus
        }.getOrNull()
        val shouldEnable = AndroidPerformancePolicy.shouldEnableSustainedMode(
            sessionRunning = NativeSession.isRunning.value,
            activityResumed = lifecycle.currentState.isAtLeast(Lifecycle.State.RESUMED),
            userEnabled = userEnabled,
            deviceSupported = deviceSupported,
            thermalStatus = thermalStatus,
            severeThermalStatus = PowerManager.THERMAL_STATUS_SEVERE
        )
        runCatching { window.setSustainedPerformanceMode(shouldEnable) }
    }

    override fun onStart() {
        super.onStart()
        NativeSession.onActivityBackgroundChanged(false)
    }

    override fun onResume() {
        super.onResume()
        NativeSession.resume()
        updateSustainedPerformanceMode()
    }

    override fun onPause() {
        runCatching { window.setSustainedPerformanceMode(false) }
        NativeSession.pause()
        super.onPause()
    }

    override fun onStop() {
        runCatching { window.setSustainedPerformanceMode(false) }
        NativeSession.onActivityBackgroundChanged(true)
        super.onStop()
    }

    override fun onDestroy() {
        runCatching { window.setSustainedPerformanceMode(false) }
        if (isFinishing) NativeSession.stop()
        super.onDestroy()
    }
}

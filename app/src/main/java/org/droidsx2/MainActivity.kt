package org.droidsx2

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import kr.co.iefriends.pcsx2.NativeApp
import org.droidsx2.engine.NativeEmulator
import org.droidsx2.engine.NativeSession
import org.droidsx2.ui.Droidsx2App
import org.droidsx2.ui.theme.Ps2Theme

class MainActivity : ComponentActivity() {
    private var nativeCoreLoaded = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        NativeApp.attachContext(applicationContext)

        // Tela cheia imersiva: o menu e a abertura ocupam a tela inteira, como num console.
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }

        // Load the selected native library before onStart can send lifecycle callbacks.
        val engineStatus = runCatching { NativeEmulator.getStatus() }
        nativeCoreLoaded = BuildConfig.ARMSX2_CORE_ENABLED && engineStatus.isSuccess

        setContent {
            Ps2Theme {
                Droidsx2App(
                    engineStatus = engineStatus.getOrElse {
                        "Não foi possível carregar a biblioteca nativa: ${it.javaClass.simpleName}"
                    },
                    nativeCoreAvailable = nativeCoreLoaded
                )
            }
        }
    }

    override fun onStart() {
        super.onStart()
        if (nativeCoreLoaded) NativeSession.setBackgrounded(false)
    }

    override fun onStop() {
        if (nativeCoreLoaded) NativeSession.setBackgrounded(true)
        super.onStop()
    }

    override fun onDestroy() {
        if (isFinishing && nativeCoreLoaded) NativeSession.stop()
        super.onDestroy()
    }
}

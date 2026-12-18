package org.droidsx2

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.droidsx2.engine.NativeEmulator
import org.droidsx2.engine.NativeSession
import org.droidsx2.ui.Droidsx2App
import org.droidsx2.ui.theme.Ps2Theme

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // Tela cheia imersiva: o menu e a abertura ocupam a tela inteira, como num console.
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }

        val engineStatus = runCatching { NativeEmulator.getStatus() }
        setContent {
            Ps2Theme {
                Droidsx2App(
                    engineStatus = engineStatus.getOrElse {
                        "Não foi possível carregar o núcleo nativo: ${it.javaClass.simpleName}"
                    },
                    nativeCoreAvailable = engineStatus.isSuccess
                )
            }
        }
    }

    override fun onDestroy() {
        if (isFinishing) NativeSession.stop()
        super.onDestroy()
    }
}

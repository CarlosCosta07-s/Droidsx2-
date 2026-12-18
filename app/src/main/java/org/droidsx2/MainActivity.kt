package org.droidsx2

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kr.co.iefriends.pcsx2.NativeApp
import org.droidsx2.engine.NativeEmulator

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // URI-backed native file access needs an application Context before
        // the ARMSX2 bridge is loaded or initialize() is called.
        NativeApp.attachContext(applicationContext)

        setContent {
            val engineStatus = remember {
                runCatching { NativeEmulator.getStatus() }
                    .getOrElse {
                        "Não foi possível carregar a biblioteca nativa: ${it.javaClass.simpleName}"
                    }
            }

            MaterialTheme {
                Droidsx2Home(
                    engineStatus = engineStatus,
                    armsx2CoreSelected = BuildConfig.ARMSX2_CORE_ENABLED
                )
            }
        }
    }
}

@Composable
private fun Droidsx2Home(
    engineStatus: String,
    armsx2CoreSelected: Boolean
) {
    Surface(
        modifier = Modifier.fillMaxSize(),
        color = MaterialTheme.colorScheme.background
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(24.dp),
            verticalArrangement = Arrangement.Center
        ) {
            Text(
                text = "DROIDSX2",
                style = MaterialTheme.typography.headlineLarge
            )
            Spacer(modifier = Modifier.height(8.dp))
            Text(
                text = "Emulador de PlayStation 2 feito exclusivamente para Android.",
                style = MaterialTheme.typography.bodyLarge
            )
            Spacer(modifier = Modifier.height(28.dp))
            Card(
                modifier = Modifier.fillMaxWidth(),
                colors = CardDefaults.cardColors(
                    containerColor = MaterialTheme.colorScheme.surfaceVariant
                )
            ) {
                Column(modifier = Modifier.padding(20.dp)) {
                    Text(
                        text = "ESTADO DO MOTOR",
                        style = MaterialTheme.typography.labelLarge,
                        letterSpacing = 1.2.sp
                    )
                    Spacer(modifier = Modifier.height(10.dp))
                    Text(
                        text = engineStatus,
                        style = MaterialTheme.typography.bodyMedium
                    )
                }
            }
            Spacer(modifier = Modifier.height(20.dp))
            Text(
                text = if (armsx2CoreSelected) {
                    "O núcleo nativo foi selecionado para esta compilação. " +
                        "A inicialização da VM, o boot da BIOS e a apresentação do jogo ainda não foram ligados."
                } else {
                    "Esta compilação usa somente a biblioteca JNI de diagnóstico. " +
                        "Ative o modo ARMSX2 após preparar as dependências nativas para testar o núcleo real."
                },
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
        }
    }
}

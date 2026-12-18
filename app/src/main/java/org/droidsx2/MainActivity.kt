package org.droidsx2

import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import kr.co.iefriends.pcsx2.NativeApp
import org.droidsx2.engine.NativeEmulationSurface
import org.droidsx2.engine.NativeEmulator
import org.droidsx2.engine.NativeSession
import java.io.File

class MainActivity : ComponentActivity() {
    private var nativeCoreLoaded = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        NativeApp.attachContext(applicationContext)

        // Load the selected native library before onStart can send lifecycle callbacks.
        val engineStatus = runCatching { NativeEmulator.getStatus() }
        nativeCoreLoaded = BuildConfig.ARMSX2_CORE_ENABLED && engineStatus.isSuccess

        setContent {
            MaterialTheme {
                Droidsx2Home(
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

@Composable
private fun Droidsx2Home(
    engineStatus: String,
    nativeCoreAvailable: Boolean
) {
    val context = LocalContext.current
    val preferences = context.getSharedPreferences("droidsx2", android.content.Context.MODE_PRIVATE)

    var biosPath by rememberSaveable {
        mutableStateOf(preferences.getString("bios_path", null))
    }
    var gameUri by rememberSaveable { mutableStateOf<String?>(null) }
    var storageMessage by rememberSaveable { mutableStateOf("") }

    val sessionStatus by NativeSession.status
    val isRunning by NativeSession.isRunning
    val isPaused by NativeSession.isPaused
    val isSurfaceReady by NativeSession.isSurfaceReady

    val biosPicker = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri != null) {
            NativeSession.importBios(context, uri) { result ->
                result.onSuccess { file ->
                    biosPath = file.absolutePath
                    preferences.edit().putString("bios_path", file.absolutePath).apply()
                    storageMessage = "BIOS copiada para o armazenamento privado do aplicativo."
                }.onFailure { error ->
                    storageMessage = "Falha ao importar BIOS: ${error.message}"
                }
            }
        }
    }

    val gamePicker = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri != null) {
            runCatching {
                context.contentResolver.takePersistableUriPermission(
                    uri,
                    android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION
                )
            }
            gameUri = uri.toString()
            storageMessage = "Imagem selecionada. O arquivo continuará no local escolhido."
        }
    }

    val biosFile = biosPath?.let(::File)?.takeIf { it.isFile && it.length() > 0L }

    Surface(
        modifier = Modifier.fillMaxSize(),
        color = MaterialTheme.colorScheme.background
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .verticalScroll(rememberScrollState())
                .padding(20.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text("DROIDSX2", style = MaterialTheme.typography.headlineLarge)
            Text(
                "Emulador de PlayStation 2 desenvolvido exclusivamente para Android.",
                style = MaterialTheme.typography.bodyLarge
            )

            Card(
                modifier = Modifier.fillMaxWidth(),
                colors = CardDefaults.cardColors(
                    containerColor = MaterialTheme.colorScheme.surfaceVariant
                )
            ) {
                Column(modifier = Modifier.padding(16.dp)) {
                    Text("ESTADO DO MOTOR", style = MaterialTheme.typography.labelLarge)
                    Spacer(Modifier.height(8.dp))
                    Text(engineStatus, style = MaterialTheme.typography.bodyMedium)
                    Spacer(Modifier.height(6.dp))
                    Text(sessionStatus, style = MaterialTheme.typography.bodyMedium)
                }
            }

            if (nativeCoreAvailable) {
                Text("SUPERFÍCIE DE EMULAÇÃO", style = MaterialTheme.typography.labelLarge)
                AndroidView(
                    factory = { viewContext -> NativeEmulationSurface(viewContext) },
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(220.dp)
                )
                Text(
                    if (isSurfaceReady) "Superfície de vídeo pronta."
                    else "Aguardando a superfície de vídeo do Android...",
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )

                Button(
                    onClick = { biosPicker.launch(arrayOf("*/*")) },
                    enabled = !isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(if (biosFile == null) "Selecionar BIOS do PS2" else "Trocar BIOS")
                }
                Text(
                    biosFile?.name ?: "Nenhuma BIOS selecionada.",
                    style = MaterialTheme.typography.bodySmall
                )

                Button(
                    onClick = { gamePicker.launch(arrayOf("*/*")) },
                    enabled = !isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Selecionar imagem de jogo")
                }
                Text(
                    gameUri?.substringAfterLast('/') ?: "Nenhuma imagem selecionada: é possível iniciar apenas a BIOS.",
                    style = MaterialTheme.typography.bodySmall
                )

                Button(
                    onClick = { biosFile?.let { NativeSession.boot(context, it, null) } },
                    enabled = biosFile != null && isSurfaceReady && !isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Iniciar na BIOS")
                }

                Button(
                    onClick = { biosFile?.let { NativeSession.boot(context, it, gameUri) } },
                    enabled = biosFile != null && gameUri != null && isSurfaceReady && !isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Iniciar jogo")
                }

                Button(
                    onClick = {
                        if (isPaused) NativeSession.resume() else NativeSession.pause()
                    },
                    enabled = isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(if (isPaused) "Retomar" else "Pausar")
                }

                Button(
                    onClick = { NativeSession.stop() },
                    enabled = isRunning,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Encerrar sessão")
                }

                if (storageMessage.isNotBlank()) {
                    Text(storageMessage, style = MaterialTheme.typography.bodySmall)
                }

                Text(
                    "A primeira inicialização ainda depende de validação em um dispositivo ARM64. " +
                        "O aplicativo não inclui BIOS nem jogos.",
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            } else {
                Text(
                    "O modo ARMSX2 ainda não foi compilado nesta instalação. " +
                        "Prepare as dependências nativas e gere o APK com a opção experimental.",
                    style = MaterialTheme.typography.bodyMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
        }
    }
}

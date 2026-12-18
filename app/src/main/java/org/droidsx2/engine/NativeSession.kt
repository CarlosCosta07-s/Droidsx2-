package org.droidsx2.engine

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.util.Log
import androidx.compose.runtime.mutableStateOf
import java.io.File
import java.io.IOException
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Android-side owner of a Droidsx2 native-system session.
 *
 * This milestone loads the user's primary BIOS and runs a bounded EE diagnostic batch from the
 * reset vector. It does not start a game yet: the EE interpreter and remaining PS2 devices are
 * still under development. UI state is always published on Android's main thread.
 */
object NativeSession {
    private const val TAG = "Droidsx2Session"
    private const val BIOS_DIAGNOSTIC_INSTRUCTION_BUDGET = 250_000

    val status = mutableStateOf("Núcleo próprio aguardando BIOS")
    val isRunning = mutableStateOf(false)
    val isPaused = mutableStateOf(false)
    val isSurfaceReady = mutableStateOf(false)

    private val worker = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-NativeSystem").apply { isDaemon = true }
    }
    private val mainHandler = Handler(Looper.getMainLooper())
    private val operationActive = AtomicBoolean(false)

    fun importBios(context: Context, uri: Uri, completion: (Result<File>) -> Unit) {
        val app = context.applicationContext
        worker.execute {
            val result = runCatching {
                runCatching {
                    app.contentResolver.takePersistableUriPermission(
                        uri,
                        Intent.FLAG_GRANT_READ_URI_PERMISSION
                    )
                }

                val externalRoot = app.getExternalFilesDir(null) ?: app.filesDir
                val biosDirectory = File(externalRoot, "bios")
                if (!biosDirectory.exists() && !biosDirectory.mkdirs()) {
                    throw IOException("Não foi possível criar a pasta privada da BIOS.")
                }

                val temporary = File(biosDirectory, ".bios.bin.importing")
                val target = File(biosDirectory, "bios.bin")
                app.contentResolver.openInputStream(uri)?.use { input ->
                    temporary.outputStream().use { output -> input.copyTo(output) }
                } ?: throw IOException("O seletor de arquivos não conseguiu abrir o documento.")

                if (temporary.length() <= 0L) {
                    temporary.delete()
                    throw IOException("O arquivo selecionado está vazio.")
                }

                try {
                    Files.move(
                        temporary.toPath(),
                        target.toPath(),
                        StandardCopyOption.REPLACE_EXISTING
                    )
                } catch (error: IOException) {
                    temporary.delete()
                    throw IOException("Não foi possível finalizar a cópia da BIOS.", error)
                }
                target
            }
            mainHandler.post { completion(result) }
        }
    }

    fun onNativeSurfaceReady() {
        mainHandler.post { isSurfaceReady.value = true }
    }

    fun onNativeSurfaceUnavailable() {
        mainHandler.post { isSurfaceReady.value = false }
    }

    fun boot(@Suppress("UNUSED_PARAMETER") context: Context, biosFile: File, gameUri: String?) {
        if (!operationActive.compareAndSet(false, true)) return
        mainHandler.post {
            status.value = "Carregando a BIOS e executando diagnóstico do EE..."
            isRunning.value = true
            isPaused.value = false
        }

        worker.execute {
            val result = runCatching {
                if (!biosFile.isFile || biosFile.length() <= 0L) {
                    throw IOException("Selecione uma BIOS válida antes de continuar.")
                }

                val initializationMessage =
                    NativeBridge.nativeInitializeBios(biosFile.absolutePath)
                if (initializationMessage.startsWith("Falha", ignoreCase = true)) {
                    initializationMessage
                } else {
                    val executionMessage = NativeBridge.nativeRunInstructions(
                        BIOS_DIAGNOSTIC_INSTRUCTION_BUDGET
                    )
                    "$initializationMessage Diagnóstico EE: $executionMessage"
                }
            }

            val message = result.fold(
                onSuccess = { nativeMessage ->
                    val gameNote = if (gameUri.isNullOrBlank()) {
                        " Diagnóstico iniciado somente pela BIOS, sem montar disco."
                    } else {
                        " A imagem selecionada será integrada quando o subsistema CD/DVD estiver pronto."
                    }

                    if (nativeMessage.startsWith("Falha", ignoreCase = true)) {
                        "$nativeMessage$gameNote"
                    } else {
                        val diagnosticSummary = nativeMessage.substringAfter(
                            "Diagnóstico EE: ",
                            nativeMessage
                        )
                        if (diagnosticSummary.startsWith("sistema_nao_inicializado") ||
                            diagnosticSummary.startsWith("limite_invalido")) {
                            "Falha ao executar o diagnóstico do EE: $diagnosticSummary"
                        } else {
                            "Diagnóstico parcial concluído. A BIOS foi carregada e o EE executou " +
                                "um lote limitado a $BIOS_DIAGNOSTIC_INSTRUCTION_BUDGET instruções.\n" +
                                "$diagnosticSummary\n$gameNote " +
                                "Isto não é um boot completo nem uma sessão de jogo."
                        }
                    }
                },
                onFailure = { error ->
                    Log.e(TAG, "Falha ao preparar o sistema PS2 próprio.", error)
                    "Falha ao preparar o núcleo: ${error.message ?: error.javaClass.simpleName}"
                }
            )

            mainHandler.post {
                status.value = message
                isRunning.value = false
                isPaused.value = false
                operationActive.set(false)
            }
        }
    }

    fun pause() {
        // The EE scheduler and VM run loop do not exist yet; pause is intentionally unavailable.
    }

    fun resume() {
        // The EE scheduler and VM run loop do not exist yet; resume is intentionally unavailable.
    }

    /** Runs a bounded native interpreter batch on the session worker, never on the UI thread. */
    fun runInstructionDiagnostic(
        maximumInstructions: Int,
        completion: (Result<String>) -> Unit
    ) {
        worker.execute {
            val result = runCatching {
                NativeBridge.nativeRunInstructions(maximumInstructions)
            }
            mainHandler.post { completion(result) }
        }
    }

    fun stop() {
        worker.execute {
            runCatching { NativeBridge.nativeShutdown() }
                .onFailure { Log.w(TAG, "Falha ao liberar o sistema nativo.", it) }
            mainHandler.post {
                status.value = "Sistema nativo encerrado."
                isRunning.value = false
                isPaused.value = false
                operationActive.set(false)
            }
        }
    }
}

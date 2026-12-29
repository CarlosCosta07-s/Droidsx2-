package org.droidsx2.engine

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.util.Log
import androidx.compose.runtime.mutableStateOf
import org.droidsx2.data.GameMediaSupport
import org.droidsx2.data.GamePerformanceSettingsStore
import java.io.File
import java.io.IOException
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import kr.co.iefriends.pcsx2.NativeApp

/**
 * Owns the Android session while the upstream EE/IOP/VU/GS/SPU2 VM runs inside
 * the single droids2-core native library. The original Droidsx2 interpreter remains
 * available to host tests and explicit diagnostics, not as a parallel game runtime.
 */
object NativeSession {
    private const val TAG = "Droidsx2Session"
    private const val SURFACE_WAIT_SECONDS = 20L

    val status = mutableStateOf("Droidsx2 aguardando BIOS")
    val isRunning = mutableStateOf(false)
    val isPaused = mutableStateOf(false)
    val isSurfaceReady = mutableStateOf(false)
    val currentGameSerial = mutableStateOf("")

    private val importWorker = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-FileImport").apply { isDaemon = true }
    }
    private val vmWorker = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-UpstreamVM").apply { isDaemon = true }
    }
    private val controlWorker = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-VMControl").apply { isDaemon = true }
    }
    private val mainHandler = Handler(Looper.getMainLooper())
    private val operationActive = AtomicBoolean(false)
    private val diagnosticActive = AtomicBoolean(false)
    private val nativeSurfaceReady = AtomicBoolean(false)
    private val stopRequested = AtomicBoolean(false)

    fun importBios(context: Context, uri: Uri, completion: (Result<BiosImportResult>) -> Unit) {
        val app = context.applicationContext
        importWorker.execute {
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

                val imported = BiosImporter.importFromUri(
                    app.contentResolver,
                    uri,
                    biosDirectory
                )
                Log.i(TAG, "BIOS importada para ${imported.file.absolutePath}")
                imported
            }
            mainHandler.post { completion(result) }
        }
    }

    fun prepareGameMedia(
        context: Context,
        uri: Uri,
        completion: (Result<Unit>) -> Unit
    ) {
        val app = context.applicationContext
        importWorker.execute {
            val result = runCatching {
                GameMediaAccess.retainReadPermissionAndVerify(app, uri)
            }
            mainHandler.post { completion(result) }
        }
    }

    fun prepareChdFolder(
        context: Context,
        uri: Uri,
        completion: (Result<ChdFolderSelection>) -> Unit
    ) {
        val app = context.applicationContext
        importWorker.execute {
            val result = runCatching {
                ChdFolderAccess.retainAndStore(app, uri)
            }
            mainHandler.post { completion(result) }
        }
    }

    fun onNativeSurfaceReady() {
        nativeSurfaceReady.set(true)
        Log.i(TAG, "Superfície GS Android pronta.")
        mainHandler.post { isSurfaceReady.value = true }
    }

    fun onNativeSurfaceUnavailable() {
        nativeSurfaceReady.set(false)
        Log.w(TAG, "Superfície GS Android indisponível.")
        mainHandler.post { isSurfaceReady.value = false }
    }

    fun boot(context: Context, biosFile: File, gameUri: String?, gameFileName: String?) {
        if (!operationActive.compareAndSet(false, true)) return
        Log.i(
            TAG,
            "Sessão solicitada: jogo=${gameFileName?.takeIf { it.isNotBlank() } ?: "Menu do sistema"}; " +
                "aparelho=${Build.MANUFACTURER} ${Build.MODEL}; Android API=${Build.VERSION.SDK_INT}"
        )
        stopRequested.set(false)
        val markSessionStarting = {
            status.value = "Preparando o núcleo Android/ARM64..."
            isRunning.value = true
            isPaused.value = false
            currentGameSerial.value = ""
        }
        if (Looper.myLooper() == Looper.getMainLooper()) {
            markSessionStarting()
        } else {
            mainHandler.post { markSessionStarting() }
        }

        val app = context.applicationContext
        importWorker.execute {
            var nativeGameUri = ""
            val preparation = runCatching {
                if (!BiosImporter.isRawBiosFile(biosFile) || !biosFile.isFile) {
                    throw IOException("Selecione uma imagem binária de BIOS válida.")
                }
                nativeGameUri = gameUri?.takeIf { it.isNotBlank() }?.let {
                    GameMediaAccess.requirePersistedReadAccess(app, it)
                    GameMediaSupport.nativeLaunchUri(gameFileName.orEmpty(), it)
                }.orEmpty()

                val externalRoot = app.getExternalFilesDir(null) ?: app.filesDir
                val biosDirectory = biosFile.parentFile
                    ?: throw IOException("A pasta da BIOS não foi encontrada.")
                if (!biosDirectory.isDirectory) {
                    throw IOException("A pasta da BIOS não está disponível.")
                }

                NativeApp.initializeForDroidsx2(
                    app,
                    externalRoot.absolutePath,
                    biosDirectory.absolutePath
                )

                val surfaceDeadline = System.nanoTime() +
                    TimeUnit.SECONDS.toNanos(SURFACE_WAIT_SECONDS)
                while (!nativeSurfaceReady.get() && !stopRequested.get()) {
                    if (System.nanoTime() >= surfaceDeadline) {
                        throw IOException("A superfície de vídeo Android não ficou pronta.")
                    }
                    Thread.sleep(50)
                }
                if (stopRequested.get()) {
                    throw NativeStartupCancelledException()
                }

                // Resolve the serial on the file-import worker. The FD probe handles ISO/CHD
                // without copying the image; unknown formats simply keep core defaults.
                NativeApp.gameIniClearStage()
                val selectedSerial = gameUri?.takeIf { it.isNotBlank() }?.let { uri ->
                    runCatching { NativeApp.getGameSerialFromUri(uri) }
                        .onFailure { Log.w(TAG, "Não foi possível identificar o serial do jogo.", it) }
                        .getOrDefault("")
                }.orEmpty()
                if (selectedSerial.isNotBlank()) {
                    val gameSettings = runCatching {
                        GamePerformanceSettingsStore(app).load(selectedSerial)
                    }.onFailure {
                        Log.w(TAG, "Não foi possível ler as otimizações salvas para este jogo.", it)
                    }.getOrNull()
                    if (gameSettings != null) {
                        runCatching {
                            if (!NativeApp.gameIniBeginMergeStage(selectedSerial)) {
                                throw IOException("O núcleo recusou preparar o INI específico do jogo.")
                            }
                            gameSettings.toIniEntries().forEach { entry ->
                                NativeApp.gameIniPut(entry.section, entry.key, entry.value)
                            }
                            if (!NativeApp.gameIniCommitWrite()) {
                                throw IOException("Não foi possível preparar as opções para a próxima inicialização.")
                            }
                            Log.i(TAG, "Opções de desempenho preparadas para $selectedSerial.")
                        }.onFailure { error ->
                            NativeApp.gameIniClearStage()
                            Log.w(TAG, "As opções por jogo não foram aplicadas; usando o perfil padrão.", error)
                        }
                    }
                }
                mainHandler.post { currentGameSerial.value = selectedSerial }

                // PCSX2/ARMSX2 accepts Android content:// URIs through the
                // openContentUri callback supplied by NativeApp. An empty path
                // starts the BIOS with NoDisc.
                gameUri?.takeIf { it.isNotBlank() }?.let {
                    Log.i(TAG, "Montando mídia PS2 pelo Storage Access Framework.")
                }
                Log.i(
                    TAG,
                    "Preparação concluída: mídia=${if (nativeGameUri.isBlank()) "NoDisc" else "Android SAF"}; " +
                        "serial=${selectedSerial.ifBlank { "desconhecido" }}."
                )
            }

            preparation.onFailure { error ->
                if (NativeSessionPolicy.isStartupCancellation(error)) {
                    Log.i(TAG, "Inicialização cancelada antes de iniciar a VM.")
                    finishSession("Inicialização cancelada.")
                } else {
                    Log.e(TAG, "Falha ao preparar o host upstream.", error)
                    finishSession(
                        "Falha ao preparar o núcleo: ${error.message ?: error.javaClass.simpleName}"
                    )
                }
            }

            if (preparation.isFailure) return@execute
            if (
                NativeSessionPolicy.shouldFinishCancelledStartup(
                    preparationSucceeded = preparation.isSuccess,
                    stopRequested = stopRequested.get()
                )
            ) {
                finishSession("Inicialização cancelada.")
                return@execute
            }

            mainHandler.post {
                status.value = if (gameUri.isNullOrBlank()) {
                    "Inicializando a BIOS pela VM Android/ARM64..."
                } else {
                    "Inicializando a BIOS e montando a imagem de jogo..."
                }
            }

            vmWorker.execute {
                val result = runCatching {
                    Log.i(
                        TAG,
                        "Entrando em runVMThread; fonte=${if (nativeGameUri.isBlank()) "NoDisc" else "mídia Android SAF"}."
                    )
                    val started = NativeApp.runVMThread(nativeGameUri)
                    val bootError = NativeApp.getLastBootError()
                    val bootResult = NativeApp.getLastBootResult()
                    Log.i(
                        TAG,
                        "runVMThread retornou: started=$started; bootResult=$bootResult; " +
                            "erro=${bootError?.takeIf { it.isNotBlank() } ?: "nenhum"}."
                    )
                    if (!bootError.isNullOrBlank()) {
                        throw IOException(bootError)
                    }
                    if (!started) {
                        throw IOException("O host upstream não conseguiu iniciar a thread da VM.")
                    }
                    "Sessão da VM encerrada."
                }
                val message = result.fold(
                    onSuccess = { it },
                    onFailure = { error ->
                        Log.e(TAG, "Falha no ciclo de vida da VM upstream.", error)
                        "Falha na VM: ${error.message ?: error.javaClass.simpleName}"
                    }
                )
                finishSession(message)
            }
        }
    }

    private fun finishSession(message: String) {
        Log.i(TAG, "Sessão finalizada: $message")
        runCatching { NativeApp.gameIniClearStage() }
            .onFailure { Log.w(TAG, "Falha ao limpar opções pendentes do jogo.", it) }
        mainHandler.post {
            // Native rumble uses a repeating Android waveform. Always stop it when
            // the VM exits, including boot failures where no final zero-motor event
            // is guaranteed to reach the frontend.
            AndroidRumbleFeedback.stop()
            status.value = message
            isRunning.value = false
            isPaused.value = false
            currentGameSerial.value = ""
            operationActive.set(false)
            stopRequested.set(false)
        }
    }

    /** Receives the actual pause state from the upstream VM callback. */
    fun onNativePausedChanged(paused: Boolean) {
        mainHandler.post {
            if (operationActive.get() && !diagnosticActive.get()) {
                isPaused.value = paused
            }
        }
    }

    fun pause() {
        if (!operationActive.get() || diagnosticActive.get()) return
        runCatching { NativeApp.pause() }
            .onFailure { Log.w(TAG, "Falha ao pausar a VM upstream.", it) }
    }

    fun resume() {
        if (!operationActive.get() || diagnosticActive.get()) return
        runCatching { NativeApp.resume() }
            .onFailure { Log.w(TAG, "Falha ao retomar a VM upstream.", it) }
    }

    /** Keeps the native audio/CPU background state synchronized with Activity lifecycle. */
    fun onActivityBackgroundChanged(backgrounded: Boolean) {
        if (!operationActive.get() || diagnosticActive.get()) return
        runCatching { NativeApp.setAppBackgrounded(backgrounded) }
            .onFailure {
                Log.w(TAG, "Falha ao atualizar estado de segundo plano da VM upstream.", it)
            }
    }

    /**
     * Runs the Droidsx2-owned EE system as a bounded diagnostic, never alongside
     * an active gameplay VM. It does not start a game or replace the gameplay backend.
     */
    fun runInstructionDiagnostic(
        biosFile: File,
        maximumInstructions: Int,
        completion: (Result<String>) -> Unit
    ) {
        if (maximumInstructions !in 1..1_000_000) {
            mainHandler.post {
                completion(Result.failure(IllegalArgumentException(
                    "Use um limite entre 1 e 1.000.000 instruções."
                )))
            }
            return
        }
        if (!biosFile.isFile || !BiosImporter.isRawBiosFile(biosFile)) {
            mainHandler.post {
                completion(Result.failure(IOException(
                    "O arquivo de BIOS selecionado não é válido."
                )))
            }
            return
        }
        if (!operationActive.compareAndSet(false, true)) {
            mainHandler.post {
                completion(Result.failure(IllegalStateException(
                    "Encerre a operação atual antes de executar o diagnóstico."
                )))
            }
            return
        }

        NativeBridge.ensureLoaded()
        val upstreamActive = runCatching { NativeApp.hasActiveVM() }.getOrElse { true }
        if (upstreamActive || !diagnosticActive.compareAndSet(false, true)) {
            operationActive.set(false)
            mainHandler.post {
                completion(Result.failure(IllegalStateException(
                    "O diagnóstico exige que a VM de jogo esteja totalmente parada."
                )))
            }
            return
        }

        stopRequested.set(false)
        mainHandler.post {
            status.value = "Executando diagnóstico do núcleo Droidsx2..."
            isRunning.value = true
            isPaused.value = false
        }

        vmWorker.execute {
            val result = runCatching {
                val coreInfo = NativeBridge.nativeGetCoreInfo()
                val initialization = NativeBridge.nativeInitializeBios(biosFile.absolutePath)
                if (initialization.startsWith("Falha")) {
                    throw IOException(initialization)
                }

                val execution = NativeBridge.nativeRunInstructions(maximumInstructions)
                if (execution == "sistema_nao_inicializado" ||
                    execution.startsWith("limite_invalido")) {
                    throw IOException(execution)
                }
                "$coreInfo\n$initialization\n$execution"
            }

            runCatching { NativeBridge.nativeShutdown() }
                .onFailure { Log.w(TAG, "Falha ao liberar o núcleo próprio de diagnóstico.", it) }

            val finalResult = if (stopRequested.get()) {
                result.map { "$it\nEncerramento solicitado após o lote atual." }
            } else {
                result
            }

            mainHandler.post {
                diagnosticActive.set(false)
                operationActive.set(false)
                stopRequested.set(false)
                isRunning.value = false
                isPaused.value = false
                status.value = finalResult.fold(
                    onSuccess = { "Diagnóstico do núcleo Droidsx2 concluído." },
                    onFailure = { "Falha no diagnóstico: ${it.message ?: "erro desconhecido"}" }
                )
                completion(finalResult)
            }
        }
    }

    fun stop() {
        if (diagnosticActive.get()) {
            stopRequested.set(true)
            mainHandler.post {
                status.value = "O diagnóstico será encerrado ao fim do lote atual."
            }
            return
        }

        if (!operationActive.get()) {
            mainHandler.post {
                isRunning.value = false
                isPaused.value = false
            }
            return
        }

        stopRequested.set(true)
        mainHandler.post { status.value = "Encerrando a VM..." }
        controlWorker.execute {
            // shutdown() intentionally ignores calls made before VMManager reaches
            // Running. Wait for initialization to either finish or fail, then stop.
            while (operationActive.get() && !NativeApp.hasActiveVM()) {
                if (stopRequested.get()) Thread.sleep(50) else return@execute
            }
            if (NativeApp.hasActiveVM()) {
                runCatching { NativeApp.shutdown() }
                    .onFailure { Log.w(TAG, "Falha ao encerrar a VM upstream.", it) }
            }
        }
    }
}

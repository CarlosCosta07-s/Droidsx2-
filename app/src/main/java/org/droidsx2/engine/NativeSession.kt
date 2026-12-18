package org.droidsx2.engine

import android.content.Context
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.SystemClock
import android.os.Looper
import android.util.Log
import androidx.compose.runtime.mutableStateOf
import kr.co.iefriends.pcsx2.NativeApp
import java.io.File
import java.io.IOException
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong

/**
 * Small Android session host for the first ARMSX2 boot milestone.
 *
 * VM execution is blocking by design and therefore owns a dedicated worker.
 * Pause/resume/stop commands use a separate serialized worker. All Compose
 * state is published on the Android main thread.
 */
object NativeSession {
    private const val TAG = "Droidsx2Session"
    private const val SURFACE_READY_TIMEOUT_MS = 10_000L
    private const val SURFACE_POLL_INTERVAL_MS = 20L

    val status = mutableStateOf("Aguardando")
    val isRunning = mutableStateOf(false)
    val isPaused = mutableStateOf(false)
    val isSurfaceReady = mutableStateOf(false)

    private val vmLoopActive = AtomicBoolean(false)
    private val stopRequested = AtomicBoolean(false)
    private val nativeSurfaceAvailable = AtomicBoolean(false)
    private val sessionCounter = AtomicLong(0L)
    private val activeSessionId = AtomicLong(0L)

    private val vmExecutor = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-VM").apply { isDaemon = true }
    }
    private val controlExecutor = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-VMControl").apply { isDaemon = true }
    }
    private val ioExecutor = Executors.newSingleThreadExecutor { task ->
        Thread(task, "Droidsx2-Storage").apply { isDaemon = true }
    }
    private val mainHandler = Handler(Looper.getMainLooper())

    @Volatile
    private var nativeInitialized = false

    init {
        NativeApp.setPauseListener { paused ->
            if (vmLoopActive.get()) {
                val sessionId = activeSessionId.get()
                publishUi(
                    sessionId = sessionId,
                    statusText = if (paused) "Emulação pausada" else "Emulação em execução",
                    paused = paused
                )
            }
        }
    }

    /**
     * Marshals every Compose snapshot mutation to the main thread. Session IDs
     * discard late callbacks posted by a session that has already been replaced.
     */
    private fun publishUi(
        sessionId: Long? = null,
        statusText: String? = null,
        running: Boolean? = null,
        paused: Boolean? = null,
        surfaceReady: Boolean? = null
    ) {
        mainHandler.post {
            if (sessionId != null && activeSessionId.get() != sessionId) return@post
            statusText?.let { status.value = it }
            running?.let { isRunning.value = it }
            paused?.let { isPaused.value = it }
            surfaceReady?.let { isSurfaceReady.value = it }
        }
    }

    fun importBios(context: Context, uri: Uri, completion: (Result<File>) -> Unit) {
        val app = context.applicationContext
        ioExecutor.execute {
            val result = runCatching {
                runCatching {
                    app.contentResolver.takePersistableUriPermission(
                        uri,
                        android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION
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
        nativeSurfaceAvailable.set(true)
        publishUi(surfaceReady = true)
    }

    fun onNativeSurfaceUnavailable() {
        nativeSurfaceAvailable.set(false)
        publishUi(surfaceReady = false)
    }

    private fun awaitNativeSurface(): Boolean {
        val deadline = SystemClock.elapsedRealtime() + SURFACE_READY_TIMEOUT_MS
        while (!nativeSurfaceAvailable.get() && !stopRequested.get() &&
            SystemClock.elapsedRealtime() < deadline
        ) {
            Thread.sleep(SURFACE_POLL_INTERVAL_MS)
        }
        return nativeSurfaceAvailable.get() && !stopRequested.get()
    }

    fun boot(context: Context, biosFile: File, gameUri: String?) {
        if (!vmLoopActive.compareAndSet(false, true)) {
            publishUi(statusText = "Já existe uma sessão de emulação ativa.")
            return
        }

        stopRequested.set(false)
        val sessionId = sessionCounter.incrementAndGet()
        activeSessionId.set(sessionId)

        val app = context.applicationContext
        publishUi(
            sessionId = sessionId,
            statusText = "Preparando os recursos e o núcleo...",
            running = true,
            paused = false
        )

        vmExecutor.execute {
            try {
                val dataRoot = (app.getExternalFilesDir(null) ?: app.filesDir).apply {
                    if (!exists() && !mkdirs()) {
                        throw IOException("Não foi possível criar a pasta de dados.")
                    }
                }
                val biosDirectory = File(dataRoot, "bios").apply {
                    if (!exists() && !mkdirs()) {
                        throw IOException("Não foi possível criar a pasta da BIOS.")
                    }
                }

                if (!biosFile.isFile || biosFile.length() <= 0L) {
                    throw IOException("Selecione uma BIOS válida antes de iniciar.")
                }

                // The ARMSX2 Android host expects resources under <DataRoot>/resources.
                prepareRuntimeAssets(app, dataRoot)

                NativeApp.attachContext(app)
                if (!nativeInitialized) {
                    NativeApp.initialize(
                        dataRoot.absolutePath,
                        biosDirectory.absolutePath,
                        Build.VERSION.SDK_INT
                    )
                    nativeInitialized = true
                }

                // Pin the BIOS chosen by the user after the native settings layer exists.
                NativeApp.setSetting("Filenames", "BIOS", "string", biosFile.name)
                NativeApp.commitSettings()

                if (!awaitNativeSurface()) {
                    publishUi(
                        sessionId = sessionId,
                        statusText = if (stopRequested.get()) {
                            "Inicialização cancelada."
                        } else {
                            "Falha: a superfície de vídeo não ficou pronta em 10 segundos."
                        }
                    )
                    return@execute
                }

                // Surface callbacks can race with a rotation/background transition.
                // Recheck immediately before entering the native boot path.
                if (stopRequested.get() || !nativeSurfaceAvailable.get()) {
                    publishUi(
                        sessionId = sessionId,
                        statusText = "Inicialização cancelada: superfície de vídeo indisponível."
                    )
                    return@execute
                }

                publishUi(
                    sessionId = sessionId,
                    statusText = if (gameUri.isNullOrBlank()) {
                        "Iniciando o sistema PS2 pela BIOS..."
                    } else {
                        "Iniciando a imagem selecionada..."
                    }
                )

                val bootSucceeded = NativeApp.runVMThread(gameUri.orEmpty())
                val bootError = runCatching { NativeApp.getLastBootError() }
                    .getOrNull()
                    .orEmpty()

                publishUi(
                    sessionId = sessionId,
                    statusText = when {
                        stopRequested.get() || bootSucceeded -> "A sessão foi encerrada."
                        bootError.isNotBlank() -> "Falha ao iniciar: $bootError"
                        else -> "A sessão terminou sem relatório de erro."
                    }
                )
            } catch (error: Throwable) {
                Log.e(TAG, "Falha no ciclo de inicialização do núcleo.", error)
                publishUi(
                    sessionId = sessionId,
                    statusText = "Falha: ${error.message ?: error.javaClass.simpleName}"
                )
            } finally {
                vmLoopActive.set(false)
                stopRequested.set(false)
                publishUi(sessionId = sessionId, running = false, paused = false)
            }
        }
    }

    fun pause() {
        if (!vmLoopActive.get() || stopRequested.get()) return
        controlExecutor.execute {
            runCatching {
                if (!stopRequested.get() && NativeApp.hasActiveVM()) NativeApp.pause()
            }.onFailure { Log.w(TAG, "Não foi possível pausar a sessão.", it) }
        }
    }

    fun resume() {
        if (!vmLoopActive.get() || stopRequested.get()) return
        controlExecutor.execute {
            runCatching {
                if (!stopRequested.get() && NativeApp.hasActiveVM()) NativeApp.resume()
            }.onFailure { Log.w(TAG, "Não foi possível retomar a sessão.", it) }
        }
    }

    fun stop() {
        if (!vmLoopActive.get() || !stopRequested.compareAndSet(false, true)) return

        val sessionId = activeSessionId.get()
        publishUi(sessionId = sessionId, statusText = "Encerrando a sessão...")

        controlExecutor.execute {
            try {
                // runVMThread() may still be performing startup checks. The core's
                // shutdown entry point ignores requests before the VM is active,
                // so keep the request pending until the VM starts or the loop exits.
                while (vmLoopActive.get()) {
                    if (nativeInitialized &&
                        runCatching { NativeApp.hasActiveVM() }.getOrDefault(false)
                    ) {
                        NativeApp.shutdown()
                        return@execute
                    }
                    Thread.sleep(20)
                }
            } catch (error: InterruptedException) {
                Thread.currentThread().interrupt()
            } catch (error: Throwable) {
                Log.e(TAG, "Falha ao encerrar a sessão.", error)
                publishUi(
                    sessionId = sessionId,
                    statusText = "Falha ao encerrar: ${error.message ?: error.javaClass.simpleName}"
                )
            }
        }
    }

    fun setBackgrounded(backgrounded: Boolean) {
        if (!nativeInitialized) return
        runCatching { NativeApp.setAppBackgrounded(backgrounded) }
            .onFailure { Log.w(TAG, "Falha ao atualizar estado de background.", it) }
    }

    private fun prepareRuntimeAssets(context: Context, dataRoot: File) {
        val assets = File(dataRoot, "resources")
        copyAssetTree(context, "resources", assets)
        runCatching {
            val noMedia = File(assets, ".nomedia")
            if (assets.isDirectory && !noMedia.exists()) noMedia.createNewFile()
        }
    }

    private fun copyAssetTree(context: Context, assetPath: String, destination: File) {
        val children = runCatching { context.assets.list(assetPath)?.toList() }
            .getOrNull()
            .orEmpty()

        if (children.isNotEmpty()) {
            if (!destination.isDirectory && !destination.mkdirs()) {
                throw IOException("Não foi possível criar ${destination.absolutePath}")
            }
            children.forEach { child ->
                copyAssetTree(context, "$assetPath/$child", File(destination, child))
            }
            return
        }

        if (destination.exists()) return

        val stream = runCatching { context.assets.open(assetPath) }.getOrNull()
        if (stream == null) {
            // Android's AssetManager returns an empty list for empty directories too.
            if (!destination.exists() && !destination.mkdirs()) {
                throw IOException("Não foi possível criar ${destination.absolutePath}")
            }
            return
        }

        destination.parentFile?.let { parent ->
            if (!parent.exists() && !parent.mkdirs()) {
                throw IOException("Não foi possível criar ${parent.absolutePath}")
            }
        }
        stream.use { input ->
            destination.outputStream().use { output -> input.copyTo(output) }
        }
    }
}

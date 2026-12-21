package org.droidsx2.ui

import android.content.Context
import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.Crossfade
import androidx.compose.animation.core.tween
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import kotlinx.coroutines.delay
import org.droidsx2.data.GameEntry
import org.droidsx2.data.GameLibrary
import org.droidsx2.data.VirtualControlsSettings
import org.droidsx2.data.VirtualControlsSettingsStore
import org.droidsx2.device.AndroidDeviceProfile
import org.droidsx2.engine.AndroidRumbleFeedback
import org.droidsx2.engine.BiosImporter
import org.droidsx2.engine.ChdFolderAccess
import org.droidsx2.engine.NativeSession
import org.droidsx2.ui.game.GameScreen
import org.droidsx2.ui.game.VirtualControlsEditorScreen
import org.droidsx2.ui.home.HomeScreen
import org.droidsx2.ui.intro.Ps2BootIntro
import java.io.File

private enum class Screen { Intro, Home, Game, ControlsEditor }

private const val PREFS = "droidsx2"
private const val KEY_INTRO_SEEN = "intro_seen"
private const val KEY_INTRO_SOUND = "intro_sound"
private const val KEY_BIOS_PATH = "bios_path"

/** Raiz da interface, biblioteca, configurações e sessão nativa. */
@Composable
fun Droidsx2App(
    engineStatus: String,
    nativeCoreAvailable: Boolean
) {
    val context = LocalContext.current
    val prefs = remember { context.getSharedPreferences(PREFS, Context.MODE_PRIVATE) }
    val library = remember { GameLibrary(context) }
    val controlsStore = remember { VirtualControlsSettingsStore(context) }
    val deviceProfileSummary = remember(context) { AndroidDeviceProfile.read(context).summary() }

    var screen by rememberSaveable {
        mutableStateOf(if (prefs.getBoolean(KEY_INTRO_SEEN, false)) Screen.Home else Screen.Intro)
    }
    var launchUri by rememberSaveable { mutableStateOf<String?>(null) }
    var launchFileName by rememberSaveable { mutableStateOf<String?>(null) }
    var biosPath by rememberSaveable { mutableStateOf(prefs.getString(KEY_BIOS_PATH, null)) }
    var introSound by remember { mutableStateOf(prefs.getBoolean(KEY_INTRO_SOUND, true)) }
    var games by remember { mutableStateOf(library.load()) }
    var virtualControls by remember { mutableStateOf(controlsStore.load()) }
    var notice by remember { mutableStateOf<String?>(null) }
    var chdFolderLabel by rememberSaveable {
        mutableStateOf(ChdFolderAccess.savedLabel(context))
    }

    val sessionStatus by NativeSession.status
    val biosFile = biosPath?.let(::File)?.takeIf(BiosImporter::isRawBiosFile)

    fun updateVirtualControls(value: VirtualControlsSettings) {
        virtualControls = value
        controlsStore.save(value)
    }

    LaunchedEffect(context, virtualControls.rumbleEnabled) {
        AndroidRumbleFeedback.setEnabled(context, virtualControls.rumbleEnabled)
    }

    LaunchedEffect(notice) {
        if (notice != null) {
            delay(4000)
            notice = null
        }
    }

    val biosPicker = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri != null) {
            NativeSession.importBios(context, uri) { result ->
                result.onSuccess { imported ->
                    biosPath = imported.file.absolutePath
                    prefs.edit().putString(KEY_BIOS_PATH, imported.file.absolutePath).apply()
                    notice = if (imported.extractedFromZip) {
                        "BIOS extraída do ZIP e copiada para o armazenamento privado."
                    } else {
                        "BIOS binária copiada para o armazenamento privado."
                    }
                }.onFailure { error ->
                    notice = "Falha ao importar BIOS: " + (error.message ?: "erro desconhecido")
                }
            }
        }
    }

    val chdFolderPicker = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocumentTree()
    ) { uri: Uri? ->
        if (uri != null) {
            NativeSession.prepareChdFolder(context, uri) { result ->
                result.onSuccess { selection ->
                    chdFolderLabel = selection.displayName
                    notice = "Pasta de CHDs configurada: ${selection.displayName}."
                }.onFailure { error ->
                    notice = "Não foi possível conceder acesso à pasta: " +
                        (error.message ?: "erro desconhecido")
                }
            }
        }
    }

    val gamePicker = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri != null) {
            NativeSession.prepareGameMedia(context, uri) { accessResult ->
                accessResult.onSuccess {
                    val fileName = GameLibrary.displayName(context, uri)
                    val entry = GameEntry(
                        uri = uri.toString(),
                        title = GameLibrary.titleFrom(fileName),
                        fileName = fileName
                    )
                    if (games.none { it.uri == entry.uri }) {
                        games = games + entry
                        library.save(games)
                        notice = "“" + entry.title + "” foi adicionado à biblioteca."
                    } else {
                        notice = "Esse jogo já está na biblioteca."
                    }
                }.onFailure { error ->
                    notice = "Não foi possível adicionar a imagem: " +
                        (error.message ?: "acesso ao arquivo indisponível.")
                }
            }
        }
    }

    fun finishIntro() {
        prefs.edit().putBoolean(KEY_INTRO_SEEN, true).apply()
        screen = Screen.Home
    }

    Crossfade(
        targetState = screen,
        animationSpec = tween(700),
        label = "screen"
    ) { current ->
        when (current) {
            Screen.Intro -> Ps2BootIntro(
                soundEnabled = introSound,
                onFinished = ::finishIntro
            )

            Screen.Home -> HomeScreen(
                games = games,
                biosFile = biosFile,
                engineAvailable = nativeCoreAvailable,
                engineStatus = engineStatus,
                sessionStatus = sessionStatus,
                chdFolderLabel = chdFolderLabel,
                onSelectChdFolder = { chdFolderPicker.launch(null) },
                deviceProfileSummary = deviceProfileSummary,
                notice = notice,
                introSoundEnabled = introSound,
                onToggleIntroSound = {
                    introSound = it
                    prefs.edit().putBoolean(KEY_INTRO_SOUND, it).apply()
                },
                onReplayIntro = { screen = Screen.Intro },
                onRunCoreDiagnostic = {
                    val selectedBios = biosFile
                    if (selectedBios == null) {
                        notice = "Importe uma BIOS válida antes do diagnóstico."
                    } else {
                        NativeSession.runInstructionDiagnostic(selectedBios, 2_000) { result ->
                            notice = result.fold(
                                onSuccess = { output ->
                                    val reason = output.substringAfter("motivo=", "sem motivo")
                                        .substringBefore(';')
                                    val finalPc = output.substringAfter("pc_final=", "indisponível")
                                        .substringBefore(';')
                                    "Diagnóstico Droidsx2: $reason; PC final $finalPc."
                                },
                                onFailure = { error ->
                                    "Falha no diagnóstico Droidsx2: ${error.message ?: "erro desconhecido"}"
                                }
                            )
                        }
                    }
                },
                onImportBios = { biosPicker.launch(arrayOf("*/*")) },
                onAddGame = { gamePicker.launch(arrayOf("*/*")) },
                onRemoveGame = { removed ->
                    games = games.filterNot { it.uri == removed.uri }
                    library.save(games)
                    notice = "“" + removed.title + "” foi removido da biblioteca."
                },
                onEditVirtualControls = { screen = Screen.ControlsEditor },
                onLaunch = { uri, fileName ->
                    if (biosFile != null && nativeCoreAvailable) {
                        launchUri = uri
                        launchFileName = fileName
                        screen = Screen.Game
                    } else {
                        notice = if (!nativeCoreAvailable) {
                            "O núcleo de emulação não está compilado nesta instalação."
                        } else {
                            "Importe uma BIOS em Ajustes antes de jogar."
                        }
                    }
                }
            )

            Screen.Game -> {
                if (biosFile != null) {
                    GameScreen(
                        gameUri = launchUri,
                        gameFileName = launchFileName,
                        biosFile = biosFile,
                        virtualControls = virtualControls,
                        onExit = { screen = Screen.Home }
                    )
                }
            }

            Screen.ControlsEditor -> VirtualControlsEditorScreen(
                settings = virtualControls,
                onSettingsChange = ::updateVirtualControls,
                onBack = { screen = Screen.Home }
            )
        }
    }
}

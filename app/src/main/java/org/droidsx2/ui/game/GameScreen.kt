package org.droidsx2.ui.game

import android.app.Activity
import android.os.PowerManager
import androidx.activity.compose.BackHandler
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import org.droidsx2.engine.AndroidRumbleFeedback
import org.droidsx2.data.GamePerformanceSettings
import org.droidsx2.data.GamePerformanceSettingsStore
import org.droidsx2.engine.AndroidPerformanceSnapshot
import kr.co.iefriends.pcsx2.NativeApp
import org.droidsx2.engine.AndroidPowerSnapshot
import org.droidsx2.engine.AndroidPerformancePolicy
import org.droidsx2.engine.NativeEmulationSurface
import org.droidsx2.engine.NativeSession
import org.droidsx2.data.VirtualControlsSettings
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import java.io.File
import java.util.Locale
import kotlin.math.PI
import kotlin.math.roundToInt
import kotlin.math.sin

/** Tela da sessão PS2. A superfície é entregue ao host Android upstream do GS. */
@Composable
fun GameScreen(
    gameUri: String?,
    gameFileName: String?,
    biosFile: File,
    virtualControls: VirtualControlsSettings,
    onExit: () -> Unit
) {
    val context = LocalContext.current
    val activity = context as? Activity
    val lifecycleOwner = context as? LifecycleOwner
    val sustainedPerformanceEnabled = remember(context) {
        context.applicationContext
            .getSharedPreferences("droidsx2", android.content.Context.MODE_PRIVATE)
            .getBoolean("sustained_performance_enabled", false)
    }
    val powerManager = remember(context) {
        context.getSystemService(PowerManager::class.java)
    }
    val sustainedPerformanceSupported = remember(powerManager) {
        runCatching { powerManager?.isSustainedPerformanceModeSupported() == true }
            .getOrDefault(false)
    }
    var thermalStatus by remember(powerManager) {
        androidx.compose.runtime.mutableStateOf(
            runCatching { powerManager?.currentThermalStatus }.getOrNull()
        )
    }
    DisposableEffect(powerManager) {
        val listener = PowerManager.OnThermalStatusChangedListener { status ->
            thermalStatus = status
        }
        runCatching { powerManager?.addThermalStatusListener(listener) }
        onDispose {
            runCatching { powerManager?.removeThermalStatusListener(listener) }
        }
    }
    val status by NativeSession.status
    val isRunning by NativeSession.isRunning
    val isSurfaceReady by NativeSession.isSurfaceReady
    val gameSerial by NativeSession.currentGameSerial
    val gamePerformanceSettingsStore = remember(context) {
        GamePerformanceSettingsStore(context)
    }
    var gamePerformanceSettings by remember {
        mutableStateOf(GamePerformanceSettings())
    }
    var showGamePerformanceSettings by remember { mutableStateOf(false) }

    var started by remember { mutableStateOf(false) }
    var ended by remember { mutableStateOf(false) }
    var exitWhenStopped by remember { mutableStateOf(false) }
    var controlsVisible by remember(virtualControls.enabled) { mutableStateOf(virtualControls.enabled) }
    var showPowerDiagnostics by remember { mutableStateOf(false) }
    var loadingPowerSnapshot by remember { mutableStateOf(false) }
    var powerSnapshot by remember { mutableStateOf<AndroidPowerSnapshot?>(null) }

    LaunchedEffect(gameSerial) {
        gamePerformanceSettings = if (gameSerial.isNotBlank()) {
            withContext(Dispatchers.IO) {
                gamePerformanceSettingsStore.load(gameSerial) ?: GamePerformanceSettings()
            }
        } else {
            GamePerformanceSettings()
        }
    }

    LaunchedEffect(isSurfaceReady) {
        if (isSurfaceReady && !started) {
            started = true
            NativeSession.boot(context, biosFile, gameUri, gameFileName)
        }
    }

    LaunchedEffect(started, isRunning) {
        if (started && !isRunning) {
            delay(500)
            ended = true
        }
    }

    LaunchedEffect(exitWhenStopped, isRunning) {
        if (exitWhenStopped && !isRunning) {
            exitWhenStopped = false
            onExit()
        }
    }

    LaunchedEffect(isRunning) {
        if (!isRunning) AndroidRumbleFeedback.stop()
    }

    // Read sysfs only after an explicit request; never poll clocks in the hot path.
    LaunchedEffect(showPowerDiagnostics) {
        if (!showPowerDiagnostics) return@LaunchedEffect
        loadingPowerSnapshot = true
        powerSnapshot = withContext(Dispatchers.IO) {
            AndroidPowerSnapshot.read()
        }
        loadingPowerSnapshot = false
    }

    LaunchedEffect(isRunning, sustainedPerformanceEnabled, sustainedPerformanceSupported, thermalStatus) {
        val shouldEnable = AndroidPerformancePolicy.shouldEnableSustainedMode(
            sessionRunning = isRunning,
            activityResumed = lifecycleOwner?.lifecycle?.currentState
                ?.isAtLeast(Lifecycle.State.RESUMED) == true,
            userEnabled = sustainedPerformanceEnabled,
            deviceSupported = sustainedPerformanceSupported,
            thermalStatus = thermalStatus,
            severeThermalStatus = PowerManager.THERMAL_STATUS_SEVERE
        )
        runCatching { activity?.window?.setSustainedPerformanceMode(shouldEnable) }
    }

    DisposableEffect(activity) {
        onDispose {
            runCatching { activity?.window?.setSustainedPerformanceMode(false) }
            AndroidRumbleFeedback.stop()
        }
    }

    BackHandler {
        if (isRunning) {
            // Keep the SurfaceView alive until the native CPU thread has observed
            // the stop request and completed VMManager::Shutdown().
            exitWhenStopped = true
            NativeSession.stop()
        } else {
            onExit()
        }
    }

    Box(Modifier.fillMaxSize().background(Color.Black)) {
        AndroidView(
            factory = {
                NativeEmulationSurface(
                    it,
                    leftStickSettings = virtualControls.leftStick,
                    rightStickSettings = virtualControls.rightStick
                )
            },
            modifier = Modifier.fillMaxSize(),
            update = { it.setSessionActive(isRunning) }
        )

        if (isRunning) {
            PerformanceHud(
                modifier = Modifier.align(Alignment.TopEnd),
                thermalStatus = thermalStatus,
                onCapturePowerDiagnostics = { showPowerDiagnostics = true },
                onEditGamePerformance = { showGamePerformanceSettings = true },
                gamePerformanceAvailable = gameSerial.isNotBlank()
            )
        }

        if (showPowerDiagnostics) {
            AlertDialog(
                onDismissRequest = { showPowerDiagnostics = false },
                title = { Text("DIAGNÓSTICO DO APARELHO") },
                text = {
                    Text(
                        text = when {
                            loadingPowerSnapshot -> "Lendo clocks, limites de frequência e zonas térmicas..."
                            powerSnapshot != null -> powerSnapshot!!.displayText()
                            else -> "O Android não disponibilizou dados suficientes de clock ou temperatura."
                        },
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            lineHeight = 18.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                },
                confirmButton = {
                    TextButton(onClick = { showPowerDiagnostics = false }) {
                        Text("FECHAR")
                    }
                }
            )
        }

        if (showGamePerformanceSettings && gameSerial.isNotBlank()) {
            GamePerformanceSettingsDialog(
                initialSettings = gamePerformanceSettings,
                onDismiss = { showGamePerformanceSettings = false },
                onSave = { settings ->
                    gamePerformanceSettingsStore.save(gameSerial, settings)
                    gamePerformanceSettings = settings
                    showGamePerformanceSettings = false
                }
            )
        }

        if (!ended) {
            val veilAlpha by animateFloatAsState(
                targetValue = if (isRunning) 0f else 1f,
                animationSpec = tween(if (isRunning) 550 else 250),
                label = "vm-start-veil"
            )
            if (veilAlpha > 0.01f) {
                LoadingVeil(
                    status = status,
                    modifier = Modifier.graphicsLayer { alpha = veilAlpha }
                )
            }
            if (isRunning && virtualControls.enabled) {
                VirtualControlsOverlay(
                    settings = virtualControls,
                    visible = controlsVisible,
                    onVisibilityChange = { controlsVisible = it }
                )
            }
        } else {
            SessionResultPanel(
                message = status,
                failed = status.startsWith("Falha", ignoreCase = true),
                onBack = onExit
            )
        }
    }
}


/**
 * Keeps one-second native telemetry updates local to the HUD. The game SurfaceView
 * and the rest of GameScreen do not recompose for each performance sample.
 */
@Composable
private fun PerformanceHud(
    modifier: Modifier = Modifier,
    thermalStatus: Int?,
    onCapturePowerDiagnostics: () -> Unit,
    onEditGamePerformance: () -> Unit,
    gamePerformanceAvailable: Boolean
) {
    var performanceSnapshot by remember {
        mutableStateOf<AndroidPerformanceSnapshot?>(null)
    }
    var fps by remember { mutableStateOf<Float?>(null) }
    var expanded by remember { mutableStateOf(false) }

    // The collapsed HUD needs only one float. Avoid building and parsing the
    // full native JSON snapshot until the user opens the detailed telemetry.
    LaunchedEffect(expanded) {
        while (true) {
            if (expanded) {
                val snapshot = AndroidPerformanceSnapshot.read()
                performanceSnapshot = snapshot
                fps = snapshot?.fps ?: readLightweightFps()
            } else {
                performanceSnapshot = null
                fps = readLightweightFps()
            }
            delay(1000)
        }
    }

    val metrics = performanceSnapshot
    val fpsLabel = fps?.asFpsLabel() ?: "FPS: --"

    Column(
        modifier = modifier
            .padding(top = 12.dp, end = 14.dp)
            .background(Color.Black.copy(alpha = 0.72f), RoundedCornerShape(12.dp))
            .padding(horizontal = 11.dp, vertical = 8.dp),
        horizontalAlignment = Alignment.End,
        verticalArrangement = Arrangement.spacedBy(5.dp)
    ) {
        Row(
            modifier = Modifier
                .clip(RoundedCornerShape(7.dp))
                .clickable { expanded = !expanded }
                .padding(horizontal = 2.dp, vertical = 1.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            Text(
                text = fpsLabel,
                color = Color(0xFF55E36F),
                fontSize = 15.sp,
                fontWeight = FontWeight.Bold
            )
            Text(
                text = if (expanded) "MENOS  ▴" else "DETALHES  ▾",
                color = Color.White.copy(alpha = 0.76f),
                fontSize = 8.sp,
                fontWeight = FontWeight.SemiBold
            )
        }

        if (expanded) {
            Column(
                horizontalAlignment = Alignment.End,
                verticalArrangement = Arrangement.spacedBy(3.dp)
            ) {
                Text(
                    text = "EE ${metrics?.eePercent?.asPercent() ?: "--"}  ·  " +
                        "IOP ${metrics?.iopPercent?.asPercent() ?: "--"}  ·  " +
                        "VU ${metrics?.vuPercent?.asPercent() ?: "--"}",
                    color = Color.White.copy(alpha = 0.90f),
                    fontSize = 10.sp
                )
                Text(
                    text = "GS ${metrics?.gsPercent?.asPercent() ?: "--"}  ·  " +
                        "GS bk ${metrics?.gsBackPercent?.asPercent() ?: "--"}  ·  " +
                        "GPU ${metrics?.gpuPercent?.asPercent() ?: "--"}",
                    color = Color.White.copy(alpha = 0.84f),
                    fontSize = 10.sp
                )
                Text(
                    text = "${metrics?.averageFrameTimeMs?.asMilliseconds() ?: "--"} ms  ·  " +
                        "${metrics?.speedPercent?.asPercent() ?: "--"} speed",
                    color = Color.White.copy(alpha = 0.80f),
                    fontSize = 10.sp
                )
                Text(
                    text = "TÉRMICO: ${thermalStatus?.toThermalLabel() ?: "INDISPONÍVEL"}",
                    color = if ((thermalStatus ?: 0) >= PowerManager.THERMAL_STATUS_SEVERE) {
                        Color(0xFFFF8A65)
                    } else {
                        Color.White.copy(alpha = 0.72f)
                    },
                    fontSize = 9.sp
                )
                Text(
                    text = "CAPTURAR CLOCKS / TEMPERATURAS",
                    modifier = Modifier.clickable(onClick = onCapturePowerDiagnostics),
                    color = Ps2Colors.Cyan,
                    fontSize = 9.sp,
                    fontWeight = FontWeight.SemiBold
                )
                Text(
                    text = if (gamePerformanceAvailable) {
                        "OTIMIZAÇÕES DESTE JOGO"
                    } else {
                        "OPÇÕES POR JOGO INDISPONÍVEIS"
                    },
                    modifier = Modifier.clickable(
                        enabled = gamePerformanceAvailable,
                        onClick = onEditGamePerformance
                    ),
                    color = if (gamePerformanceAvailable) Ps2Colors.Cyan else Ps2Colors.TextMuted,
                    fontSize = 9.sp,
                    fontWeight = FontWeight.SemiBold
                )
            }
        }
    }
}

private fun readLightweightFps(): Float? = runCatching {
    NativeApp.getFPS().takeIf { it.isFinite() && it >= 0f }
}.getOrNull()

private fun Float.asFpsLabel(): String {
    if (!isFinite() || this < 0f) return "FPS: --"
    val tenths = (this * 10f).roundToInt()
    return "FPS: ${tenths / 10}.${tenths % 10}"
}

private fun Float.asPercent(): String =
    if (isFinite() && this >= 0f) String.format(Locale.US, "%.0f%%", this) else "--"

private fun Float.asMilliseconds(): String =
    if (isFinite() && this >= 0f) String.format(Locale.US, "%.1f", this) else "--"

private fun Int.toThermalLabel(): String = when (this) {
    PowerManager.THERMAL_STATUS_NONE -> "NORMAL"
    PowerManager.THERMAL_STATUS_LIGHT -> "LEVE"
    PowerManager.THERMAL_STATUS_MODERATE -> "MODERADO"
    PowerManager.THERMAL_STATUS_SEVERE -> "SEVERO"
    PowerManager.THERMAL_STATUS_CRITICAL -> "CRÍTICO"
    PowerManager.THERMAL_STATUS_EMERGENCY -> "EMERGÊNCIA"
    PowerManager.THERMAL_STATUS_SHUTDOWN -> "DESLIGAMENTO"
    else -> "DESCONHECIDO"
}

@Composable
private fun LoadingVeil(status: String, modifier: Modifier = Modifier) {
    Box(
        modifier = modifier
            .fillMaxSize()
            .background(Ps2Colors.Void),
        contentAlignment = Alignment.Center
    ) {
        Column(
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(22.dp)
        ) {
            FloatingDots()
            Text(
                status.uppercase(),
                modifier = Modifier.padding(horizontal = 40.dp),
                textAlign = TextAlign.Center,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 10.sp,
                    letterSpacing = 3.sp,
                    color = Ps2Colors.TextSecondary
                )
            )
        }
    }
}

@Composable
private fun FloatingDots() {
    val t = rememberInfiniteTransition(label = "diagnostic-dots").animateFloat(
        initialValue = 0f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(
            tween(2000, easing = LinearEasing),
            RepeatMode.Restart
        ),
        label = "dots-phase"
    )
    Canvas(Modifier.fillMaxWidth().padding(horizontal = 110.dp).height(34.dp)) {
        val count = 7
        val gap = size.width / (count - 1)
        for (index in 0 until count) {
            val phase = t.value * 2f * PI.toFloat() - index * 0.7f
            val lift = sin(phase) * size.height * 0.32f
            val alpha = 0.35f + 0.65f * ((sin(phase) + 1f) / 2f)
            drawCircle(
                color = Ps2Colors.Cyan.copy(alpha = alpha),
                radius = 3.2f * density,
                center = Offset(index * gap, size.height / 2f - lift)
            )
        }
    }
}

@Composable
private fun SessionResultPanel(
    message: String,
    failed: Boolean,
    onBack: () -> Unit
) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Ps2Colors.Void.copy(alpha = 0.96f))
            .padding(24.dp),
        contentAlignment = Alignment.Center
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .background(
                    color = Ps2Colors.Deep.copy(alpha = 0.92f),
                    shape = RoundedCornerShape(20.dp)
                )
                .padding(22.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(16.dp)
        ) {
            Text(
                if (failed) "FALHA NA SESSÃO" else "SESSÃO ENCERRADA",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 13.sp,
                    letterSpacing = 3.sp,
                    color = if (failed) Ps2Colors.Danger else Ps2Colors.Cyan
                )
            )
            Text(
                message,
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(1f, fill = false)
                    .verticalScroll(rememberScrollState()),
                textAlign = TextAlign.Start,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 12.sp,
                    lineHeight = 18.sp,
                    color = Ps2Colors.TextSecondary
                )
            )
            Text(
                "A montagem de imagens está conectada ao leitor CD/DVD. O primeiro boot, o vídeo e o áudio ainda precisam de validação em aparelho. Para CHDs com dependências, selecione em Ajustes a pasta que contém os arquivos pais.",
                modifier = Modifier.fillMaxWidth(),
                textAlign = TextAlign.Center,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 11.sp,
                    color = Ps2Colors.TextMuted
                )
            )
            Ps2PillButton(
                label = "VOLTAR À BIBLIOTECA",
                onClick = onBack,
                modifier = Modifier.fillMaxWidth()
            )
        }
    }
}

package org.droidsx2.ui.game

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import kotlinx.coroutines.delay
import org.droidsx2.engine.NativeEmulationSurface
import org.droidsx2.engine.NativeSession
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import java.io.File
import kotlin.math.PI
import kotlin.math.sin

/**
 * Tela de emulação: superfície nativa em tela cheia, véu de carregamento no
 * estilo da abertura e um menu de pausa (botão ☰ ou o botão voltar).
 */
@Composable
fun GameScreen(
    gameUri: String?,
    biosFile: File,
    onExit: () -> Unit
) {
    val context = LocalContext.current
    val status by NativeSession.status
    val isRunning by NativeSession.isRunning
    val isPaused by NativeSession.isPaused
    val isSurfaceReady by NativeSession.isSurfaceReady

    var started by remember { mutableStateOf(false) }
    var ended by remember { mutableStateOf(false) }
    var menuOpen by remember { mutableStateOf(false) }

    // Só inicia a VM quando a superfície de vídeo do Android está pronta.
    LaunchedEffect(isSurfaceReady) {
        if (isSurfaceReady && !started) {
            started = true
            NativeSession.boot(context, biosFile, gameUri)
        }
    }

    // A sessão terminou? A pequena espera evita confundir a janela entre
    // "boot() chamado" e "isRunning = true" com um encerramento.
    LaunchedEffect(started, isRunning) {
        if (started && !isRunning) {
            delay(700)
            ended = true
        }
    }

    val failed = ended && status.contains("Falha", ignoreCase = true)
    LaunchedEffect(ended, failed) {
        if (ended && !failed) onExit()
    }

    BackHandler(enabled = !failed) { menuOpen = !menuOpen }

    Box(Modifier.fillMaxSize().background(Color.Black)) {
        AndroidView(
            factory = { NativeEmulationSurface(it) },
            modifier = Modifier.fillMaxSize()
        )

        // Véu de carregamento: some depois que a sessão está rodando.
        val veilAlpha by animateFloatAsState(
            targetValue = if (isRunning) 0f else 1f,
            animationSpec = tween(if (isRunning) 1400 else 300),
            label = "veil"
        )
        if (veilAlpha > 0.01f) {
            LoadingVeil(status = status, modifier = Modifier.graphicsLayer { alpha = veilAlpha })
        }

        // Botão do menu, discreto.
        if (isRunning) {
            Box(
                modifier = Modifier
                    .align(Alignment.TopStart)
                    .padding(14.dp)
                    .size(38.dp)
                    .clip(CircleShape)
                    .background(Color.Black.copy(alpha = 0.35f))
                    .border(1.dp, Ps2Colors.GlassBorder, CircleShape)
                    .clickable { menuOpen = true },
                contentAlignment = Alignment.Center
            ) {
                Text("☰", style = TextStyle(fontSize = 16.sp, color = Ps2Colors.TextPrimary.copy(alpha = 0.85f)))
            }
        }

        AnimatedVisibility(
            visible = menuOpen && !failed,
            enter = fadeIn(tween(180)),
            exit = fadeOut(tween(140))
        ) {
            PauseMenu(
                paused = isPaused,
                onDismiss = { menuOpen = false },
                onToggle = {
                    if (isPaused) NativeSession.resume() else NativeSession.pause()
                    menuOpen = false
                },
                onStop = {
                    menuOpen = false
                    NativeSession.stop()
                }
            )
        }

        if (failed) {
            ErrorPanel(message = status, onBack = onExit)
        }
    }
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

/** Pontos de luz que sobem e descem em onda, ecoando a poeira da abertura. */
@Composable
private fun FloatingDots() {
    val t = rememberInfiniteTransition(label = "dots").animateFloat(
        initialValue = 0f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(2000, easing = LinearEasing), RepeatMode.Restart),
        label = "dots-phase"
    )
    Canvas(Modifier.width(120.dp).size(width = 120.dp, height = 34.dp)) {
        val count = 7
        val gap = size.width / (count - 1)
        for (i in 0 until count) {
            val phase = t.value * 2f * PI.toFloat() - i * 0.7f
            val lift = sin(phase) * size.height * 0.32f
            val a = 0.35f + 0.65f * ((sin(phase) + 1f) / 2f)
            drawCircle(
                color = Ps2Colors.Cyan.copy(alpha = a),
                radius = 3.2f * density,
                center = Offset(i * gap, size.height / 2f - lift)
            )
        }
    }
}

@Composable
private fun PauseMenu(
    paused: Boolean,
    onDismiss: () -> Unit,
    onToggle: () -> Unit,
    onStop: () -> Unit
) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Ps2Colors.Void.copy(alpha = 0.72f))
            .clickable(onClick = onDismiss),
        contentAlignment = Alignment.Center
    ) {
        val shape = RoundedCornerShape(20.dp)
        Column(
            modifier = Modifier
                .clip(shape)
                .background(Ps2Colors.Deep.copy(alpha = 0.94f))
                .border(1.dp, Ps2Colors.GlassBorder, shape)
                // Evita que o toque dentro do painel feche o menu.
                .clickable(enabled = false) {}
                .padding(horizontal = 36.dp, vertical = 28.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(14.dp)
        ) {
            Text(
                if (paused) "EM PAUSA" else "MENU",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 13.sp,
                    letterSpacing = 5.sp,
                    color = Ps2Colors.Cyan
                )
            )
            Ps2PillButton(
                label = if (paused) "RETOMAR" else "PAUSAR",
                onClick = onToggle,
                modifier = Modifier.width(220.dp)
            )
            Ps2PillButton(
                label = "ENCERRAR SESSÃO",
                onClick = onStop,
                primary = false,
                modifier = Modifier.width(220.dp)
            )
        }
    }
}

@Composable
private fun ErrorPanel(message: String, onBack: () -> Unit) {
    Box(
        modifier = Modifier.fillMaxSize().background(Ps2Colors.Void.copy(alpha = 0.92f)),
        contentAlignment = Alignment.Center
    ) {
        Column(
            modifier = Modifier.padding(32.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(18.dp)
        ) {
            Text(
                "NÃO FOI POSSÍVEL INICIAR",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 13.sp,
                    letterSpacing = 4.sp,
                    color = Ps2Colors.Danger
                )
            )
            Text(
                message,
                textAlign = TextAlign.Center,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 14.sp,
                    color = Ps2Colors.TextSecondary
                )
            )
            Ps2PillButton("VOLTAR AO MENU", onClick = onBack)
        }
    }
}

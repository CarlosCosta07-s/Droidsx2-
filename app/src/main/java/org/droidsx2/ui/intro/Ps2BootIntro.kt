package org.droidsx2.ui.intro

import android.os.SystemClock
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.waitForUpOrCancellation
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.geometry.lerp as lerpOffset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.lerp as lerpColor
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.withTimeoutOrNull
import org.droidsx2.ui.components.PsSymbol
import org.droidsx2.ui.components.drawPsSymbol
import org.droidsx2.ui.components.emblemOffset
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.exp
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin
import kotlin.random.Random

/**
 * Abertura de primeira execução, em três atos:
 *
 * 1. **Texto:** a frase de homenagem enquanto quadrado, triângulo, X e círculo
 *    aparecem e acendem, um a um, com o brilho da cor de cada botão.
 * 2. **Voo:** as torres translúcidas sobem no vazio e os símbolos decolam,
 *    cruzando a cena em órbitas com rastro de luz.
 * 3. **Marca:** os símbolos convergem no losango dos botões de ação, há um
 *    clarão e o wordmark DROIDSX2 se revela.
 *
 * Para pular, é preciso segurar a tela por 3 segundos (depois do primeiro segundo
 * de abertura), com uma barra de progresso na base da tela; assim um toque sem querer não pula.
 */
@Composable
fun Ps2BootIntro(
    soundEnabled: Boolean,
    onFinished: () -> Unit,
    modifier: Modifier = Modifier
) {
    val currentOnFinished by rememberUpdatedState(onFinished)
    val timeline = remember { mutableFloatStateOf(-1f) }
    // Instante (uptime, ms) em que o dedo encostou; -1 quando não há toque segurando.
    val holdStartMs = remember { mutableLongStateOf(-1L) }
    var done by remember { mutableStateOf(false) }
    val towers = remember { buildTowers() }
    val motes = remember { buildMotes() }

    fun finish() {
        if (!done) {
            done = true
            currentOnFinished()
        }
    }

    // Mantém a trilha e a animação sincronizadas: a linha do tempo só começa
    // quando o áudio sintetizado está pronto (com um limite de espera).
    LaunchedEffect(Unit) {
        var sound: BootSound.Handle? = null
        try {
            if (soundEnabled) {
                val ready = CompletableDeferred<Unit>()
                sound = BootSound.prepare { ready.complete(Unit) }
                withTimeoutOrNull(1800) { ready.await() }
                sound?.play()
            }
            val start = withFrameNanos { it }
            while (true) {
                val now = withFrameNanos { it }
                val t = (now - start) / 1_000_000_000f
                timeline.floatValue = t
                if (t >= IntroTimeline.END) break
            }
            finish()
        } finally {
            sound?.stop()
        }
    }

    Box(
        modifier = modifier
            .fillMaxSize()
            .background(Color.Black)
            // Para pular é preciso segurar a tela por 3 s: um toque sem querer não faz nada.
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown(requireUnconsumed = false)
                    if (timeline.floatValue < 1.2f) return@awaitEachGesture
                    val start = SystemClock.uptimeMillis()
                    holdStartMs.longValue = start
                    withTimeoutOrNull(SKIP_HOLD_MS) { waitForUpOrCancellation() }
                    holdStartMs.longValue = -1L
                    // Só pula se o dedo ficou na tela pelo tempo todo (soltar antes, ou o
                    // toque ser cancelado, não conta).
                    if (SystemClock.uptimeMillis() - start >= SKIP_HOLD_MS - 30 && !done) finish()
                }
            }
    ) {
        Canvas(Modifier.fillMaxSize()) {
            // Ler a linha do tempo aqui redesenha a cada quadro, inclusive a barra de progresso.
            val tick = timeline.floatValue
            drawIntro(tick, towers, motes)
            val hold = holdStartMs.longValue
            if (hold >= 0L) {
                drawSkipBar((SystemClock.uptimeMillis() - hold) / SKIP_HOLD_MS.toFloat())
            }
        }

        // Ato 1: frase de homenagem, abaixo da fileira de símbolos.
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .padding(horizontal = 48.dp)
                .graphicsLayer {
                    val t = timeline.floatValue
                    translationY = size.height * 0.07f
                    alpha = smooth(IntroTimeline.TAGLINE_IN, IntroTimeline.TAGLINE_IN + 1.0f, t) *
                        (1f - smooth(IntroTimeline.TAGLINE_OUT - 0.8f, IntroTimeline.TAGLINE_OUT, t))
                },
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text(
                "UMA HOMENAGEM AO CONSOLE",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 15.sp,
                    letterSpacing = 6.sp,
                    color = Ps2Colors.Cyan.copy(alpha = 0.8f),
                    textAlign = TextAlign.Center
                )
            )
            Text(
                "QUE FEZ PARTE DA NOSSA INFÂNCIA",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 17.sp,
                    letterSpacing = 3.sp,
                    color = Ps2Colors.TextPrimary,
                    textAlign = TextAlign.Center,
                    shadow = Shadow(Ps2Colors.Cyan.copy(alpha = 0.6f), blurRadius = 24f)
                )
            )
        }

        // Ato 3: wordmark, abaixo da marca formada pelos símbolos.
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .graphicsLayer {
                    val lt = timeline.floatValue - IntroTimeline.LOGO
                    translationY = size.height * 0.20f
                    alpha = smooth(0f, 1.1f, lt)
                    val s = 1.08f - 0.08f * easeOutCubic(lt / 2.2f)
                    scaleX = s
                    scaleY = s
                },
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text(
                "DROIDSX2",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 42.sp,
                    letterSpacing = 10.sp,
                    brush = Brush.verticalGradient(listOf(Color.White, Ps2Colors.Ice, Ps2Colors.Cyan)),
                    shadow = Shadow(Ps2Colors.Cyan.copy(alpha = 0.9f), blurRadius = 40f)
                )
            )
            // Filete de luz que se abre sob o nome.
            Box(
                Modifier
                    .width(220.dp)
                    .height(2.dp)
                    .graphicsLayer {
                        scaleX = easeOutCubic((timeline.floatValue - IntroTimeline.LOGO - 0.4f) / 1.4f)
                        alpha = smooth(0.4f, 1.0f, timeline.floatValue - IntroTimeline.LOGO)
                    }
                    .background(
                        Brush.horizontalGradient(
                            listOf(Color.Transparent, Ps2Colors.Cyan, Ps2Colors.Ice, Ps2Colors.Cyan, Color.Transparent)
                        )
                    )
            )
            Text(
                "EMULADOR DE PLAYSTATION 2",
                modifier = Modifier.graphicsLayer {
                    alpha = smooth(0.7f, 1.8f, timeline.floatValue - IntroTimeline.LOGO)
                },
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 11.sp,
                    letterSpacing = 5.sp,
                    color = Ps2Colors.Cyan.copy(alpha = 0.9f)
                )
            )
            Text(
                "FEITO COM SAUDADE, PARA ANDROID",
                modifier = Modifier.graphicsLayer {
                    alpha = smooth(1.3f, 2.4f, timeline.floatValue - IntroTimeline.LOGO)
                },
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 13.sp,
                    letterSpacing = 4.sp,
                    color = Ps2Colors.TextSecondary
                )
            )
        }

        // Dica para pular: é preciso segurar a tela.
        Text(
            "SEGURE A TELA POR 3 SEGUNDOS PARA PULAR",
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .padding(bottom = 28.dp)
                .graphicsLayer {
                    val t = timeline.floatValue
                    alpha = 0.35f * smooth(1.5f, 2.2f, t) *
                        (1f - smooth(IntroTimeline.FADE_OUT - 0.6f, IntroTimeline.FADE_OUT, t))
                },
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontSize = 11.sp,
                letterSpacing = 4.sp,
                color = Ps2Colors.TextSecondary
            )
        )

        // Fade final para o preto, para a transição para o menu.
        Box(
            Modifier
                .fillMaxSize()
                .graphicsLayer {
                    alpha = smooth(IntroTimeline.FADE_OUT, IntroTimeline.END, timeline.floatValue)
                }
                .background(Color.Black)
        )
    }
}

/** Tempo que o dedo precisa ficar na tela para pular a abertura. */
private const val SKIP_HOLD_MS = 3_000L

/** Barra na base da tela que enche da esquerda para a direita enquanto o usuário segura. */
private fun DrawScope.drawSkipBar(progress: Float) {
    val p = progress.coerceIn(0f, 1f)
    val margin = 24f * density
    val barHeight = 5f * density
    val left = margin
    val width = size.width - margin * 2f
    val top = size.height - 12f * density - barHeight
    val corner = CornerRadius(barHeight / 2f)

    // Trilho.
    drawRoundRect(
        color = Ps2Colors.Ice.copy(alpha = 0.16f),
        topLeft = Offset(left, top),
        size = Size(width, barHeight),
        cornerRadius = corner
    )
    if (p > 0f) {
        val filled = width * p
        // Brilho suave atrás do trecho preenchido.
        drawRoundRect(
            color = Ps2Colors.Cyan.copy(alpha = 0.30f),
            topLeft = Offset(left, top - 3f * density),
            size = Size(filled, barHeight + 6f * density),
            cornerRadius = CornerRadius((barHeight + 6f * density) / 2f)
        )
        drawRoundRect(
            brush = Brush.horizontalGradient(
                listOf(Ps2Colors.Blue, Ps2Colors.Cyan, Ps2Colors.Ice),
                startX = left,
                endX = left + width
            ),
            topLeft = Offset(left, top),
            size = Size(filled, barHeight),
            cornerRadius = corner
        )
    }
}

// ---------------------------------------------------------------------------
// Cena 3D das torres
// ---------------------------------------------------------------------------

private class Tower(
    val x: Float,
    val bottom: Float,
    val z: Float,
    val w: Float,
    val d: Float,
    val h: Float,
    val kind: Int,
    val delay: Float
)

private class Mote(
    val x: Float,
    val y: Float,
    val size: Float,
    val speed: Float,
    val phase: Float
)

private fun buildTowers(): List<Tower> {
    // 2000: o ano em que a geração começou.
    val rnd = Random(2000)
    val list = ArrayList<Tower>()

    // Torres laterais, longe do corredor central por onde a câmera passa.
    repeat(230) {
        val side = if (rnd.nextBoolean()) 1 else -1
        val z = 3f + rnd.nextFloat() * 90f
        list += Tower(
            x = side * (2.9f + rnd.nextFloat() * 13f),
            bottom = -6f + rnd.nextFloat() * 9f,
            z = z,
            w = 0.5f + rnd.nextFloat() * 1.1f,
            d = 0.5f + rnd.nextFloat() * 1.1f,
            h = 1.5f + rnd.nextFloat() * 9f,
            kind = rnd.nextInt(3),
            delay = rnd.nextFloat() * 2.0f + z * 0.02f
        )
    }
    // Lajes baixas e colunas altas no corredor, para dar a sensação de "voar entre elas".
    repeat(70) {
        val below = rnd.nextBoolean()
        val z = 4f + rnd.nextFloat() * 88f
        val h = 2f + rnd.nextFloat() * 5f
        list += Tower(
            x = -2.3f + rnd.nextFloat() * 4.6f,
            bottom = if (below) -2.4f - h else 2.6f + rnd.nextFloat() * 2f,
            z = z,
            w = 0.4f + rnd.nextFloat() * 0.8f,
            d = 0.4f + rnd.nextFloat() * 0.8f,
            h = h,
            kind = rnd.nextInt(3),
            delay = rnd.nextFloat() * 2.0f + z * 0.02f
        )
    }
    // Do mais distante para o mais próximo (algoritmo do pintor).
    list.sortByDescending { it.z }
    return list
}

private fun buildMotes(): List<Mote> {
    val rnd = Random(2002)
    return List(110) {
        Mote(
            x = rnd.nextFloat(),
            y = rnd.nextFloat(),
            size = 0.6f + rnd.nextFloat() * 1.8f,
            speed = 0.01f + rnd.nextFloat() * 0.035f,
            phase = rnd.nextFloat() * (2f * PI.toFloat())
        )
    }
}

private class Camera(
    val x: Float,
    val y: Float,
    val z: Float,
    yaw: Float,
    val focal: Float,
    val cx: Float,
    val cy: Float
) {
    private val cosY = cos(yaw)
    private val sinY = sin(yaw)

    /** Projeta um ponto do mundo na tela; devolve false se estiver atrás da câmera. */
    fun project(wx: Float, wy: Float, wz: Float, out: FloatArray, i: Int): Boolean {
        val dx = wx - x
        val dy = wy - y
        val dz = wz - z
        val rx = dx * cosY - dz * sinY
        val rz = dx * sinY + dz * cosY
        if (rz < 0.4f) return false
        out[i * 3] = cx + focal * rx / rz
        out[i * 3 + 1] = cy - focal * dy / rz
        out[i * 3 + 2] = rz
        return true
    }
}

private val towerColors = arrayOf(Ps2Colors.Cyan, Ps2Colors.Blue, Ps2Colors.Ice)

private fun DrawScope.drawIntro(t: Float, towers: List<Tower>, motes: List<Mote>) {
    if (t < 0f) return
    val w = size.width
    val h = size.height
    val tl = IntroTimeline

    val sceneA = smooth(tl.SCENE, tl.SCENE + 1.4f, t)
    if (sceneA > 0f) {
        // Vazio azul-marinho com brilho no horizonte.
        drawRect(
            brush = Brush.verticalGradient(
                listOf(
                    Ps2Colors.Void.copy(alpha = sceneA),
                    Color(0xFF040C26).copy(alpha = sceneA),
                    Color(0xFF071A52).copy(alpha = sceneA * 0.9f)
                )
            )
        )
        drawCircle(
            brush = Brush.radialGradient(
                listOf(
                    Ps2Colors.Blue.copy(alpha = 0.40f * sceneA),
                    Color.Transparent
                ),
                center = Offset(w / 2f, h * 0.48f),
                radius = max(w, h) * 0.62f
            ),
            radius = max(w, h) * 0.62f,
            center = Offset(w / 2f, h * 0.48f)
        )

        val st = t - tl.SCENE
        val cam = Camera(
            x = sin(st * 0.35f) * 1.3f,
            y = 0.2f + sin(st * 0.5f) * 0.6f,
            z = 2.0f * st + 0.18f * st * st,
            yaw = sin(st * 0.28f) * 0.10f,
            focal = h * 1.05f,
            cx = w / 2f,
            cy = h * 0.48f
        )
        drawTowers(cam, st, towers, sceneA)
        drawMotes(t, motes, sceneA)

        // Vinheta para o texto respirar.
        drawRect(
            brush = Brush.radialGradient(
                listOf(Color.Transparent, Color.Black.copy(alpha = 0.55f * sceneA)),
                center = Offset(w / 2f, h / 2f),
                radius = max(w, h) * 0.75f
            )
        )
    }

    // Os quatro símbolos: acendem, voam e formam a marca.
    drawSymbols(t)

    // Clarão, faixa de luz e escurecimento atrás do wordmark.
    val lt = t - tl.LOGO
    if (lt > 0f) {
        val emblem = Offset(w / 2f, h * 0.33f)
        val dark = smooth(0f, 1.2f, lt) * 0.40f
        drawRect(
            brush = Brush.radialGradient(
                listOf(Color.Black.copy(alpha = dark), Color.Transparent),
                center = Offset(w / 2f, h * 0.68f),
                radius = min(w, h) * 0.75f
            )
        )

        val flash = (1f - lt / 1.1f).coerceIn(0f, 1f).pow(2)
        if (flash > 0f) {
            drawRect(
                brush = Brush.radialGradient(
                    listOf(
                        Ps2Colors.Ice.copy(alpha = 0.60f * flash),
                        Ps2Colors.Cyan.copy(alpha = 0.25f * flash),
                        Color.Transparent
                    ),
                    center = emblem,
                    radius = max(w, h) * 0.6f
                )
            )
        }

        val sweep = easeOutCubic(lt / 1.4f)
        val streak = smooth(0f, 0.2f, lt) * (1f - smooth(1.0f, 2.4f, lt)) * 0.9f
        if (streak > 0f) {
            val half = sweep * w * 0.45f
            val y = h * 0.60f
            drawRect(
                brush = Brush.horizontalGradient(
                    listOf(
                        Color.Transparent,
                        Ps2Colors.Ice.copy(alpha = streak),
                        Color.Transparent
                    ),
                    startX = w / 2f - half,
                    endX = w / 2f + half
                ),
                topLeft = Offset(w / 2f - half, y - 1.5f),
                size = Size(half * 2f, 3f)
            )
        }

        // Feixes de luz que se abrem a partir da marca.
        val beamA = smooth(0f, 0.5f, lt) * (1f - smooth(1.4f, 3.8f, lt))
        if (beamA > 0f) {
            val len = max(w, h)
            val beam = Path()
            val beamBrush = Brush.radialGradient(
                listOf(Ps2Colors.Ice.copy(alpha = 0.34f * beamA), Color.Transparent),
                center = emblem,
                radius = len * 0.75f
            )
            for (k in 0 until 5) {
                val ang = (-90f + (k - 2) * 24f + sin(t * 0.7f + k) * 3f) * (PI.toFloat() / 180f)
                val spread = 0.05f
                beam.reset()
                beam.moveTo(emblem.x, emblem.y)
                beam.lineTo(emblem.x + cos(ang - spread) * len, emblem.y + sin(ang - spread) * len)
                beam.lineTo(emblem.x + cos(ang + spread) * len, emblem.y + sin(ang + spread) * len)
                beam.close()
                drawPath(beam, brush = beamBrush)
            }
        }

        // Faíscas que se espalham quando a marca se forma.
        if (lt < 3f) {
            val fade = (1f - lt / 3f).pow(1.5f)
            val spreadR = easeOutCubic(lt / 3f) * min(w, h) * 0.9f
            for (k in 0 until 48) {
                val ang = k * 2.39996f
                val speed = 0.35f + ((k * 37) % 100) / 100f * 0.9f
                val c = if (k % 2 == 0) symbolOrder[(k / 2) % 4].color else Ps2Colors.Ice
                drawCircle(
                    color = c.copy(alpha = 0.75f * fade),
                    radius = (1f + (k % 3)) * density,
                    center = Offset(
                        emblem.x + cos(ang) * spreadR * speed,
                        emblem.y + sin(ang) * spreadR * speed
                    )
                )
            }
        }
    }

    // Faixas de cinema que se recolhem no começo.
    val bar = h * 0.10f * (1f - smooth(0.2f, 2.4f, t))
    if (bar > 0.5f) {
        drawRect(Color.Black, Offset.Zero, Size(w, bar))
        drawRect(Color.Black, Offset(0f, h - bar), Size(w, bar))
    }
}

// ---------------------------------------------------------------------------
// Símbolos dos botões
// ---------------------------------------------------------------------------

/** Ordem em que aparecem e acendem: quadrado, triângulo, X, círculo. */
private val symbolOrder = listOf(PsSymbol.Square, PsSymbol.Triangle, PsSymbol.Cross, PsSymbol.Circle)

private class SymbolFrame(
    val symbol: PsSymbol,
    val pos: Offset,
    val half: Float,
    val color: Color,
    val glow: Float,
    val rotation: Float,
    val depth: Float
)

/** Instante em que o símbolo [index] pousa na marca. */
private fun arrivalTime(index: Int): Float =
    IntroTimeline.LAUNCH + index * IntroTimeline.LAUNCH_STAGGER + IntroTimeline.FLIGHT

/**
 * Posição do símbolo no voo, com [p] indo de 0 (decolagem) a 1 (pouso).
 * Sai da fileira, entra numa órbita larga em torno da tela e, no final, espirala
 * até o seu lugar no losango da marca.
 */
private fun flightPosition(
    index: Int,
    p: Float,
    rowPos: Offset,
    slot: Offset,
    orbitCenter: Offset,
    rx: Float,
    ry: Float
): Offset {
    val dir = if (index % 2 == 0) 1f else -1f
    val phi = index * (PI.toFloat() / 2f) + 0.5f + dir * 2f * PI.toFloat() * 1.3f * p
    val orbit = Offset(orbitCenter.x + rx * cos(phi), orbitCenter.y + ry * sin(phi))
    val w1 = smooth(0f, 0.28f, p)
    val w3 = smooth(0.70f, 1f, p)
    return lerpOffset(lerpOffset(rowPos, orbit, w1), slot, w3)
}

private fun DrawScope.drawSymbols(t: Float) {
    val tl = IntroTimeline
    val w = size.width
    val h = size.height
    val u = size.minDimension * 0.052f
    val stroke = u * 0.30f
    val rowGap = u * 3.8f
    val rowY = h * 0.30f
    val emblem = Offset(w / 2f, h * 0.33f)
    val r = u * 2.3f
    val orbitCenter = Offset(w / 2f, h * 0.46f)
    val rx = w * 0.40f
    val ry = h * 0.27f

    val frames = ArrayList<SymbolFrame>(4)

    for (i in symbolOrder.indices) {
        val s = symbolOrder[i]
        val light = tl.SYMBOL_LIGHT[i]
        val appear = smooth(light - 0.45f, light - 0.05f, t)
        if (appear <= 0f) continue

        val rowPos = Offset(w / 2f + (i - 1.5f) * rowGap, rowY)
        val slot = emblem + emblemOffset(s, r)
        val launch = tl.LAUNCH + i * tl.LAUNCH_STAGGER
        val p = ((t - launch) / tl.FLIGHT).coerceIn(0f, 1f)
        val dir = if (i % 2 == 0) 1f else -1f

        // Acendimento: a cor entra de uma vez, com um clarão que decai.
        val lit = smooth(light, light + 0.15f, t)
        val burst = if (t >= light) exp(-(t - light) * 3.2f) else 0f
        val breath = 0.5f + 0.5f * sin(t * 2.2f + i)
        var glow = lit * (0.55f + 0.20f * breath) + burst * 1.2f

        // Pulso ao pousar e clarão coletivo quando a marca se forma.
        val arrival = arrivalTime(i)
        if (t >= arrival) glow += exp(-(t - arrival) * 4f) * 0.8f
        if (t >= tl.LOGO) glow += exp(-(t - tl.LOGO) * 2.2f) * 1.2f

        val pos: Offset
        var scale = 1f
        var rotation = 0f
        var depth = 0f

        if (p <= 0f) {
            // Na fileira: flutua levemente e salta quando acende.
            val bob = sin(t * 1.6f + i) * u * 0.12f
            pos = Offset(rowPos.x, rowPos.y + bob)
            scale = 1f + 0.22f * burst
        } else {
            pos = flightPosition(i, p, rowPos, slot, orbitCenter, rx, ry)
            val dirPhi = i * (PI.toFloat() / 2f) + 0.5f + dir * 2f * PI.toFloat() * 1.3f * p
            val w1 = smooth(0f, 0.28f, p)
            val w3 = smooth(0.70f, 1f, p)
            depth = cos(dirPhi) * w1 * (1f - w3)
            scale = 1f + 0.6f * depth
            rotation = dir * 720f * smooth(0f, 1f, p)
            glow += 0.25f * depth

            // Luz colorida que o símbolo lança sobre a cena.
            val lightA = 0.16f * smooth(0f, 0.1f, p) * (1f - smooth(0.9f, 1f, p))
            if (lightA > 0f) {
                drawCircle(
                    brush = Brush.radialGradient(
                        listOf(s.color.copy(alpha = lightA), Color.Transparent),
                        center = pos,
                        radius = u * 9f
                    ),
                    radius = u * 9f,
                    center = pos
                )
            }

            // Rastro de poeira luminosa: posições anteriores da mesma trajetória.
            val trailFade = smooth(0f, 0.1f, p) * (1f - smooth(0.92f, 1f, p))
            for (k in 1..14) {
                val pk = p - k * 0.011f
                if (pk <= 0f) break
                val q = flightPosition(i, pk, rowPos, slot, orbitCenter, rx, ry)
                val f = 1f - k / 15f
                drawCircle(
                    color = s.color.copy(alpha = 0.32f * f * trailFade),
                    radius = u * 0.42f * f * scale,
                    center = q
                )
            }
        }

        val dim = Color.White.copy(alpha = 0.55f)
        val base = lerpColor(dim, s.color, lit)
        frames += SymbolFrame(
            symbol = s,
            pos = pos,
            half = u * scale,
            color = base.copy(alpha = base.alpha * appear),
            glow = glow * appear,
            rotation = rotation,
            depth = depth
        )
    }

    // Os mais distantes primeiro, para que os que passam perto cubram os de trás.
    frames.sortBy { it.depth }
    for (f in frames) {
        drawPsSymbol(
            symbol = f.symbol,
            center = f.pos,
            half = f.half,
            color = f.color,
            strokeWidth = stroke * (f.half / u),
            glow = f.glow,
            rotationDegrees = f.rotation
        )
    }

    // Marca formada: anel tracejado girando e onda de choque.
    val lt = t - tl.LOGO
    if (lt > 0f) {
        val ringA = smooth(0f, 1.0f, lt)
        val ringR = r * 1.95f
        drawCircle(
            color = Ps2Colors.Cyan.copy(alpha = 0.50f * ringA),
            radius = ringR,
            center = emblem,
            style = Stroke(
                width = 1.4f * density,
                pathEffect = PathEffect.dashPathEffect(
                    floatArrayOf(6f * density, 10f * density),
                    t * 30f * density
                )
            )
        )
        drawCircle(
            color = Ps2Colors.Ice.copy(alpha = 0.18f * ringA),
            radius = ringR * 1.18f,
            center = emblem,
            style = Stroke(width = 1f * density)
        )
        if (lt in 0f..1.6f) {
            drawCircle(
                color = Ps2Colors.Ice.copy(alpha = 0.6f * (1f - lt / 1.6f)),
                radius = easeOutCubic(lt / 1.6f) * w * 0.5f,
                center = emblem,
                style = Stroke(width = 2f * density)
            )
        }
    }
}

private fun DrawScope.drawTowers(cam: Camera, st: Float, towers: List<Tower>, sceneA: Float) {
    val pts = FloatArray(8 * 3)
    val path = Path()
    val edgeWidth = 1.2f * density

    for (tw in towers) {
        if (tw.z - cam.z < 0.9f) continue
        val grow = easeOutCubic((st - tw.delay) / 2.2f)
        if (grow <= 0.01f) continue

        val x0 = tw.x - tw.w / 2f
        val x1 = tw.x + tw.w / 2f
        val y0 = tw.bottom
        val y1 = tw.bottom + tw.h * grow
        val z0 = tw.z
        val z1 = tw.z + tw.d

        val dist = tw.z - cam.z
        if (dist > 58f) continue
        val fogged = (1f - dist / 58f).coerceIn(0f, 1f).pow(1.4f)
        val nearFade = smooth(0.9f, 3.5f, dist)
        val fade = fogged * nearFade * sceneA
        if (fade < 0.015f) continue

        var ok = true
        for (c in 0 until 8) {
            val px = if (c and 1 != 0) x1 else x0
            val py = if (c and 2 != 0) y1 else y0
            val pz = if (c and 4 != 0) z1 else z0
            if (!cam.project(px, py, pz, pts, c)) {
                ok = false
                break
            }
        }
        if (!ok) continue

        val color = towerColors[tw.kind]
        val edge = color.copy(alpha = 0.55f * fade)

        fun face(a: Int, b: Int, c: Int, d: Int, fillAlpha: Float) {
            path.reset()
            path.moveTo(pts[a * 3], pts[a * 3 + 1])
            path.lineTo(pts[b * 3], pts[b * 3 + 1])
            path.lineTo(pts[c * 3], pts[c * 3 + 1])
            path.lineTo(pts[d * 3], pts[d * 3 + 1])
            path.close()
            drawPath(path, color.copy(alpha = fillAlpha * fade))
            drawPath(path, edge, style = Stroke(width = edgeWidth))
        }

        // Índice do canto: bit0 = x1, bit1 = y1, bit2 = z1.
        if (cam.x > x1) face(1, 5, 7, 3, 0.15f) else if (cam.x < x0) face(0, 4, 6, 2, 0.15f)
        if (cam.y > y1) face(2, 3, 7, 6, 0.30f) else if (cam.y < y0) face(0, 1, 5, 4, 0.22f)
        face(0, 1, 3, 2, 0.09f) // face frontal
    }
}

private fun DrawScope.drawMotes(t: Float, motes: List<Mote>, sceneA: Float) {
    val w = size.width
    val h = size.height
    for (m in motes) {
        val py = ((m.y - t * m.speed) % 1f + 1f) % 1f
        val px = m.x + sin(t * 0.3f + m.phase) * 0.012f
        val twinkle = 0.5f + 0.5f * sin(t * 1.7f + m.phase * 3f)
        drawCircle(
            color = Ps2Colors.Ice.copy(alpha = (0.10f + 0.55f * twinkle) * sceneA),
            radius = m.size * density,
            center = Offset(px * w, py * h)
        )
    }
}

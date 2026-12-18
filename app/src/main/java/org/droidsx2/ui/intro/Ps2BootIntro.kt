package org.droidsx2.ui.intro

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.withTimeoutOrNull
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin
import kotlin.random.Random

/**
 * Abertura de primeira execução: uma homenagem ao console que marcou uma
 * geração. Uma faísca azul no escuro, uma frase de saudade, uma travessia por
 * torres translúcidas flutuando no vazio e, por fim, o wordmark com clarão.
 *
 * Toque na tela (depois do primeiro segundo) para pular.
 */
@Composable
fun Ps2BootIntro(
    soundEnabled: Boolean,
    onFinished: () -> Unit,
    modifier: Modifier = Modifier
) {
    val currentOnFinished by rememberUpdatedState(onFinished)
    val timeline = remember { mutableFloatStateOf(-1f) }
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
            val start = androidx.compose.runtime.withFrameNanos { it }
            while (true) {
                val now = androidx.compose.runtime.withFrameNanos { it }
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
            .pointerInput(Unit) {
                detectTapGestures { if (timeline.floatValue > 1.2f) finish() }
            }
    ) {
        Canvas(Modifier.fillMaxSize()) {
            drawIntro(timeline.floatValue, towers, motes)
        }

        // Frase de homenagem.
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .padding(horizontal = 48.dp)
                .graphicsLayer {
                    val t = timeline.floatValue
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

        // Wordmark.
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .graphicsLayer {
                    val lt = timeline.floatValue - IntroTimeline.LOGO
                    alpha = smooth(0f, 1.1f, lt)
                    val s = 1.08f - 0.08f * easeOutCubic(lt / 2.2f)
                    scaleX = s
                    scaleY = s
                },
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(14.dp)
        ) {
            Text(
                "DROIDSX2",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 46.sp,
                    letterSpacing = 10.sp,
                    color = Ps2Colors.TextPrimary,
                    shadow = Shadow(Ps2Colors.Cyan.copy(alpha = 0.9f), blurRadius = 40f)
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

        // Dica para pular.
        Text(
            "TOQUE PARA PULAR",
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .padding(bottom = 18.dp)
                .graphicsLayer {
                    val t = timeline.floatValue
                    alpha = 0.35f * smooth(1.5f, 2.2f, t) * (1f - smooth(8.5f, 9.2f, t))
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

    // Faísca inicial.
    val spark = smooth(tl.SPARK, tl.SPARK + 0.6f, t) * (1f - smooth(tl.SCENE - 0.2f, tl.SCENE + 0.6f, t))
    if (spark > 0f) {
        val r = size.minDimension * (0.05f + 0.07f * spark)
        drawCircle(
            brush = Brush.radialGradient(
                listOf(
                    Ps2Colors.Ice.copy(alpha = 0.95f * spark),
                    Ps2Colors.Cyan.copy(alpha = 0.28f * spark),
                    Color.Transparent
                ),
                center = Offset(w / 2f, h / 2f),
                radius = r
            ),
            radius = r,
            center = Offset(w / 2f, h / 2f)
        )
    }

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

    // Clarão, faixa de luz e escurecimento atrás do logotipo.
    val lt = t - tl.LOGO
    if (lt > 0f) {
        val dark = smooth(0f, 1.2f, lt) * 0.40f
        drawRect(
            brush = Brush.radialGradient(
                listOf(Color.Black.copy(alpha = dark), Color.Transparent),
                center = Offset(w / 2f, h / 2f),
                radius = min(w, h) * 0.9f
            )
        )

        val flash = (1f - lt / 1.1f).coerceIn(0f, 1f).pow(2)
        if (flash > 0f) {
            drawRect(
                brush = Brush.radialGradient(
                    listOf(
                        Ps2Colors.Ice.copy(alpha = 0.80f * flash),
                        Ps2Colors.Cyan.copy(alpha = 0.30f * flash),
                        Color.Transparent
                    ),
                    center = Offset(w / 2f, h / 2f),
                    radius = max(w, h) * 0.6f
                )
            )
        }

        val sweep = easeOutCubic(lt / 1.4f)
        val streak = smooth(0f, 0.2f, lt) * (1f - smooth(1.0f, 2.4f, lt)) * 0.9f
        if (streak > 0f) {
            val half = sweep * w * 0.45f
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
                topLeft = Offset(w / 2f - half, h / 2f - 1.5f),
                size = Size(half * 2f, 3f)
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

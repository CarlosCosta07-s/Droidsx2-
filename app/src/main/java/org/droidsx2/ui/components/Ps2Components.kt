package org.droidsx2.ui.components

import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import kotlin.math.PI
import kotlin.math.max
import kotlin.math.sin
import kotlin.random.Random

private class Silhouette(val x: Float, val w: Float, val h: Float, val phase: Float)
private class Dust(val x: Float, val y: Float, val r: Float, val speed: Float)

/**
 * Fundo do menu: o mesmo vazio azul do boot, com torres translúcidas ao fundo
 * e poeira de luz subindo devagar. A cor de destaque muda com o item em foco,
 * como no menu do PS5.
 */
@Composable
fun Ps2Backdrop(
    accent: Color,
    modifier: Modifier = Modifier,
    content: @Composable BoxScope.() -> Unit
) {
    val accentState = animateColorAsState(accent, tween(700), label = "accent")
    val phase = rememberInfiniteTransition(label = "backdrop").animateFloat(
        initialValue = 0f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(60_000, easing = LinearEasing), RepeatMode.Restart),
        label = "phase"
    )
    val silhouettes = remember {
        val r = Random(2000)
        List(16) {
            Silhouette(
                x = it / 16f + r.nextFloat() * 0.03f,
                w = 0.025f + r.nextFloat() * 0.04f,
                h = 0.15f + r.nextFloat() * 0.5f,
                phase = r.nextFloat() * (2f * PI.toFloat())
            )
        }
    }
    val dust = remember {
        val r = Random(2002)
        List(45) { Dust(r.nextFloat(), r.nextFloat(), 0.6f + r.nextFloat() * 1.4f, 0.4f + r.nextFloat()) }
    }

    Box(modifier.fillMaxSize().background(Ps2Colors.Void)) {
        Canvas(Modifier.fillMaxSize()) {
            drawBackdrop(accentState.value, phase.value, silhouettes, dust)
        }
        content()
    }
}

private fun DrawScope.drawBackdrop(
    accent: Color,
    phase: Float,
    silhouettes: List<Silhouette>,
    dust: List<Dust>
) {
    val w = size.width
    val h = size.height
    val twoPi = 2f * PI.toFloat()

    drawRect(
        Brush.verticalGradient(
            listOf(Ps2Colors.Void, Color(0xFF050E2C), Color(0xFF07163F))
        )
    )
    drawCircle(
        brush = Brush.radialGradient(
            listOf(accent.copy(alpha = 0.34f), Color.Transparent),
            center = Offset(w * 0.78f, h * 0.18f),
            radius = max(w, h) * 0.65f
        ),
        radius = max(w, h) * 0.65f,
        center = Offset(w * 0.78f, h * 0.18f)
    )
    drawCircle(
        brush = Brush.radialGradient(
            listOf(Ps2Colors.Blue.copy(alpha = 0.20f), Color.Transparent),
            center = Offset(w * 0.1f, h * 0.95f),
            radius = max(w, h) * 0.55f
        ),
        radius = max(w, h) * 0.55f,
        center = Offset(w * 0.1f, h * 0.95f)
    )

    for (s in silhouettes) {
        val bob = sin(phase * twoPi * 3f + s.phase) * 6f * density
        val bw = s.w * w
        val bh = s.h * h
        val left = s.x * w
        val top = h - bh + bob
        drawRect(
            brush = Brush.verticalGradient(
                listOf(accent.copy(alpha = 0.13f), Color.Transparent),
                startY = top,
                endY = h
            ),
            topLeft = Offset(left, top),
            size = Size(bw, bh)
        )
        drawRect(
            color = Ps2Colors.Cyan.copy(alpha = 0.18f),
            topLeft = Offset(left, top),
            size = Size(bw, 1.2f * density)
        )
    }

    for (d in dust) {
        val py = ((d.y - phase * d.speed * 4f) % 1f + 1f) % 1f
        val tw = 0.5f + 0.5f * sin(phase * twoPi * 20f * d.speed + d.x * 9f)
        drawCircle(
            color = Ps2Colors.Ice.copy(alpha = 0.05f + 0.22f * tw),
            radius = d.r * density,
            center = Offset(d.x * w, py * h)
        )
    }
}

/** Botão em pílula, no estilo do PS5: branco-gelo quando ativo, vidro quando não. */
@Composable
fun Ps2PillButton(
    label: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    primary: Boolean = true,
    height: Dp = 42.dp,
    icon: PsSymbol? = null
) {
    val shape = RoundedCornerShape(50)
    val bg = when {
        !enabled -> Ps2Colors.Glass
        primary -> Ps2Colors.Ice
        else -> Ps2Colors.GlassStrong
    }
    val fg = when {
        !enabled -> Ps2Colors.TextMuted
        primary -> Ps2Colors.Void
        else -> Ps2Colors.TextPrimary
    }
    Box(
        modifier = modifier
            .height(height)
            .clip(shape)
            .background(bg)
            .border(1.dp, if (primary && enabled) Color.Transparent else Ps2Colors.GlassBorder, shape)
            .clickable(enabled = enabled, onClick = onClick)
            .padding(horizontal = 22.dp),
        contentAlignment = Alignment.Center
    ) {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            if (icon != null && enabled) PsSymbolIcon(symbol = icon, size = 18.dp)
            Text(
                label,
                maxLines = 1,
                softWrap = false,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 11.sp,
                    letterSpacing = 2.sp,
                    color = fg
                )
            )
        }
    }
}

/** Botão redondo de vidro (ex.: opções do jogo). */
@Composable
fun Ps2RoundButton(
    glyph: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    size: Dp = 42.dp
) {
    Box(
        modifier = modifier
            .size(size)
            .clip(CircleShape)
            .background(Ps2Colors.GlassStrong)
            .border(1.dp, Ps2Colors.GlassBorder, CircleShape)
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(
            glyph,
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontSize = 20.sp,
                color = Ps2Colors.TextPrimary
            )
        )
    }
}

/** Pequena etiqueta de estado (BIOS, motor...). */
@Composable
fun Ps2Chip(text: String, color: Color, modifier: Modifier = Modifier) {
    val shape = RoundedCornerShape(50)
    Row(
        modifier = modifier
            .clip(shape)
            .background(Ps2Colors.Glass)
            .border(1.dp, Ps2Colors.GlassBorder, shape)
            .padding(horizontal = 10.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(7.dp)
    ) {
        Box(Modifier.size(7.dp).clip(CircleShape).background(color))
        Text(
            text,
            maxLines = 1,
            softWrap = false,
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontSize = 11.sp,
                letterSpacing = 1.2.sp,
                color = Ps2Colors.TextPrimary
            )
        )
    }
}

package org.droidsx2.ui.home

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.droidsx2.ui.components.PsSymbol
import org.droidsx2.ui.components.drawPsSymbol
import org.droidsx2.ui.components.emblemOffset
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts

enum class CoverKind { Game, Bios, Add }

private fun hueFor(seed: String): Float = ((seed.hashCode() and 0x7fffffff) % 360).toFloat()

/** Cor de destaque derivada do título (estável entre execuções). */
fun accentFor(seed: String): Color = Color.hsv(hueFor(seed), 0.70f, 0.95f)

private fun accentOf(kind: CoverKind, title: String): Color = when (kind) {
    CoverKind.Game -> accentFor(title)
    CoverKind.Bios -> Ps2Colors.Cyan
    CoverKind.Add -> Ps2Colors.Ice
}

private fun deepOf(kind: CoverKind, title: String): Color =
    Color.hsv(if (kind == CoverKind.Game) hueFor(title) else 220f, 0.85f, 0.22f)

/**
 * Arte procedural, independente de tamanho: como o app não baixa capas, cada
 * título ganha a sua — gradiente, torres e um disco — gerada a partir do nome.
 * O item "Menu do sistema" mostra a marca dos quatro símbolos.
 */
private fun DrawScope.drawCoverArt(
    kind: CoverKind,
    accent: Color,
    deep: Color,
    bottomShade: Boolean,
    focusX: Float = 0.5f,
    focusY: Float = 0.42f
) {
    val w = size.width
    val h = size.height
    val unit = size.minDimension

    drawRect(
        Brush.linearGradient(
            listOf(accent.copy(alpha = 0.85f), deep, Ps2Colors.Void),
            start = Offset(0f, 0f),
            end = Offset(w, h)
        )
    )

    when (kind) {
        CoverKind.Add -> {
            drawRoundRect(
                color = Ps2Colors.Ice.copy(alpha = 0.55f),
                topLeft = Offset(unit * 0.07f, unit * 0.07f),
                size = Size(w - unit * 0.14f, h - unit * 0.14f),
                cornerRadius = CornerRadius(unit * 0.07f),
                style = Stroke(
                    width = 2f * density,
                    pathEffect = PathEffect.dashPathEffect(floatArrayOf(10f * density, 8f * density))
                )
            )
            val c = Offset(w * focusX, h * focusY)
            val arm = unit * 0.13f
            drawLine(Ps2Colors.Ice, Offset(c.x - arm, c.y), Offset(c.x + arm, c.y), 3f * density)
            drawLine(Ps2Colors.Ice, Offset(c.x, c.y - arm), Offset(c.x, c.y + arm), 3f * density)
        }

        CoverKind.Bios -> {
            // A marca do app: os quatro símbolos no losango dos botões.
            val c = Offset(w * focusX, h * focusY)
            val r = unit * 0.20f
            PsSymbol.entries.forEach { s ->
                drawPsSymbol(
                    symbol = s,
                    center = c + emblemOffset(s, r),
                    half = unit * 0.075f,
                    color = s.color,
                    strokeWidth = unit * 0.032f,
                    glow = 0.45f
                )
            }
        }

        CoverKind.Game -> {
            // Torres translúcidas ao fundo da capa.
            for (i in 0..8) {
                val bw = w * 0.055f
                val bh = h * (0.22f + ((i * 37) % 50) / 100f)
                val x = w * (0.06f + 0.105f * i)
                drawRect(Color.White.copy(alpha = 0.08f), Offset(x, h - bh), Size(bw, bh))
                drawRect(
                    Color.White.copy(alpha = 0.25f),
                    Offset(x, h - bh),
                    Size(bw, 1.2f * density)
                )
            }
            // Disco no canto superior direito.
            val disc = Offset(w * 0.80f, h * 0.26f)
            drawCircle(Color.White.copy(alpha = 0.22f), unit * 0.13f, disc, style = Stroke(1.5f * density))
            drawCircle(Color.White.copy(alpha = 0.12f), unit * 0.05f, disc)
        }
    }

    if (bottomShade && kind != CoverKind.Add) {
        drawRect(
            Brush.verticalGradient(
                listOf(Color.Transparent, Color.Black.copy(alpha = 0.72f)),
                startY = h * 0.45f,
                endY = h
            )
        )
    }
}

@Composable
fun GameCover(
    kind: CoverKind,
    title: String,
    tag: String,
    size: Dp,
    modifier: Modifier = Modifier,
    showLabels: Boolean = true,
    corner: Dp = 14.dp
) {
    val shape = RoundedCornerShape(corner)
    val accent = accentOf(kind, title)
    val deep = deepOf(kind, title)

    Box(modifier.size(size).clip(shape)) {
        Canvas(Modifier.fillMaxSize()) { drawCoverArt(kind, accent, deep, bottomShade = true) }

        if (showLabels) Text(
            tag,
            modifier = Modifier.align(Alignment.TopStart).padding(10.dp),
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 8.sp,
                letterSpacing = 2.sp,
                color = Color.White.copy(alpha = 0.85f)
            )
        )
        if (showLabels) Text(
            title,
            modifier = Modifier.align(Alignment.BottomStart).padding(10.dp),
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontWeight = FontWeight.SemiBold,
                fontSize = 13.sp,
                lineHeight = 15.sp,
                color = Ps2Colors.TextPrimary
            )
        )
    }
}

/**
 * Arte de fundo em tela cheia do item em foco, como a "key art" dos menus do
 * PS5: a arte ocupa a tela inteira e escurecimentos à esquerda, embaixo e no
 * topo garantem a leitura do texto e dos controles por cima dela.
 */
@Composable
fun KeyArt(
    kind: CoverKind,
    title: String,
    modifier: Modifier = Modifier
) {
    val accent = accentOf(kind, title)
    val deep = deepOf(kind, title)
    Canvas(modifier.fillMaxSize()) {
        drawCoverArt(kind, accent, deep, bottomShade = false, focusX = 0.74f, focusY = 0.40f)
        // Escurece a esquerda (onde fica o texto).
        drawRect(
            Brush.horizontalGradient(
                listOf(Color.Black.copy(alpha = 0.88f), Color.Black.copy(alpha = 0.45f), Color.Transparent),
                startX = 0f,
                endX = size.width * 0.78f
            )
        )
        // Escurece embaixo (fileira de capas e atalhos) e um pouco no topo.
        drawRect(
            Brush.verticalGradient(
                listOf(Color.Transparent, Color.Black.copy(alpha = 0.85f)),
                startY = size.height * 0.45f,
                endY = size.height
            )
        )
        drawRect(
            Brush.verticalGradient(
                listOf(Color.Black.copy(alpha = 0.55f), Color.Transparent),
                startY = 0f,
                endY = size.height * 0.28f
            )
        )
    }
}

package org.droidsx2.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.unit.Dp

/**
 * Os quatro símbolos clássicos dos botões, desenhados como geometria simples
 * (contornos) e usados na abertura, na marca do menu e na barra de atalhos.
 */
enum class PsSymbol(val color: Color) {
    Square(Color(0xFFFF7BC8)),
    Triangle(Color(0xFF3CE0A8)),
    Cross(Color(0xFF6B8CFF)),
    Circle(Color(0xFFFF5A5F))
}

/**
 * Posição de cada símbolo na marca do app: o mesmo losango dos botões de ação
 * (triângulo no alto, círculo à direita, X embaixo, quadrado à esquerda).
 */
fun emblemOffset(symbol: PsSymbol, r: Float): Offset = when (symbol) {
    PsSymbol.Triangle -> Offset(0f, -r)
    PsSymbol.Square -> Offset(-r, 0f)
    PsSymbol.Circle -> Offset(r, 0f)
    PsSymbol.Cross -> Offset(0f, r)
}

/**
 * Desenha um símbolo centrado em [center]. [half] é a meia-largura; [glow] vai
 * de 0 (apagado) até ~1 (aceso) e pode passar de 1 para um clarão momentâneo.
 */
fun DrawScope.drawPsSymbol(
    symbol: PsSymbol,
    center: Offset,
    half: Float,
    color: Color,
    strokeWidth: Float,
    glow: Float = 0f,
    rotationDegrees: Float = 0f
) {
    rotate(rotationDegrees, pivot = center) {
        if (glow > 0f) {
            val haloRadius = half * 3.4f
            drawCircle(
                brush = Brush.radialGradient(
                    listOf(color.copy(alpha = (0.50f * glow).coerceAtMost(0.9f)), Color.Transparent),
                    center = center,
                    radius = haloRadius
                ),
                radius = haloRadius,
                center = center
            )
            for (k in 3 downTo 1) {
                outline(
                    symbol,
                    center,
                    half,
                    color.copy(alpha = (0.10f * glow).coerceAtMost(0.4f)),
                    strokeWidth + k * half * 0.30f
                )
            }
        }
        outline(symbol, center, half, color, strokeWidth)
    }
}

private fun DrawScope.outline(
    symbol: PsSymbol,
    center: Offset,
    half: Float,
    color: Color,
    strokeWidth: Float
) {
    val style = Stroke(width = strokeWidth, cap = StrokeCap.Round, join = StrokeJoin.Round)
    when (symbol) {
        PsSymbol.Circle -> drawCircle(color, radius = half, center = center, style = style)

        PsSymbol.Square -> {
            val side = half * 1.84f
            drawRoundRect(
                color = color,
                topLeft = Offset(center.x - side / 2f, center.y - side / 2f),
                size = Size(side, side),
                cornerRadius = CornerRadius(half * 0.18f),
                style = style
            )
        }

        PsSymbol.Triangle -> {
            val path = Path().apply {
                moveTo(center.x, center.y - half)
                lineTo(center.x + half * 0.95f, center.y + half * 0.72f)
                lineTo(center.x - half * 0.95f, center.y + half * 0.72f)
                close()
            }
            drawPath(path, color, style = style)
        }

        PsSymbol.Cross -> {
            val a = half * 0.85f
            drawLine(
                color,
                Offset(center.x - a, center.y - a),
                Offset(center.x + a, center.y + a),
                strokeWidth,
                StrokeCap.Round
            )
            drawLine(
                color,
                Offset(center.x + a, center.y - a),
                Offset(center.x - a, center.y + a),
                strokeWidth,
                StrokeCap.Round
            )
        }
    }
}

/** Ícone pequeno de um símbolo (barra de atalhos, etiquetas). */
@Composable
fun PsSymbolIcon(
    symbol: PsSymbol,
    size: Dp,
    modifier: Modifier = Modifier,
    lit: Boolean = true
) {
    Canvas(modifier.size(size)) {
        val side = this.size.minDimension
        drawPsSymbol(
            symbol = symbol,
            center = Offset(this.size.width / 2f, this.size.height / 2f),
            half = side * 0.36f,
            color = if (lit) symbol.color else Color.White.copy(alpha = 0.35f),
            strokeWidth = side * 0.11f,
            glow = if (lit) 0.35f else 0f
        )
    }
}

/** Marca do Droidsx2: os quatro símbolos no losango dos botões de ação. */
@Composable
fun PsEmblem(size: Dp, modifier: Modifier = Modifier) {
    Canvas(modifier.size(size)) {
        val side = this.size.minDimension
        val c = Offset(this.size.width / 2f, this.size.height / 2f)
        val r = side * 0.31f
        val half = side * 0.115f
        PsSymbol.entries.forEach { s ->
            drawPsSymbol(
                symbol = s,
                center = c + emblemOffset(s, r),
                half = half,
                color = s.color,
                strokeWidth = side * 0.05f,
                glow = 0.25f
            )
        }
    }
}

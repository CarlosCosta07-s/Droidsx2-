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
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts

enum class CoverKind { Game, Bios, Add }

/** Cor de destaque derivada do título (estável entre execuções). */
private fun hueFor(seed: String): Float = ((seed.hashCode() and 0x7fffffff) % 360).toFloat()

fun accentFor(seed: String): Color = Color.hsv(hueFor(seed), 0.70f, 0.95f)

/**
 * Capa procedural: como o app não baixa arte de jogos, cada título ganha uma
 * capa própria — gradiente, torres e um disco — gerada a partir do nome.
 */
@Composable
fun GameCover(
    kind: CoverKind,
    title: String,
    tag: String,
    size: Dp,
    modifier: Modifier = Modifier
) {
    val shape = RoundedCornerShape(14.dp)
    val accent = when (kind) {
        CoverKind.Game -> accentFor(title)
        CoverKind.Bios -> Ps2Colors.Cyan
        CoverKind.Add -> Ps2Colors.Ice
    }
    val deep = Color.hsv(if (kind == CoverKind.Game) hueFor(title) else 220f, 0.85f, 0.22f)

    Box(modifier.size(size).clip(shape)) {
        Canvas(Modifier.fillMaxSize()) {
            val w = this.size.width
            val h = this.size.height

            drawRect(
                Brush.linearGradient(
                    listOf(accent.copy(alpha = 0.85f), deep, Ps2Colors.Void),
                    start = Offset(0f, 0f),
                    end = Offset(w, h)
                )
            )

            if (kind == CoverKind.Add) {
                val stroke = Stroke(
                    width = 2f * density,
                    pathEffect = PathEffect.dashPathEffect(floatArrayOf(10f * density, 8f * density))
                )
                drawRoundRect(
                    color = Ps2Colors.Ice.copy(alpha = 0.55f),
                    topLeft = Offset(10f * density, 10f * density),
                    size = Size(w - 20f * density, h - 20f * density),
                    cornerRadius = CornerRadius(10f * density),
                    style = stroke
                )
                val c = Offset(w / 2f, h * 0.42f)
                val arm = w * 0.13f
                drawLine(Ps2Colors.Ice, Offset(c.x - arm, c.y), Offset(c.x + arm, c.y), 3f * density)
                drawLine(Ps2Colors.Ice, Offset(c.x, c.y - arm), Offset(c.x, c.y + arm), 3f * density)
                return@Canvas
            }

            // Torres translúcidas ao fundo da capa.
            for (i in 0..6) {
                val bw = w * 0.07f
                val bh = h * (0.25f + ((i * 37) % 50) / 100f)
                val x = w * (0.08f + 0.13f * i)
                drawRect(
                    Color.White.copy(alpha = 0.08f),
                    topLeft = Offset(x, h - bh),
                    size = Size(bw, bh)
                )
                drawRect(
                    Color.White.copy(alpha = 0.25f),
                    topLeft = Offset(x, h - bh),
                    size = Size(bw, 1.2f * density)
                )
            }

            // Disco no canto superior direito.
            val disc = Offset(w * 0.76f, h * 0.24f)
            drawCircle(Color.White.copy(alpha = 0.22f), w * 0.13f, disc, style = Stroke(1.5f * density))
            drawCircle(Color.White.copy(alpha = 0.12f), w * 0.05f, disc)

            // Escurece a base para o título ficar legível.
            drawRect(
                Brush.verticalGradient(
                    listOf(Color.Transparent, Color.Black.copy(alpha = 0.72f)),
                    startY = h * 0.45f,
                    endY = h
                )
            )
        }

        Text(
            tag,
            modifier = Modifier.align(Alignment.TopStart).padding(10.dp),
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 8.sp,
                letterSpacing = 2.sp,
                color = Color.White.copy(alpha = 0.85f)
            )
        )
        Text(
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

package org.droidsx2.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp
import org.droidsx2.R

/**
 * Paleta inspirada no PlayStation 2: o vazio azul-marinho do boot, as torres
 * translúcidas em ciano/azul e o branco-gelo do wordmark.
 */
object Ps2Colors {
    val Void = Color(0xFF02040C)
    val Deep = Color(0xFF050B1F)
    val Navy = Color(0xFF0A1A4A)
    val Blue = Color(0xFF2F63FF)
    val Cyan = Color(0xFF6FD3FF)
    val Ice = Color(0xFFD6ECFF)

    val Glass = Color(0x14FFFFFF)
    val GlassStrong = Color(0x2EFFFFFF)
    val GlassBorder = Color(0x24BFE4FF)

    val TextPrimary = Color(0xFFF2F7FF)
    val TextSecondary = Color(0xFF9FB3D9)
    val TextMuted = Color(0xFF6C7FA8)

    val Ok = Color(0xFF6BFFB0)
    val Danger = Color(0xFFFF6B7A)
}

/**
 * Michroma (larga, geométrica, no espírito do logotipo do console) para títulos
 * e Rajdhani (técnica e legível) para o corpo da interface. Ambas licenciadas
 * sob a SIL Open Font License; os textos das licenças ficam em docs/licenses.
 *
 * As fontes proprietárias originais da Sony não são distribuídas aqui.
 */
object Ps2Fonts {
    val Display = FontFamily(Font(R.font.michroma_regular, FontWeight.Normal))
    val Ui = FontFamily(
        Font(R.font.rajdhani_medium, FontWeight.Medium),
        Font(R.font.rajdhani_semibold, FontWeight.SemiBold)
    )
}

private val Ps2Typography = Typography(
    displayLarge = TextStyle(
        fontFamily = Ps2Fonts.Display,
        fontSize = 46.sp,
        letterSpacing = 8.sp
    ),
    headlineLarge = TextStyle(
        fontFamily = Ps2Fonts.Display,
        fontSize = 26.sp,
        letterSpacing = 2.sp
    ),
    headlineMedium = TextStyle(
        fontFamily = Ps2Fonts.Display,
        fontSize = 20.sp,
        letterSpacing = 1.5.sp
    ),
    titleLarge = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.SemiBold,
        fontSize = 22.sp,
        letterSpacing = 0.5.sp
    ),
    titleMedium = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.SemiBold,
        fontSize = 17.sp,
        letterSpacing = 0.4.sp
    ),
    bodyLarge = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.Medium,
        fontSize = 16.sp,
        letterSpacing = 0.3.sp
    ),
    bodyMedium = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.Medium,
        fontSize = 14.sp,
        letterSpacing = 0.3.sp
    ),
    bodySmall = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.Medium,
        fontSize = 12.sp,
        letterSpacing = 0.3.sp
    ),
    labelLarge = TextStyle(
        fontFamily = Ps2Fonts.Display,
        fontSize = 12.sp,
        letterSpacing = 2.sp
    ),
    labelMedium = TextStyle(
        fontFamily = Ps2Fonts.Ui,
        fontWeight = FontWeight.SemiBold,
        fontSize = 13.sp,
        letterSpacing = 1.2.sp
    ),
    labelSmall = TextStyle(
        fontFamily = Ps2Fonts.Display,
        fontSize = 9.sp,
        letterSpacing = 2.sp
    )
)

@Composable
fun Ps2Theme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = darkColorScheme(
            primary = Ps2Colors.Cyan,
            onPrimary = Ps2Colors.Void,
            secondary = Ps2Colors.Blue,
            background = Ps2Colors.Void,
            onBackground = Ps2Colors.TextPrimary,
            surface = Ps2Colors.Deep,
            onSurface = Ps2Colors.TextPrimary,
            surfaceVariant = Ps2Colors.Navy,
            onSurfaceVariant = Ps2Colors.TextSecondary,
            error = Ps2Colors.Danger
        ),
        typography = Ps2Typography,
        content = content
    )
}

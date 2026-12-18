package org.droidsx2.ui.home

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import java.io.File

/** Ajustes em cartões de vidro, lembrando as listas do menu do PS5. */
@Composable
fun SettingsScreen(
    biosFile: File?,
    engineStatus: String,
    sessionStatus: String,
    introSoundEnabled: Boolean,
    onToggleIntroSound: (Boolean) -> Unit,
    onReplayIntro: () -> Unit,
    onImportBios: () -> Unit
) {
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = androidx.compose.foundation.layout.PaddingValues(
            horizontal = 32.dp,
            vertical = 8.dp
        ),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        item { SectionLabel("SISTEMA") }
        item {
            SettingCard(
                title = "BIOS do PlayStation 2",
                value = biosFile?.name ?: "Nenhuma BIOS importada",
                valueColor = if (biosFile != null) Ps2Colors.Ok else Ps2Colors.Danger
            ) {
                Ps2PillButton(
                    label = if (biosFile == null) "IMPORTAR" else "TROCAR",
                    onClick = onImportBios,
                    primary = biosFile == null
                )
            }
        }
        item {
            SettingCard(title = "Núcleo de emulação", value = engineStatus)
        }
        item {
            SettingCard(title = "Sessão", value = sessionStatus)
        }

        item { SectionLabel("ABERTURA") }
        item {
            SettingCard(
                title = "Som da abertura",
                value = "Trilha sintetizada, tocada na primeira execução."
            ) {
                Switch(
                    checked = introSoundEnabled,
                    onCheckedChange = onToggleIntroSound,
                    colors = SwitchDefaults.colors(
                        checkedTrackColor = Ps2Colors.Cyan,
                        checkedThumbColor = Ps2Colors.Void
                    )
                )
            }
        }
        item {
            SettingCard(title = "Rever a abertura", value = "Assista de novo à homenagem.") {
                Ps2PillButton("ASSISTIR", onClick = onReplayIntro, primary = false)
            }
        }

        item { SectionLabel("SOBRE") }
        item {
            SettingCard(
                title = "Droidsx2 0.1.0",
                value = "Não distribuímos BIOS nem jogos: use apenas arquivos obtidos de forma legal. " +
                    "Fontes Michroma e Rajdhani (SIL Open Font License)."
            )
        }
    }
}

@Composable
private fun SectionLabel(text: String) {
    Text(
        text,
        modifier = Modifier.padding(top = 6.dp),
        style = TextStyle(
            fontFamily = Ps2Fonts.Display,
            fontSize = 10.sp,
            letterSpacing = 4.sp,
            color = Ps2Colors.Cyan
        )
    )
}

@Composable
private fun SettingCard(
    title: String,
    value: String,
    valueColor: androidx.compose.ui.graphics.Color = Ps2Colors.TextSecondary,
    action: (@Composable () -> Unit)? = null
) {
    val shape = RoundedCornerShape(16.dp)
    Row(
        modifier = Modifier
            .widthIn(max = 720.dp)
            .fillMaxWidth()
            .clip(shape)
            .background(Ps2Colors.Glass)
            .border(1.dp, Ps2Colors.GlassBorder, shape)
            .padding(horizontal = 20.dp, vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Text(
                title,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontWeight = androidx.compose.ui.text.font.FontWeight.SemiBold,
                    fontSize = 17.sp,
                    letterSpacing = 0.4.sp,
                    color = Ps2Colors.TextPrimary
                )
            )
            Text(
                value,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 13.sp,
                    color = valueColor
                )
            )
        }
        if (action != null) {
            Box(Modifier.padding(start = 16.dp)) { action() }
        }
    }
}

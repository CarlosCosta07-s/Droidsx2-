package org.droidsx2.ui.home

import android.content.Context
import android.os.PowerManager
import androidx.compose.animation.animateColorAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kr.co.iefriends.pcsx2.NativeApp
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.components.PsSymbol
import org.droidsx2.ui.components.PsSymbolIcon
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import java.io.File

private enum class SettingsCategory(val label: String, val symbol: PsSymbol) {
    System("SISTEMA", PsSymbol.Square),
    Performance("DESEMPENHO", PsSymbol.Triangle),
    Controls("CONTROLES", PsSymbol.Cross),
    Intro("ABERTURA", PsSymbol.Circle),
    About("SOBRE", PsSymbol.Square)
}

/**
 * Ajustes em dois painéis, como no PS5: categorias à esquerda e, à direita,
 * os itens da categoria escolhida em cartões de vidro.
 */
@Composable
fun SettingsScreen(
    biosFile: File?,
    engineStatus: String,
    sessionStatus: String,
    chdFolderLabel: String?,
    onSelectChdFolder: () -> Unit,
    deviceProfileSummary: String,
    introSoundEnabled: Boolean,
    onToggleIntroSound: (Boolean) -> Unit,
    onReplayIntro: () -> Unit,
    onRunCoreDiagnostic: () -> Unit,
    onImportBios: () -> Unit,
    onEditVirtualControls: () -> Unit
) {
    val appContext = LocalContext.current.applicationContext
    val powerManager = remember(appContext) {
        appContext.getSystemService(PowerManager::class.java)
    }
    val sustainedPerformanceSupported = remember(powerManager) {
        runCatching { powerManager?.isSustainedPerformanceModeSupported() == true }
            .getOrDefault(false)
    }
    var sustainedPerformanceEnabled by rememberSaveable {
        mutableStateOf(
            appContext.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                .getBoolean("sustained_performance_enabled", false)
        )
    }
    var adpfEnabled by rememberSaveable {
        mutableStateOf(
            appContext.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                .getBoolean("adpf_enabled", false)
        )
    }
    var category by rememberSaveable { mutableStateOf(SettingsCategory.System) }

    Row(
        modifier = Modifier
            .fillMaxSize()
            .padding(horizontal = 32.dp, vertical = 8.dp),
        horizontalArrangement = Arrangement.spacedBy(24.dp)
    ) {
        // Painel esquerdo: categorias.
        Column(
            modifier = Modifier.width(190.dp).fillMaxHeight(),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            SettingsCategory.entries.forEach { c ->
                CategoryItem(
                    category = c,
                    selected = c == category,
                    onClick = { category = c }
                )
            }
        }

        // Painel direito: itens.
        LazyColumn(
            modifier = Modifier.weight(1f).fillMaxHeight(),
            contentPadding = PaddingValues(bottom = 8.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            when (category) {
                SettingsCategory.System -> {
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
                    item { SettingCard(title = "Núcleo de emulação", value = engineStatus) }
                    item { SettingCard(title = "Sessão", value = sessionStatus) }
                    item {
                        SettingCard(
                            title = "Diagnóstico do núcleo próprio",
                            value = if (biosFile == null) {
                                "Importe uma BIOS válida para testar o interpretador Droidsx2."
                            } else {
                                "Executa até 2.000 instruções no núcleo próprio, sem iniciar um jogo. A VM de jogo precisa estar parada."
                            },
                            action = if (biosFile != null) {
                                {
                                    Ps2PillButton(
                                        "TESTAR",
                                        onClick = onRunCoreDiagnostic,
                                        primary = false
                                    )
                                }
                            } else null
                        )
                    }
                    item {
                        SettingCard(
                            title = "Pasta de CHDs dependentes",
                            value = chdFolderLabel
                                ?: "Selecione a pasta exata que contém o CHD e os arquivos pais."
                        ) {
                            Ps2PillButton(
                                label = if (chdFolderLabel == null) "SELECIONAR PASTA" else "TROCAR PASTA",
                                onClick = onSelectChdFolder,
                                primary = chdFolderLabel == null
                            )
                        }
                    }
                    item { SettingCard(title = "Hardware do aparelho", value = deviceProfileSummary) }
                }

                SettingsCategory.Performance -> {
                    item {
                        SettingCard(
                            title = "Desempenho sustentado para sessões longas",
                            value = if (sustainedPerformanceSupported) {
                                "Solicita ao Android um perfil de desempenho mais consistente durante a partida. O efeito depende do aparelho e não garante FPS maior."
                            } else {
                                "Este aparelho não informa suporte ao modo de desempenho sustentado; a opção não será aplicada."
                            }
                        ) {
                            Switch(
                                checked = sustainedPerformanceEnabled && sustainedPerformanceSupported,
                                enabled = sustainedPerformanceSupported,
                                onCheckedChange = { enabled ->
                                    sustainedPerformanceEnabled = enabled
                                    appContext.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                                        .edit().putBoolean("sustained_performance_enabled", enabled).apply()
                                },
                                colors = SwitchDefaults.colors(
                                    checkedTrackColor = Ps2Colors.Cyan,
                                    checkedThumbColor = Ps2Colors.Void
                                )
                            )
                        }
                    }
                    item {
                        SettingCard(
                            title = "Otimização experimental de CPU (ADPF)",
                            value = "No Android 13 ou superior, envia dicas de carga ao escalonador para tentar manter as threads da emulação em frequências adequadas. Pode não melhorar todos os aparelhos e pode aumentar o consumo."
                        ) {
                            Switch(
                                checked = adpfEnabled,
                                onCheckedChange = { enabled ->
                                    adpfEnabled = enabled
                                    appContext.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                                        .edit().putBoolean("adpf_enabled", enabled).apply()
                                    runCatching { NativeApp.setAdpfEnabled(enabled) }
                                },
                                colors = SwitchDefaults.colors(
                                    checkedTrackColor = Ps2Colors.Cyan,
                                    checkedThumbColor = Ps2Colors.Void
                                )
                            )
                        }
                    }
                    item {
                        SettingCard(
                            title = "Como avaliar as opções",
                            value = "Compare uma alteração por vez na mesma cena e nas mesmas condições térmicas. Essas opções solicitam políticas do Android; não aumentam a velocidade de emulação de forma garantida."
                        )
                    }
                }
                }

                SettingsCategory.Intro -> {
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
                        SettingCard(
                            title = "Rever a abertura",
                            value = "Quadrado, triângulo, X e círculo: assista de novo à homenagem."
                        ) {
                            Ps2PillButton("ASSISTIR", onClick = onReplayIntro, primary = false)
                        }
                    }
                }

                SettingsCategory.Controls -> {
                    item {
                        SettingCard(
                            title = "Controles virtuais do PS2",
                            value = "Edite posição, tamanho, opacidade e visibilidade de cada grupo. Salvo automaticamente no aparelho."
                        ) {
                            Ps2PillButton(
                                "PERSONALIZAR",
                                onClick = onEditVirtualControls,
                                primary = true
                            )
                        }
                    }
                    item {
                        SettingCard(
                            title = "Perfis disponíveis",
                            value = "Clássico, Compacto e Personalizado. Você pode mover os grupos na prévia e restaurar o layout quando quiser."
                        )
                    }
                }

                SettingsCategory.About -> {
                    item {
                        SettingCard(
                            title = "Droidsx2 0.1.0",
                            value = "Não distribuímos BIOS nem jogos: use apenas arquivos obtidos de forma legal."
                        )
                    }
                    item {
                        SettingCard(
                            title = "Motor de emulação",
                            value = "Backend PCSX2/ARMSX2 (GPL-3.0-or-later), integrado à interface Android do Droidsx2. Os avisos, créditos e licenças do código original são preservados."
                        )
                    }
                    item {
                        SettingCard(
                            title = "Fontes",
                            value = "Michroma e Rajdhani, sob a SIL Open Font License."
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun CategoryItem(
    category: SettingsCategory,
    selected: Boolean,
    onClick: () -> Unit
) {
    val shape = RoundedCornerShape(14.dp)
    val bg by animateColorAsState(
        if (selected) Ps2Colors.GlassStrong else Color.Transparent,
        label = "category-bg"
    )
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(shape)
            .background(bg)
            .border(1.dp, if (selected) Ps2Colors.GlassBorder else Color.Transparent, shape)
            .clickable(onClick = onClick)
            .padding(horizontal = 14.dp, vertical = 12.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        PsSymbolIcon(symbol = category.symbol, size = 22.dp, lit = selected)
        Spacer(Modifier.width(12.dp))
        Text(
            category.label,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 11.sp,
                letterSpacing = 3.sp,
                color = if (selected) Ps2Colors.TextPrimary else Ps2Colors.TextMuted
            )
        )
    }
}

@Composable
private fun SettingCard(
    title: String,
    value: String,
    valueColor: Color = Ps2Colors.TextSecondary,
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
                    fontWeight = FontWeight.SemiBold,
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

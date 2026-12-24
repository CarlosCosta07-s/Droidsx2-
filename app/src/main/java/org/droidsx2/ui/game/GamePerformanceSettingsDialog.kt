package org.droidsx2.ui.game

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import org.droidsx2.data.GamePerformanceSettings

@Composable
internal fun GamePerformanceSettingsDialog(
    initialSettings: GamePerformanceSettings,
    onDismiss: () -> Unit,
    onSave: (GamePerformanceSettings) -> Unit
) {
    var iopThreadChoice by remember(initialSettings) {
        mutableStateOf(initialSettings.iopThreadChoice)
    }
    var vu1ThreadChoice by remember(initialSettings) {
        mutableStateOf(initialSettings.vu1ThreadChoice)
    }
    var vuAot by remember(initialSettings) { mutableStateOf(initialSettings.vuAot) }

    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("OTIMIZAÇÕES DESTE JOGO") },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                ThreadChoiceGroup(
                    title = "IOP em thread própria",
                    selected = iopThreadChoice,
                    onSelected = { iopThreadChoice = it }
                )
                ThreadChoiceGroup(
                    title = "VU1 em thread própria (MTVU)",
                    selected = vu1ThreadChoice,
                    onSelected = { vu1ThreadChoice = it }
                )
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Column(modifier = Modifier.weight(1f).padding(end = 12.dp)) {
                        Text("VU1 AOT")
                        Text("Compila programas VU1 em segundo plano e mantém o cache entre sessões.")
                    }
                    Switch(checked = vuAot, onCheckedChange = { vuAot = it })
                }
                Text(
                    "As opções são salvas para este jogo e aplicadas na próxima inicialização. " +
                        "Automático é recomendado. O núcleo pode desativar o IOP em thread própria " +
                        "quando o aparelho ou o jogo não atender às condições de segurança."
                )
            }
        },
        confirmButton = {
            TextButton(
                onClick = {
                    onSave(
                        GamePerformanceSettings(
                            iopThreadChoice = iopThreadChoice,
                            vu1ThreadChoice = vu1ThreadChoice,
                            vuAot = vuAot
                        ).normalized()
                    )
                }
            ) {
                Text("SALVAR")
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text("CANCELAR") }
        }
    )
}

@Composable
private fun ThreadChoiceGroup(
    title: String,
    selected: Int,
    onSelected: (Int) -> Unit
) {
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Text(title)
        ThreadChoice("Automático", GamePerformanceSettings.THREAD_AUTO, selected, onSelected)
        ThreadChoice("Ligado", GamePerformanceSettings.THREAD_ON, selected, onSelected)
        ThreadChoice("Desligado", GamePerformanceSettings.THREAD_OFF, selected, onSelected)
    }
}

@Composable
private fun ThreadChoice(
    label: String,
    value: Int,
    selected: Int,
    onSelected: (Int) -> Unit
) {
    Row(
        modifier = Modifier.fillMaxWidth().clickable { onSelected(value) },
        verticalAlignment = Alignment.CenterVertically
    ) {
        RadioButton(selected = selected == value, onClick = { onSelected(value) })
        Text(label)
    }
}

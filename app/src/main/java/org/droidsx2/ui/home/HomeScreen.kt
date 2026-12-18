package org.droidsx2.ui.home

import androidx.compose.animation.Crossfade
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.coerceIn
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import org.droidsx2.data.GameEntry
import org.droidsx2.data.GameLibrary
import org.droidsx2.ui.components.Ps2Backdrop
import org.droidsx2.ui.components.Ps2Chip
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.components.Ps2RoundButton
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import java.io.File
import java.time.LocalTime
import java.time.format.DateTimeFormatter

private sealed interface Tile {
    data object Bios : Tile
    data class Game(val entry: GameEntry) : Tile
    data object Add : Tile
}

private enum class HomeTab(val label: String) { Games("JOGOS"), Settings("AJUSTES") }

/**
 * Tela inicial: um PS5 "totalmente digital" com alma de PS2. Abas no topo,
 * hero com o item em foco e uma fileira de capas logo abaixo.
 */
@Composable
fun HomeScreen(
    games: List<GameEntry>,
    biosFile: File?,
    engineAvailable: Boolean,
    engineStatus: String,
    sessionStatus: String,
    notice: String?,
    introSoundEnabled: Boolean,
    onToggleIntroSound: (Boolean) -> Unit,
    onReplayIntro: () -> Unit,
    onImportBios: () -> Unit,
    onAddGame: () -> Unit,
    onRemoveGame: (GameEntry) -> Unit,
    onLaunch: (gameUri: String?) -> Unit
) {
    var tab by rememberSaveable { mutableStateOf(HomeTab.Games) }
    var selected by rememberSaveable { mutableIntStateOf(if (games.isNotEmpty()) 1 else 0) }

    val tiles = remember(games) {
        buildList<Tile> {
            add(Tile.Bios)
            games.forEach { add(Tile.Game(it)) }
            add(Tile.Add)
        }
    }
    val index = selected.coerceIn(0, tiles.lastIndex)
    val tile = tiles[index]

    val accent = when {
        tab == HomeTab.Settings -> Ps2Colors.Blue
        tile is Tile.Game -> accentFor(tile.entry.title)
        tile is Tile.Bios -> Ps2Colors.Cyan
        else -> Ps2Colors.Ice
    }

    Ps2Backdrop(accent = accent) {
        Column(Modifier.fillMaxSize()) {
            TopBar(
                tab = tab,
                onTab = { tab = it },
                biosReady = biosFile != null,
                engineAvailable = engineAvailable
            )

            Crossfade(
                targetState = tab,
                modifier = Modifier.weight(1f),
                label = "home-tab"
            ) { current ->
                when (current) {
                    HomeTab.Games -> GamesTab(
                        tiles = tiles,
                        index = index,
                        onSelect = { selected = it },
                        biosFile = biosFile,
                        engineAvailable = engineAvailable,
                        onOpenSettings = { tab = HomeTab.Settings },
                        onAddGame = onAddGame,
                        onRemoveGame = {
                            selected = 0
                            onRemoveGame(it)
                        },
                        onLaunch = onLaunch
                    )

                    HomeTab.Settings -> SettingsScreen(
                        biosFile = biosFile,
                        engineStatus = engineStatus,
                        sessionStatus = sessionStatus,
                        introSoundEnabled = introSoundEnabled,
                        onToggleIntroSound = onToggleIntroSound,
                        onReplayIntro = onReplayIntro,
                        onImportBios = onImportBios
                    )
                }
            }

            HintBar(notice = notice, tab = tab)
        }
    }
}

@Composable
private fun rememberClock(): String {
    val fmt = remember { DateTimeFormatter.ofPattern("HH:mm") }
    var text by remember { mutableStateOf(LocalTime.now().format(fmt)) }
    LaunchedEffect(Unit) {
        while (true) {
            text = LocalTime.now().format(fmt)
            delay(15_000)
        }
    }
    return text
}

@Composable
private fun TopBar(
    tab: HomeTab,
    onTab: (HomeTab) -> Unit,
    biosReady: Boolean,
    engineAvailable: Boolean
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(60.dp)
            .padding(horizontal = 32.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        HomeTab.entries.forEach { t ->
            val active = t == tab
            Column(
                modifier = Modifier
                    .clip(RoundedCornerShape(8.dp))
                    .clickable { onTab(t) }
                    .padding(horizontal = 4.dp, vertical = 6.dp),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Text(
                    t.label,
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Display,
                        fontSize = 12.sp,
                        letterSpacing = 3.sp,
                        color = if (active) Ps2Colors.TextPrimary else Ps2Colors.TextMuted
                    )
                )
                Spacer(Modifier.height(6.dp))
                val underline by animateFloatAsState(if (active) 1f else 0f, label = "underline")
                Box(
                    Modifier
                        .width(28.dp)
                        .height(2.dp)
                        .graphicsLayer { alpha = underline; scaleX = underline }
                        .background(Ps2Colors.Cyan)
                )
            }
            Spacer(Modifier.width(24.dp))
        }

        Spacer(Modifier.weight(1f))

        Ps2Chip(
            text = if (biosReady) "BIOS IMPORTADA" else "SEM BIOS",
            color = if (biosReady) Ps2Colors.Ok else Ps2Colors.Danger
        )
        Spacer(Modifier.width(10.dp))
        Ps2Chip(
            text = if (engineAvailable) "NÚCLEO DISPONÍVEL" else "NÚCLEO OFF",
            color = if (engineAvailable) Ps2Colors.Ok else Ps2Colors.TextMuted
        )
        Spacer(Modifier.width(18.dp))
        Text(
            rememberClock(),
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontWeight = androidx.compose.ui.text.font.FontWeight.SemiBold,
                fontSize = 18.sp,
                letterSpacing = 1.sp,
                color = Ps2Colors.TextPrimary
            )
        )
    }
}

@Composable
private fun GamesTab(
    tiles: List<Tile>,
    index: Int,
    onSelect: (Int) -> Unit,
    biosFile: File?,
    engineAvailable: Boolean,
    onOpenSettings: () -> Unit,
    onAddGame: () -> Unit,
    onRemoveGame: (GameEntry) -> Unit,
    onLaunch: (String?) -> Unit
) {
    val tile = tiles[index]
    val listState = rememberLazyListState()
    val scope = rememberCoroutineScope()

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val cardSize: Dp = (maxHeight * 0.40f).coerceIn(96.dp, 170.dp)

        Column(Modifier.fillMaxSize()) {
            // Hero: título e ações do item em foco.
            Box(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .padding(horizontal = 32.dp),
                contentAlignment = Alignment.BottomStart
            ) {
                Crossfade(targetState = tile, label = "hero") { t ->
                    Hero(
                        tile = t,
                        biosFile = biosFile,
                        engineAvailable = engineAvailable,
                        onOpenSettings = onOpenSettings,
                        onAddGame = onAddGame,
                        onRemoveGame = onRemoveGame,
                        onLaunch = onLaunch
                    )
                }
            }

            Spacer(Modifier.height(14.dp))

            LazyRow(
                state = listState,
                modifier = Modifier.fillMaxWidth().height(cardSize * 1.2f),
                contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 36.dp),
                horizontalArrangement = Arrangement.spacedBy(14.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                itemsIndexed(
                    items = tiles,
                    key = { _, t ->
                        when (t) {
                            Tile.Bios -> "bios"
                            Tile.Add -> "add"
                            is Tile.Game -> t.entry.uri
                        }
                    }
                ) { i, t ->
                    val focused = i == index
                    val scale by animateFloatAsState(
                        if (focused) 1.14f else 0.93f,
                        spring(dampingRatio = Spring.DampingRatioMediumBouncy, stiffness = Spring.StiffnessMedium),
                        label = "card-scale"
                    )
                    val ring by animateColorAsState(
                        if (focused) Ps2Colors.Ice else Color.Transparent,
                        label = "card-ring"
                    )
                    val shape = RoundedCornerShape(14.dp)
                    val (kind, title, tag) = when (t) {
                        Tile.Bios -> Triple(CoverKind.Bios, "Menu do sistema", "PS2")
                        Tile.Add -> Triple(CoverKind.Add, "Adicionar jogo", "NOVO")
                        is Tile.Game -> Triple(
                            CoverKind.Game,
                            t.entry.title,
                            GameLibrary.extensionLabel(t.entry.fileName)
                        )
                    }
                    GameCover(
                        kind = kind,
                        title = title,
                        tag = tag,
                        size = cardSize,
                        modifier = Modifier
                            .graphicsLayer {
                                scaleX = scale
                                scaleY = scale
                                alpha = if (focused) 1f else 0.72f
                            }
                            .border(2.dp, ring, shape)
                            .clickable {
                                if (focused) {
                                    when (t) {
                                        Tile.Bios -> {
                                            if (biosFile != null && engineAvailable) onLaunch(null)
                                            else onOpenSettings()
                                        }
                                        is Tile.Game -> Unit // A biblioteca aceita imagens; o CD/DVD ainda não as executa.
                                        Tile.Add -> onAddGame()
                                    }
                                } else {
                                    onSelect(i)
                                    scope.launch { listState.animateScrollToItem((i - 1).coerceAtLeast(0)) }
                                }
                            }
                    )
                }
            }
            Spacer(Modifier.height(6.dp))
        }
    }
}

@Composable
private fun Hero(
    tile: Tile,
    biosFile: File?,
    engineAvailable: Boolean,
    onOpenSettings: () -> Unit,
    onAddGame: () -> Unit,
    onRemoveGame: (GameEntry) -> Unit,
    onLaunch: (String?) -> Unit
) {
    val ready = biosFile != null && engineAvailable

    val title: String
    val subtitle: String
    val kicker: String
    when (tile) {
        Tile.Bios -> {
            kicker = "SISTEMA"
            title = "Menu do sistema"
            subtitle = when {
                !engineAvailable -> "O núcleo de emulação ainda não está compilado nesta instalação."
                biosFile == null -> "Importe uma BIOS em Ajustes para ligar o console."
                else -> "Executa um diagnóstico limitado de até 250 mil instruções do EE. Não é um boot completo."
            }
        }
        is Tile.Game -> {
            kicker = GameLibrary.extensionLabel(tile.entry.fileName)
            title = tile.entry.title
            subtitle = when {
                !engineAvailable -> "O núcleo de emulação ainda não está compilado nesta instalação."
                biosFile == null -> "Importe uma BIOS em Ajustes antes de jogar."
                else -> "Imagem adicionada à biblioteca. CD/DVD e execução de jogos ainda estão em desenvolvimento."
            }
        }
        Tile.Add -> {
            kicker = "BIBLIOTECA"
            title = "Adicionar jogo"
            subtitle = "Escolha uma imagem (.iso, .chd, .bin…) que você já tem. Ela continua onde está."
        }
    }

    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Text(
            kicker,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 10.sp,
                letterSpacing = 4.sp,
                color = Ps2Colors.Cyan
            )
        )
        Text(
            title,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 22.sp,
                lineHeight = 28.sp,
                letterSpacing = 1.5.sp,
                color = Ps2Colors.TextPrimary
            )
        )
        Text(
            subtitle,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            modifier = Modifier.fillMaxWidth(0.7f),
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontSize = 14.sp,
                color = Ps2Colors.TextSecondary
            )
        )
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            when (tile) {
                Tile.Bios -> {
                    if (ready) Ps2PillButton("TESTAR BIOS", onClick = { onLaunch(null) })
                    else Ps2PillButton("AJUSTES", onClick = onOpenSettings)
                }
                is Tile.Game -> {
                    if (ready) {
                        Ps2PillButton(
                            "EM DESENVOLVIMENTO",
                            onClick = {},
                            enabled = false
                        )
                    } else {
                        Ps2PillButton("AJUSTES", onClick = onOpenSettings)
                    }
                    var menu by remember { mutableStateOf(false) }
                    Box {
                        Ps2RoundButton("⋯", onClick = { menu = true })
                        DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                            DropdownMenuItem(
                                text = { Text("Remover da biblioteca") },
                                onClick = {
                                    menu = false
                                    onRemoveGame(tile.entry)
                                }
                            )
                        }
                    }
                }
                Tile.Add -> Ps2PillButton("ADICIONAR", onClick = onAddGame)
            }
        }
    }
}

@Composable
private fun HintBar(notice: String?, tab: HomeTab) {
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .height(30.dp)
            .padding(horizontal = 32.dp),
        contentAlignment = Alignment.CenterStart
    ) {
        Text(
            text = notice ?: if (tab == HomeTab.Games) {
                "Toque para selecionar  ·  toque de novo para abrir"
            } else {
                "Ajustes do console"
            },
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontSize = 12.sp,
                letterSpacing = 1.sp,
                color = if (notice != null) Ps2Colors.Cyan else Ps2Colors.TextMuted
            )
        )
    }
}

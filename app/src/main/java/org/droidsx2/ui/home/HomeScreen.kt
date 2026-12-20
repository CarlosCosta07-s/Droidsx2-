package org.droidsx2.ui.home

import androidx.compose.animation.Crossfade
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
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
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.coerceIn
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import org.droidsx2.data.GameEntry
import org.droidsx2.data.GameLibrary
import org.droidsx2.data.GameMediaSupport
import org.droidsx2.ui.components.Ps2Backdrop
import org.droidsx2.ui.components.Ps2Chip
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.components.Ps2RoundButton
import org.droidsx2.ui.components.PsEmblem
import org.droidsx2.ui.components.PsSymbol
import org.droidsx2.ui.components.PsSymbolIcon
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

private fun tileAccent(tile: Tile): Color = when (tile) {
    Tile.Bios -> Ps2Colors.Cyan
    is Tile.Game -> accentFor(tile.entry.title)
    Tile.Add -> Ps2Colors.Ice
}

private fun tileKind(tile: Tile): CoverKind = when (tile) {
    Tile.Bios -> CoverKind.Bios
    is Tile.Game -> CoverKind.Game
    Tile.Add -> CoverKind.Add
}

private fun tileTitle(tile: Tile): String = when (tile) {
    Tile.Bios -> "Menu do sistema"
    is Tile.Game -> tile.entry.title
    Tile.Add -> "Adicionar jogo"
}

/**
 * Tela inicial: um PS5 "totalmente digital" com alma de PS2. Marca e abas no
 * topo, arte de destaque do item em foco, uma fileira de capas e a barra de
 * atalhos com os símbolos dos botões.
 */
@Composable
fun HomeScreen(
    games: List<GameEntry>,
    biosFile: File?,
    engineAvailable: Boolean,
    engineStatus: String,
    sessionStatus: String,
    chdFolderLabel: String?,
    onSelectChdFolder: () -> Unit,
    deviceProfileSummary: String,
    notice: String?,
    introSoundEnabled: Boolean,
    onToggleIntroSound: (Boolean) -> Unit,
    onReplayIntro: () -> Unit,
    onImportBios: () -> Unit,
    onAddGame: () -> Unit,
    onRemoveGame: (GameEntry) -> Unit,
    onEditVirtualControls: () -> Unit,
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

    val accent = if (tab == HomeTab.Settings) Ps2Colors.Blue else tileAccent(tile)

    // O que o "X" (e o toque no item em foco) faz em cada tipo de item.
    fun primaryAction() {
        when (tile) {
            Tile.Bios -> {
                if (biosFile != null && engineAvailable) onLaunch(null) else tab = HomeTab.Settings
            }
            is Tile.Game -> {
                if (biosFile != null && engineAvailable &&
                    GameMediaSupport.isLaunchable(tile.entry.fileName, tile.entry.uri)
                ) {
                    onLaunch(tile.entry.uri)
                } else if (biosFile == null || !engineAvailable) {
                    tab = HomeTab.Settings
                }
            }
            Tile.Add -> onAddGame()
        }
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
                        onLaunch = onLaunch,
                        onPrimary = { primaryAction() }
                    )

                    HomeTab.Settings -> SettingsScreen(
                        biosFile = biosFile,
                        engineStatus = engineStatus,
                        sessionStatus = sessionStatus,
                        chdFolderLabel = chdFolderLabel,
                        onSelectChdFolder = onSelectChdFolder,
                        deviceProfileSummary = deviceProfileSummary,
                        introSoundEnabled = introSoundEnabled,
                        onToggleIntroSound = onToggleIntroSound,
                        onReplayIntro = onReplayIntro,
                        onImportBios = onImportBios,
                        onEditVirtualControls = onEditVirtualControls
                    )
                }
            }

            ShortcutBar(
                notice = notice,
                tab = tab,
                onPrimary = { if (tab == HomeTab.Games) primaryAction() },
                onBack = { tab = HomeTab.Games },
                onToggleSettings = {
                    tab = if (tab == HomeTab.Settings) HomeTab.Games else HomeTab.Settings
                }
            )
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
            .height(64.dp)
            .padding(horizontal = 32.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        // Marca: os quatro símbolos + wordmark.
        PsEmblem(size = 34.dp)
        Spacer(Modifier.width(12.dp))
        Text(
            "DROIDSX2",
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 12.sp,
                letterSpacing = 4.sp,
                color = Ps2Colors.TextPrimary
            )
        )
        Spacer(Modifier.width(18.dp))
        Box(
            Modifier
                .width(1.dp)
                .height(26.dp)
                .background(Ps2Colors.GlassBorder)
        )
        Spacer(Modifier.width(18.dp))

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
                        fontSize = 11.sp,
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
            Spacer(Modifier.width(20.dp))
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
                fontWeight = FontWeight.SemiBold,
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
    onLaunch: (String?) -> Unit,
    onPrimary: () -> Unit
) {
    val tile = tiles[index]
    val listState = rememberLazyListState()
    val scope = rememberCoroutineScope()

    // Entrada: as capas sobem em sequência quando o menu aparece.
    var entered by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) { entered = true }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val cardSize: Dp = (maxHeight * 0.34f).coerceIn(92.dp, 160.dp)

        Column(Modifier.fillMaxSize()) {
            // Destaque: texto e ações à esquerda, arte do item em foco à direita.
            Row(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .padding(horizontal = 32.dp, vertical = 6.dp),
                verticalAlignment = Alignment.Bottom
            ) {
                Box(
                    modifier = Modifier.weight(1f).fillMaxHeight(),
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
                Spacer(Modifier.width(24.dp))
                Crossfade(
                    targetState = tile,
                    modifier = Modifier.fillMaxHeight(),
                    label = "hero-art"
                ) { t ->
                    HeroArt(kind = tileKind(t), title = tileTitle(t))
                }
            }

            Spacer(Modifier.height(10.dp))

            LazyRow(
                state = listState,
                modifier = Modifier.fillMaxWidth().height(cardSize * 1.22f),
                contentPadding = PaddingValues(horizontal = 36.dp),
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
                    val accentColor = tileAccent(t)
                    val scale by animateFloatAsState(
                        if (focused) 1.14f else 0.93f,
                        spring(dampingRatio = Spring.DampingRatioMediumBouncy, stiffness = Spring.StiffnessMedium),
                        label = "card-scale"
                    )
                    val ring by animateColorAsState(
                        if (focused) Ps2Colors.Ice else Color.Transparent,
                        label = "card-ring"
                    )
                    val glow by animateFloatAsState(if (focused) 1f else 0f, tween(300), label = "card-glow")
                    val enter by animateFloatAsState(
                        targetValue = if (entered) 1f else 0f,
                        animationSpec = tween(520, delayMillis = (i * 70).coerceAtMost(500)),
                        label = "card-enter"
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
                                alpha = (if (focused) 1f else 0.72f) * enter
                                translationY = (1f - enter) * 48f
                            }
                            // Brilho no "chão" sob o item em foco.
                            .drawBehind {
                                if (glow > 0.01f) {
                                    drawOval(
                                        brush = Brush.radialGradient(
                                            listOf(accentColor.copy(alpha = 0.55f * glow), Color.Transparent),
                                            center = Offset(size.width / 2f, size.height * 1.0f),
                                            radius = size.width * 0.62f
                                        ),
                                        topLeft = Offset(size.width * 0.04f, size.height * 0.90f),
                                        size = Size(size.width * 0.92f, size.height * 0.22f)
                                    )
                                }
                            }
                            .border(2.dp, ring, shape)
                            .clickable {
                                if (focused) {
                                    onPrimary()
                                } else {
                                    onSelect(i)
                                    scope.launch { listState.animateScrollToItem((i - 1).coerceAtLeast(0)) }
                                }
                            }
                    )
                }
            }
            Spacer(Modifier.height(4.dp))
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
                else -> "Inicia a BIOS pela VM Android/ARM64 do núcleo integrado."
            }
        }
        is Tile.Game -> {
            kicker = GameLibrary.extensionLabel(tile.entry.fileName)
            title = tile.entry.title
            subtitle = when {
                !engineAvailable -> "O núcleo de emulação ainda não está compilado nesta instalação."
                biosFile == null -> "Importe uma BIOS em Ajustes antes de jogar."
                else -> if (GameMediaSupport.isLaunchable(tile.entry.fileName, tile.entry.uri)) {
                    "Imagem validada para tentativa de inicialização pelo subsistema CD/DVD."
                } else {
                    "Este formato ainda não pode ser iniciado com segurança por este seletor."
                }
            }
        }
        Tile.Add -> {
            kicker = "BIBLIOTECA"
            title = "Adicionar jogo"
            subtitle = "Escolha uma imagem ISO, BIN, IMG, MDF, NRG, CHD, CSO ou ZSO para adicionar à biblioteca."
        }
    }

    Column(verticalArrangement = Arrangement.spacedBy(5.dp)) {
        Text(
            kicker,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 10.sp,
                letterSpacing = 4.sp,
                color = tileAccent(tile)
            )
        )
        Text(
            title,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 20.sp,
                letterSpacing = 1.5.sp,
                color = Ps2Colors.TextPrimary
            )
        )
        Text(
            subtitle,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            modifier = Modifier.fillMaxWidth(),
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
                    val launchable = GameMediaSupport.isLaunchable(
                        tile.entry.fileName,
                        tile.entry.uri
                    )
                    if (ready && launchable) {
                        Ps2PillButton(
                            "INICIAR JOGO",
                            onClick = { onLaunch(tile.entry.uri) }
                        )
                    } else if (ready) {
                        Ps2PillButton(
                            "FORMATO NÃO SUPORTADO",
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

/**
 * Barra de atalhos no rodapé, como a dos consoles: cada símbolo é também um
 * botão de toque (X confirma, círculo volta, triângulo alterna os ajustes).
 */
@Composable
private fun ShortcutBar(
    notice: String?,
    tab: HomeTab,
    onPrimary: () -> Unit,
    onBack: () -> Unit,
    onToggleSettings: () -> Unit
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(38.dp)
            .padding(horizontal = 32.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Shortcut(PsSymbol.Cross, if (tab == HomeTab.Games) "Selecionar" else "Confirmar", onPrimary)
        Spacer(Modifier.width(22.dp))
        Shortcut(PsSymbol.Circle, "Voltar", onBack)
        Spacer(Modifier.width(22.dp))
        Shortcut(
            PsSymbol.Triangle,
            if (tab == HomeTab.Settings) "Biblioteca" else "Ajustes",
            onToggleSettings
        )

        Spacer(Modifier.weight(1f))

        if (notice != null) {
            Text(
                notice,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 12.sp,
                    letterSpacing = 0.8.sp,
                    color = Ps2Colors.Cyan
                )
            )
        } else {
            Text(
                "Droidsx2 0.1.0",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Ui,
                    fontSize = 12.sp,
                    letterSpacing = 1.sp,
                    color = Ps2Colors.TextMuted
                )
            )
        }
    }
}

@Composable
private fun Shortcut(symbol: PsSymbol, label: String, onClick: () -> Unit) {
    Row(
        modifier = Modifier
            .clip(RoundedCornerShape(50))
            .clickable(onClick = onClick)
            .padding(horizontal = 6.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        PsSymbolIcon(symbol = symbol, size = 20.dp)
        Text(
            label,
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontWeight = FontWeight.Medium,
                fontSize = 13.sp,
                letterSpacing = 0.8.sp,
                color = Ps2Colors.TextSecondary
            )
        )
    }
}

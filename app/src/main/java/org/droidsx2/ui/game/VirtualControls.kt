package org.droidsx2.ui.game

import android.view.KeyEvent
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.waitForUpOrCancellation
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.roundToInt
import org.droidsx2.data.AnalogStickSettings
import org.droidsx2.data.VirtualControlGroup
import org.droidsx2.data.VirtualControlPlacement
import org.droidsx2.data.VirtualDpadDirection
import org.droidsx2.data.VirtualDpadDirections
import org.droidsx2.data.VirtualControlsDefaults
import org.droidsx2.data.VirtualControlsProfile
import org.droidsx2.data.VirtualControlsSettings
import org.droidsx2.engine.AndroidGamepadInputMapper
import org.droidsx2.engine.VirtualPadOutputState
import org.droidsx2.ui.components.Ps2PillButton
import org.droidsx2.ui.theme.Ps2Colors
import org.droidsx2.ui.theme.Ps2Fonts
import kotlinx.coroutines.delay
import kr.co.iefriends.pcsx2.NativeApp

private const val MAX_PAD_PRESSURE = 32767

/**
 * Coalesces virtual-button output before crossing the JNI boundary.
 * Native calls are serialized so a release cannot overtake a newer press.
 */
private object VirtualPadInputDispatcher {
    private val outputState = VirtualPadOutputState()

    @Synchronized
    fun send(key: Int, pressure: Int) {
        val safePressure = pressure.coerceIn(0, MAX_PAD_PRESSURE)
        if (outputState.shouldDispatch(key, safePressure)) {
            NativeApp.setPadButton(key, safePressure, safePressure > 0)
        }
    }

    @Synchronized
    fun releaseAll() {
        outputState.releasePressedKeys().forEach { key ->
            NativeApp.setPadButton(key, 0, false)
        }
    }
}

@Composable
fun VirtualControlsOverlay(
    settings: VirtualControlsSettings,
    visible: Boolean,
    onVisibilityChange: (Boolean) -> Unit
) {
    var activeButtonKeys by remember { mutableStateOf<Set<Int>>(emptySet()) }
    var activeStickGroups by remember {
        mutableStateOf<Set<VirtualControlGroup>>(emptySet())
    }
    val hasActiveTouch = activeButtonKeys.isNotEmpty() || activeStickGroups.isNotEmpty()

    // Release held virtual keys if the user hides the pad or the overlay leaves
    // the game screen while a pointer is still down.
    DisposableEffect(visible, settings.enabled) {
        onDispose { VirtualPadInputDispatcher.releaseAll() }
    }

    LaunchedEffect(
        settings.autoHideDelaySeconds,
        settings.enabled,
        visible,
        hasActiveTouch
    ) {
        val timeout = VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(
            settings.autoHideDelaySeconds
        )
        if (timeout > 0 && settings.enabled && visible && !hasActiveTouch) {
            delay(timeout * 1000L)
            onVisibilityChange(false)
        }
    }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val density = LocalDensity.current
        val availableWidth = with(density) { maxWidth.toPx() }
        val availableHeight = with(density) { maxHeight.toPx() }

        if (settings.enabled && visible) {
            VirtualControlGroup.entries.forEach { group ->
                val placement = settings.placements[group]
                    ?: VirtualControlsDefaults.placements(settings.profile).getValue(group)
                if (placement.visible) {
                    val baseWidthPx = with(density) { group.widthDp.dp.toPx() }
                    val baseHeightPx = with(density) { group.heightDp.dp.toPx() }
                    val visualWidthPx = baseWidthPx * placement.scale
                    val visualHeightPx = baseHeightPx * placement.scale
                    val visualLeft = (availableWidth * placement.x - visualWidthPx / 2f)
                        .coerceIn(0f, (availableWidth - visualWidthPx).coerceAtLeast(0f))
                    val visualTop = (availableHeight * placement.y - visualHeightPx / 2f)
                        .coerceIn(0f, (availableHeight - visualHeightPx).coerceAtLeast(0f))
                    val left = visualLeft + (visualWidthPx - baseWidthPx) / 2f
                    val top = visualTop + (visualHeightPx - baseHeightPx) / 2f

                    Box(
                        Modifier
                            .offset { IntOffset(left.roundToInt(), top.roundToInt()) }
                            .size(group.widthDp.dp, group.heightDp.dp)
                            .graphicsLayer {
                                alpha = placement.opacity
                                scaleX = placement.scale
                                scaleY = placement.scale
                            }
                    ) {
                        ControlGroupContent(
                            group = group,
                            interactive = true,
                            modifier = Modifier.fillMaxSize(),
                            dpadGlideEnabled = settings.dpadGlideEnabled,
                            onPress = { key, pressed ->
                                activeButtonKeys = if (pressed) {
                                    activeButtonKeys + key
                                } else {
                                    activeButtonKeys - key
                                }
                                sendVirtualButton(key, pressed)
                            },
                            onAxisMove = { stick, x, y, active ->
                                activeStickGroups = if (active) {
                                    activeStickGroups + stick
                                } else {
                                    activeStickGroups - stick
                                }
                                val stickSettings = if (stick == VirtualControlGroup.LEFT_STICK) {
                                    settings.leftStick
                                } else {
                                    settings.rightStick
                                }
                                sendVirtualStick(stick, x, y, stickSettings)
                            }
                        )
                    }
                }
            }
        }

        // The centered menu control remains available while the touch pad is hidden.
        Box(
            modifier = Modifier
                .align(Alignment.TopCenter)
                .padding(top = 10.dp)
                .size(44.dp)
                .clip(CircleShape)
                .background(Color.Black.copy(alpha = 0.18f))
                .border(1.5.dp, Color(0xFFBEC5CE).copy(alpha = 0.92f), CircleShape)
                .clickable { onVisibilityChange(!visible) },
            contentAlignment = Alignment.Center
        ) {
            Text(
                "☰",
                style = TextStyle(
                    fontFamily = Ps2Fonts.Display,
                    fontSize = 19.sp,
                    color = Color(0xFFE1E5EA)
                )
            )
        }
    }
}

private fun sendVirtualButton(nativeKey: Int, pressed: Boolean) {
    VirtualPadInputDispatcher.send(
        nativeKey,
        if (pressed) MAX_PAD_PRESSURE else 0
    )
}

private fun sendVirtualStick(
    group: VirtualControlGroup,
    x: Float,
    y: Float,
    settings: AnalogStickSettings
) {
    when (group) {
        VirtualControlGroup.LEFT_STICK -> {
            val mapped = if (x == 0f && y == 0f) {
                AndroidGamepadInputMapper.StickVector(0f, 0f)
            } else {
                AndroidGamepadInputMapper.normalizeVirtualStick(x, y, settings)
            }
            sendAxisPair(113, 111, mapped.x)
            sendAxisPair(110, 112, mapped.y)
        }
        VirtualControlGroup.RIGHT_STICK -> {
            val mapped = if (x == 0f && y == 0f) {
                AndroidGamepadInputMapper.StickVector(0f, 0f)
            } else {
                AndroidGamepadInputMapper.normalizeVirtualStick(x, y, settings)
            }
            sendAxisPair(123, 121, mapped.x)
            sendAxisPair(120, 122, mapped.y)
        }
        else -> Unit
    }
}

private fun sendAxisPair(negativeKey: Int, positiveKey: Int, normalizedValue: Float) {
    val value = normalizedValue.takeIf { it.isFinite() }?.coerceIn(-1f, 1f) ?: 0f
    val pressure = AndroidGamepadInputMapper.toPressure(abs(value))
    VirtualPadInputDispatcher.send(
        negativeKey,
        if (value < 0f) pressure else 0
    )
    VirtualPadInputDispatcher.send(
        positiveKey,
        if (value > 0f) pressure else 0
    )
}

@Composable
private fun ControlGroupContent(
    group: VirtualControlGroup,
    interactive: Boolean,
    modifier: Modifier = Modifier,
    dpadGlideEnabled: Boolean = false,
    onPress: (Int, Boolean) -> Unit,
    onAxisMove: (VirtualControlGroup, Float, Float, Boolean) -> Unit
) {
    when (group) {
        VirtualControlGroup.DPAD -> {
            DpadControl(
                modifier = modifier,
                interactive = interactive,
                glideEnabled = dpadGlideEnabled,
                onPress = onPress
            )
        }

        VirtualControlGroup.LEFT_STICK,
        VirtualControlGroup.RIGHT_STICK -> {
            val clickCode = if (group == VirtualControlGroup.LEFT_STICK) {
                KeyEvent.KEYCODE_BUTTON_THUMBL
            } else {
                KeyEvent.KEYCODE_BUTTON_THUMBR
            }
            Box(modifier) {
                VirtualStick(
                    group = group,
                    interactive = interactive,
                    modifier = Modifier.align(Alignment.TopCenter).size(100.dp),
                    onAxisMove = onAxisMove
                )
                ControlButton(
                    if (group == VirtualControlGroup.LEFT_STICK) "L3" else "R3",
                    clickCode,
                    Modifier.align(Alignment.BottomCenter).width(42.dp).height(26.dp),
                    interactive,
                    onPress,
                    rounded = true
                )
            }
        }

        VirtualControlGroup.FACE_BUTTONS -> {
            Box(modifier) {
                ControlButton("△", KeyEvent.KEYCODE_BUTTON_Y, Modifier.align(Alignment.TopCenter).size(38.dp), interactive, onPress)
                ControlButton("×", KeyEvent.KEYCODE_BUTTON_A, Modifier.align(Alignment.BottomCenter).size(38.dp), interactive, onPress)
                ControlButton("□", KeyEvent.KEYCODE_BUTTON_X, Modifier.align(Alignment.CenterStart).size(38.dp), interactive, onPress)
                ControlButton("○", KeyEvent.KEYCODE_BUTTON_B, Modifier.align(Alignment.CenterEnd).size(38.dp), interactive, onPress)
            }
        }

        VirtualControlGroup.LEFT_SHOULDERS -> {
            Row(modifier, horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                ControlButton("L2", KeyEvent.KEYCODE_BUTTON_L2, Modifier.weight(1f).height(40.dp), interactive, onPress, rounded = true)
                ControlButton("L1", KeyEvent.KEYCODE_BUTTON_L1, Modifier.weight(1f).height(40.dp), interactive, onPress, rounded = true)
            }
        }

        VirtualControlGroup.RIGHT_SHOULDERS -> {
            Row(modifier, horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                ControlButton("R1", KeyEvent.KEYCODE_BUTTON_R1, Modifier.weight(1f).height(40.dp), interactive, onPress, rounded = true)
                ControlButton("R2", KeyEvent.KEYCODE_BUTTON_R2, Modifier.weight(1f).height(40.dp), interactive, onPress, rounded = true)
            }
        }

        VirtualControlGroup.SYSTEM -> {
            Row(modifier, horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                ControlButton("SELECT", KeyEvent.KEYCODE_BUTTON_SELECT, Modifier.weight(1f).height(36.dp), interactive, onPress, rounded = true)
                ControlButton("START", KeyEvent.KEYCODE_BUTTON_START, Modifier.weight(1f).height(36.dp), interactive, onPress, rounded = true)
            }
        }
    }
}


@Composable
private fun DpadControl(
    modifier: Modifier,
    interactive: Boolean,
    glideEnabled: Boolean,
    onPress: (Int, Boolean) -> Unit
) {
    var activeDirections by remember { mutableStateOf<Set<VirtualDpadDirection>>(emptySet()) }
    val pressHandler by rememberUpdatedState(onPress)

    fun keyFor(direction: VirtualDpadDirection): Int = when (direction) {
        VirtualDpadDirection.UP -> KeyEvent.KEYCODE_DPAD_UP
        VirtualDpadDirection.DOWN -> KeyEvent.KEYCODE_DPAD_DOWN
        VirtualDpadDirection.LEFT -> KeyEvent.KEYCODE_DPAD_LEFT
        VirtualDpadDirection.RIGHT -> KeyEvent.KEYCODE_DPAD_RIGHT
    }

    Box(modifier) {
        ControlButton(
            "▲",
            KeyEvent.KEYCODE_DPAD_UP,
            Modifier.align(Alignment.TopCenter).size(38.dp),
            interactive && !glideEnabled,
            onPress,
            rounded = true,
            pressedOverride = if (glideEnabled) VirtualDpadDirection.UP in activeDirections else null
        )
        ControlButton(
            "▼",
            KeyEvent.KEYCODE_DPAD_DOWN,
            Modifier.align(Alignment.BottomCenter).size(38.dp),
            interactive && !glideEnabled,
            onPress,
            rounded = true,
            pressedOverride = if (glideEnabled) VirtualDpadDirection.DOWN in activeDirections else null
        )
        ControlButton(
            "◀",
            KeyEvent.KEYCODE_DPAD_LEFT,
            Modifier.align(Alignment.CenterStart).size(38.dp),
            interactive && !glideEnabled,
            onPress,
            rounded = true,
            pressedOverride = if (glideEnabled) VirtualDpadDirection.LEFT in activeDirections else null
        )
        ControlButton(
            "▶",
            KeyEvent.KEYCODE_DPAD_RIGHT,
            Modifier.align(Alignment.CenterEnd).size(38.dp),
            interactive && !glideEnabled,
            onPress,
            rounded = true,
            pressedOverride = if (glideEnabled) VirtualDpadDirection.RIGHT in activeDirections else null
        )
        Box(
            Modifier.align(Alignment.Center).size(28.dp).clip(CircleShape)
                .background(Color.Black.copy(alpha = 0.42f))
                .border(1.dp, Ps2Colors.GlassBorder, CircleShape)
        )

        if (interactive && glideEnabled) {
            Box(
                Modifier
                    .fillMaxSize()
                    .pointerInput(glideEnabled) {
                        awaitEachGesture {
                            val down = awaitFirstDown(requireUnconsumed = false)
                            down.consume()
                            val heldKeys = linkedSetOf<Int>()

                            fun publish(position: Offset) {
                                val centerX = size.width / 2f
                                val centerY = size.height / 2f
                                val normalizedX = ((position.x - centerX) / centerX)
                                    .coerceIn(-1f, 1f)
                                val normalizedY = ((position.y - centerY) / centerY)
                                    .coerceIn(-1f, 1f)
                                val directions = VirtualDpadDirections.directionsAt(
                                    normalizedX,
                                    normalizedY
                                )
                                val nextKeys = directions.mapTo(linkedSetOf(), ::keyFor)

                                (heldKeys - nextKeys).forEach { pressHandler(it, false) }
                                (nextKeys - heldKeys).forEach { pressHandler(it, true) }
                                heldKeys.clear()
                                heldKeys.addAll(nextKeys)
                                activeDirections = directions
                            }

                            try {
                                publish(down.position)
                                while (true) {
                                    val event = awaitPointerEvent()
                                    val change = event.changes.firstOrNull { it.id == down.id } ?: break
                                    if (!change.pressed) {
                                        change.consume()
                                        break
                                    }
                                    publish(change.position)
                                    change.consume()
                                }
                            } finally {
                                heldKeys.forEach { pressHandler(it, false) }
                                activeDirections = emptySet()
                            }
                        }
                    }
            )
        }
    }
}

@Composable
private fun ControlButton(
    label: String,
    nativeKey: Int,
    modifier: Modifier,
    interactive: Boolean,
    onPress: (Int, Boolean) -> Unit,
    rounded: Boolean = false,
    pressedOverride: Boolean? = null
) {
    var pressed by remember(nativeKey) { mutableStateOf(false) }
    val isPressed = pressedOverride ?: pressed
    val shape = if (rounded) RoundedCornerShape(7.dp) else CircleShape
    val pressHandler by rememberUpdatedState(onPress)
    val touchModifier = if (interactive) {
        Modifier.pointerInput(nativeKey) {
            awaitEachGesture {
                val down = awaitFirstDown(requireUnconsumed = false)
                down.consume()
                pressed = true
                pressHandler(nativeKey, true)
                try {
                    waitForUpOrCancellation()?.consume()
                } finally {
                    pressed = false
                    pressHandler(nativeKey, false)
                }
            }
        }
    } else {
        Modifier
    }

    Box(
        modifier = modifier
            .then(touchModifier)
            .clip(shape)
            .background(
                if (isPressed) Color(0x553C6A87) else Color.Transparent
            )
            .border(
                1.35.dp,
                if (isPressed) Color(0xFFF0F3F6) else Color(0xB9C2CC),
                shape
            ),
        contentAlignment = Alignment.Center
    ) {
        Text(
            label,
            style = TextStyle(
                fontFamily = Ps2Fonts.Ui,
                fontWeight = FontWeight.Medium,
                fontSize = if (label.length > 2) 9.sp else 18.sp,
                color = Color(0xFFE0E4E9)
            )
        )
    }
}

@Composable
private fun VirtualStick(
    group: VirtualControlGroup,
    interactive: Boolean,
    modifier: Modifier,
    onAxisMove: (VirtualControlGroup, Float, Float, Boolean) -> Unit
) {
    var axisX by remember(group) { mutableFloatStateOf(0f) }
    var axisY by remember(group) { mutableFloatStateOf(0f) }
    val axisHandler by rememberUpdatedState(onAxisMove)
    val touchModifier = if (interactive) {
        Modifier.pointerInput(group) {
            awaitEachGesture {
                val down = awaitFirstDown(requireUnconsumed = false)
                down.consume()
                val radius = minOf(size.width, size.height).toFloat() * 0.38f

                fun publish(position: Offset) {
                    val center = Offset(size.width / 2f, size.height / 2f)
                    var x = ((position.x - center.x) / radius).coerceIn(-1f, 1f)
                    var y = ((position.y - center.y) / radius).coerceIn(-1f, 1f)
                    val magnitude = hypot(x, y)
                    if (magnitude > 1f) {
                        x /= magnitude
                        y /= magnitude
                    }
                    axisX = x
                    axisY = y
                    axisHandler(group, x, y, true)
                }

                publish(down.position)
                try {
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == down.id } ?: break
                        if (!change.pressed) {
                            change.consume()
                            break
                        }
                        publish(change.position)
                        change.consume()
                    }
                } finally {
                    axisX = 0f
                    axisY = 0f
                    axisHandler(group, 0f, 0f, false)
                }
            }
        }
    } else {
        Modifier
    }

    Canvas(modifier.then(touchModifier)) {
        val center = Offset(size.width / 2f, size.height / 2f)
        val radius = size.minDimension * 0.47f
        val thumbCenter = Offset(
            center.x + axisX * radius * 0.36f,
            center.y + axisY * radius * 0.36f
        )
        val thumbRadius = radius * 0.70f
        val thumbIsCentered = axisX == 0f && axisY == 0f

        // A dark outer keyline plus a bright inner line keeps the stick readable
        // over both dark and bright game scenes without covering the playfield.
        drawCircle(
            Color(0x55253649),
            radius = radius,
            center = center
        )
        drawCircle(
            Color(0xD90A1420),
            radius = radius,
            center = center,
            style = Stroke(width = 4.dp.toPx())
        )
        drawCircle(
            Color(0xFFF0F5FA),
            radius = radius,
            center = center,
            style = Stroke(width = 2.dp.toPx())
        )
        drawCircle(
            Color(0xA82A4058),
            radius = thumbRadius,
            center = thumbCenter
        )
        drawCircle(
            Color(0xE20A1420),
            radius = thumbRadius,
            center = thumbCenter,
            style = Stroke(width = 3.6.dp.toPx())
        )
        drawCircle(
            Color(0xFFF8FAFD),
            radius = thumbRadius,
            center = thumbCenter,
            style = Stroke(width = 2.dp.toPx())
        )
        drawCircle(
            Color(0xFFEAF1F8).copy(alpha = if (thumbIsCentered) 0.72f else 0.95f),
            radius = 2.6.dp.toPx(),
            center = thumbCenter
        )
    }
}

@Composable
fun VirtualControlsEditorScreen(
    settings: VirtualControlsSettings,
    onSettingsChange: (VirtualControlsSettings) -> Unit,
    onBack: () -> Unit
) {
    BackHandler(onBack = onBack)
    var selectedName by rememberSaveable { mutableStateOf(VirtualControlGroup.DPAD.name) }
    val selectedGroup = VirtualControlGroup.valueOf(selectedName)
    val placement = settings.placements[selectedGroup]
        ?: VirtualControlsDefaults.placements(settings.profile).getValue(selectedGroup)
    val defaultPlacements = VirtualControlsDefaults.placements(settings.profile)
    val bothAnalogSticksVisible = listOf(
        VirtualControlGroup.LEFT_STICK,
        VirtualControlGroup.RIGHT_STICK
    ).all { group ->
        (settings.placements[group] ?: defaultPlacements.getValue(group)).visible
    }
    val selectedStickSettings = when (selectedGroup) {
        VirtualControlGroup.LEFT_STICK -> settings.leftStick
        VirtualControlGroup.RIGHT_STICK -> settings.rightStick
        else -> null
    }

    fun updateSelectedStickSettings(value: AnalogStickSettings) {
        val safe = VirtualControlsDefaults.sanitize(value)
        when (selectedGroup) {
            VirtualControlGroup.LEFT_STICK -> onSettingsChange(settings.copy(leftStick = safe))
            VirtualControlGroup.RIGHT_STICK -> onSettingsChange(settings.copy(rightStick = safe))
            else -> Unit
        }
    }

    Column(
        Modifier
            .fillMaxSize()
            .background(Ps2Colors.Void)
            .padding(16.dp)
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(
                    "CONTROLES VIRTUAIS",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Display,
                        fontSize = 15.sp,
                        letterSpacing = 2.2.sp,
                        color = Ps2Colors.TextPrimary
                    )
                )
                Text(
                    "Monte o layout do seu jeito. As alterações ficam salvas no aparelho.",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontSize = 12.sp,
                        color = Ps2Colors.TextSecondary
                    )
                )
            }
            Ps2PillButton("SALVAR E VOLTAR", onClick = onBack)
        }

        Spacer(Modifier.height(12.dp))

        Row(
            Modifier.weight(1f).fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(16.dp)
        ) {
            Column(Modifier.weight(1f).fillMaxHeight()) {
                Row(
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    VirtualProfileChip(
                        "CLÁSSICO",
                        settings.profile == VirtualControlsProfile.CLASSIC
                    ) {
                        onSettingsChange(VirtualControlsDefaults.withProfile(settings, VirtualControlsProfile.CLASSIC))
                    }
                    VirtualProfileChip(
                        "COMPACTO",
                        settings.profile == VirtualControlsProfile.COMPACT
                    ) {
                        onSettingsChange(VirtualControlsDefaults.withProfile(settings, VirtualControlsProfile.COMPACT))
                    }
                    VirtualProfileChip(
                        "PERSONALIZADO",
                        settings.profile == VirtualControlsProfile.CUSTOM
                    ) {
                        onSettingsChange(VirtualControlsDefaults.withProfile(settings, VirtualControlsProfile.CUSTOM))
                    }
                    Spacer(Modifier.weight(1f))
                    Text(
                        "PRÉVIA INTERATIVA",
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Display,
                            fontSize = 8.sp,
                            letterSpacing = 1.1.sp,
                            color = Ps2Colors.Cyan
                        )
                    )
                }

                Spacer(Modifier.height(10.dp))

                VirtualControlsEditorPreview(
                    settings = settings,
                    selectedGroup = selectedGroup,
                    onSelectGroup = { selectedName = it.name },
                    onPlacementChange = { group, value ->
                        onSettingsChange(
                            VirtualControlsDefaults.updatePlacement(settings, group, value)
                        )
                    },
                    modifier = Modifier.weight(1f).fillMaxWidth()
                )

                Spacer(Modifier.height(7.dp))
                Text(
                    "Toque em um grupo para selecionar e arraste para reposicionar.",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontSize = 11.sp,
                        color = Ps2Colors.TextMuted
                    )
                )
            }

            Column(
                Modifier
                    .width(278.dp)
                    .fillMaxHeight()
                    .clip(RoundedCornerShape(18.dp))
                    .background(Color(0xFF071127))
                    .border(1.dp, Ps2Colors.GlassBorder, RoundedCornerShape(18.dp))
                    .padding(15.dp)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(
                    "AJUSTES GERAIS",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Display,
                        fontSize = 10.sp,
                        letterSpacing = 1.5.sp,
                        color = Ps2Colors.Cyan
                    )
                )

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "Mostrar controles na partida",
                        Modifier.weight(1f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Switch(
                        checked = settings.enabled,
                        onCheckedChange = { onSettingsChange(settings.copy(enabled = it)) },
                        colors = SwitchDefaults.colors(
                            checkedTrackColor = Ps2Colors.Cyan,
                            checkedThumbColor = Ps2Colors.Void
                        )
                    )
                }

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
                        Text(
                            "Exibir os dois analógicos",
                            style = TextStyle(
                                fontFamily = Ps2Fonts.Ui,
                                fontSize = 12.sp,
                                color = Ps2Colors.TextSecondary
                            )
                        )
                        Text(
                            "Reativa os dois lados sem redefinir o layout.",
                            style = TextStyle(
                                fontFamily = Ps2Fonts.Ui,
                                fontSize = 10.sp,
                                color = Ps2Colors.TextMuted
                            )
                        )
                    }
                    Switch(
                        checked = bothAnalogSticksVisible,
                        onCheckedChange = {
                            onSettingsChange(
                                VirtualControlsDefaults.setAnalogSticksVisible(settings, it)
                            )
                        },
                        colors = SwitchDefaults.colors(
                            checkedTrackColor = Ps2Colors.Cyan,
                            checkedThumbColor = Ps2Colors.Void
                        )
                    )
                }

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "Ocultar por inatividade",
                        Modifier.weight(1f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Switch(
                        checked = settings.autoHideDelaySeconds > 0,
                        onCheckedChange = {
                            onSettingsChange(
                                settings.copy(
                                    autoHideDelaySeconds = if (it) 10 else 0
                                )
                            )
                        },
                        colors = SwitchDefaults.colors(
                            checkedTrackColor = Ps2Colors.Cyan,
                            checkedThumbColor = Ps2Colors.Void
                        )
                    )
                }

                if (settings.autoHideDelaySeconds > 0) {
                    val autoHideSeconds = VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(
                        settings.autoHideDelaySeconds
                    )
                    Text(
                        "Tempo até ocultar  " + autoHideSeconds + "s",
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Slider(
                        value = autoHideSeconds.toFloat(),
                        onValueChange = {
                            onSettingsChange(
                                settings.copy(autoHideDelaySeconds = it.roundToInt())
                            )
                        },
                        valueRange = 3f..30f,
                        steps = 26
                    )
                }

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "Vibração do controle",
                        Modifier.weight(1f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Switch(
                        checked = settings.rumbleEnabled,
                        onCheckedChange = { onSettingsChange(settings.copy(rumbleEnabled = it)) },
                        colors = SwitchDefaults.colors(
                            checkedTrackColor = Ps2Colors.Cyan,
                            checkedThumbColor = Ps2Colors.Void
                        )
                    )
                }
                Text(
                    "Vibra o controle quando o Android oferece esse recurso; caso contrário, usa a vibração do aparelho.",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontSize = 10.sp,
                        color = Ps2Colors.TextMuted
                    )
                )

                Spacer(Modifier.height(8.dp))

                Text(
                    "AJUSTES DO GRUPO",
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Display,
                        fontSize = 10.sp,
                        letterSpacing = 1.5.sp,
                        color = Ps2Colors.Cyan
                    )
                )
                Text(
                    selectedGroup.label,
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontWeight = FontWeight.SemiBold,
                        fontSize = 18.sp,
                        color = Ps2Colors.TextPrimary
                    )
                )

                if (selectedGroup == VirtualControlGroup.DPAD) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(
                            "Deslizar entre direções",
                            Modifier.weight(1f),
                            style = TextStyle(
                                fontFamily = Ps2Fonts.Ui,
                                fontSize = 12.sp,
                                color = Ps2Colors.TextSecondary
                            )
                        )
                        Switch(
                            checked = settings.dpadGlideEnabled,
                            onCheckedChange = {
                                onSettingsChange(settings.copy(dpadGlideEnabled = it))
                            },
                            colors = SwitchDefaults.colors(
                                checkedTrackColor = Ps2Colors.Cyan,
                                checkedThumbColor = Ps2Colors.Void
                            )
                        )
                    }
                }

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "Exibir este grupo",
                        Modifier.weight(1f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Switch(
                        checked = placement.visible,
                        onCheckedChange = {
                            onSettingsChange(
                                VirtualControlsDefaults.updatePlacement(
                                    settings, selectedGroup, placement.copy(visible = it)
                                )
                            )
                        },
                        colors = SwitchDefaults.colors(
                            checkedTrackColor = Ps2Colors.Cyan,
                            checkedThumbColor = Ps2Colors.Void
                        )
                    )
                }

                Text(
                    "Tamanho  " + String.format("%.0f%%", placement.scale * 100f),
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontSize = 12.sp,
                        color = Ps2Colors.TextSecondary
                    )
                )
                Slider(
                    value = placement.scale,
                    onValueChange = {
                        onSettingsChange(
                            VirtualControlsDefaults.updatePlacement(
                                settings, selectedGroup, placement.copy(scale = it)
                            )
                        )
                    },
                    valueRange = 0.65f..1.35f
                )

                Text(
                    "Opacidade  " + String.format("%.0f%%", placement.opacity * 100f),
                    style = TextStyle(
                        fontFamily = Ps2Fonts.Ui,
                        fontSize = 12.sp,
                        color = Ps2Colors.TextSecondary
                    )
                )
                Slider(
                    value = placement.opacity,
                    onValueChange = {
                        onSettingsChange(
                            VirtualControlsDefaults.updatePlacement(
                                settings, selectedGroup, placement.copy(opacity = it)
                            )
                        )
                    },
                    valueRange = 0.20f..1f
                )

                selectedStickSettings?.let { stick ->
                    Text(
                        "ZONA MORTA  " + String.format("%.0f%%", stick.deadzone * 100f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Slider(
                        value = stick.deadzone,
                        onValueChange = { updateSelectedStickSettings(stick.copy(deadzone = it)) },
                        valueRange = 0.05f..0.45f
                    )

                    Text(
                        "SENSIBILIDADE  " + String.format("%.0f%%", stick.sensitivity * 100f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Slider(
                        value = stick.sensitivity,
                        onValueChange = { updateSelectedStickSettings(stick.copy(sensitivity = it)) },
                        valueRange = 0.5f..2f
                    )

                    Text(
                        "CORREÇÃO DO CENTRO X  " + String.format("%+.0f%%", stick.centerX * 100f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Slider(
                        value = stick.centerX,
                        onValueChange = { updateSelectedStickSettings(stick.copy(centerX = it)) },
                        valueRange = -0.20f..0.20f
                    )

                    Text(
                        "CORREÇÃO DO CENTRO Y  " + String.format("%+.0f%%", stick.centerY * 100f),
                        style = TextStyle(
                            fontFamily = Ps2Fonts.Ui,
                            fontSize = 12.sp,
                            color = Ps2Colors.TextSecondary
                        )
                    )
                    Slider(
                        value = stick.centerY,
                        onValueChange = { updateSelectedStickSettings(stick.copy(centerY = it)) },
                        valueRange = -0.20f..0.20f
                    )
                }

                Spacer(Modifier.height(8.dp))

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Ps2PillButton(
                        "RESTAURAR GRUPO",
                        onClick = {
                            onSettingsChange(
                                VirtualControlsDefaults.resetGroupPlacement(
                                    settings,
                                    selectedGroup
                                )
                            )
                        },
                        modifier = Modifier.weight(1f),
                        primary = false
                    )
                    selectedStickSettings?.let {
                        Ps2PillButton(
                            "ZERAR ANALÓGICO",
                            onClick = {
                                updateSelectedStickSettings(AnalogStickSettings())
                            },
                            modifier = Modifier.weight(1f),
                            primary = false
                        )
                    }
                }

                Ps2PillButton(
                    "RESTAURAR LAYOUT",
                    onClick = {
                        val defaults = VirtualControlsDefaults.create(VirtualControlsProfile.CLASSIC)
                        onSettingsChange(
                            defaults.copy(
                                enabled = settings.enabled,
                                dpadGlideEnabled = settings.dpadGlideEnabled,
                                autoHideDelaySeconds = settings.autoHideDelaySeconds,
                                rumbleEnabled = settings.rumbleEnabled,
                                leftStick = settings.leftStick,
                                rightStick = settings.rightStick
                            )
                        )
                    },
                    modifier = Modifier.fillMaxWidth(),
                    primary = false
                )
            }
        }
    }
}

@Composable
private fun VirtualProfileChip(
    label: String,
    selected: Boolean,
    onClick: () -> Unit
) {
    val shape = RoundedCornerShape(50)
    Row(
        Modifier
            .clip(shape)
            .background(if (selected) Ps2Colors.GlassStrong else Color.Transparent)
            .border(1.dp, if (selected) Ps2Colors.Cyan else Ps2Colors.GlassBorder, shape)
            .clickable(onClick = onClick)
            .padding(horizontal = 11.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(
            label,
            style = TextStyle(
                fontFamily = Ps2Fonts.Display,
                fontSize = 8.sp,
                letterSpacing = 0.7.sp,
                color = if (selected) Ps2Colors.TextPrimary else Ps2Colors.TextMuted
            )
        )
    }
}

@Composable
private fun VirtualControlsEditorPreview(
    settings: VirtualControlsSettings,
    selectedGroup: VirtualControlGroup,
    onSelectGroup: (VirtualControlGroup) -> Unit,
    onPlacementChange: (VirtualControlGroup, VirtualControlPlacement) -> Unit,
    modifier: Modifier = Modifier
) {
    BoxWithConstraints(
        modifier
            .clip(RoundedCornerShape(16.dp))
            .background(Color(0xFF030916))
            .border(1.dp, Ps2Colors.GlassBorder, RoundedCornerShape(16.dp))
    ) {
        val density = LocalDensity.current
        val availableWidth = with(density) { maxWidth.toPx() }
        val availableHeight = with(density) { maxHeight.toPx() }

        Canvas(Modifier.fillMaxSize()) {
            val center = Offset(size.width / 2f, size.height / 2f)
            drawCircle(
                Color(0x120E5D98),
                radius = size.minDimension * 0.65f,
                center = center
            )
            drawLine(
                Color.White.copy(alpha = 0.035f),
                Offset(size.width / 2f, 0f),
                Offset(size.width / 2f, size.height),
                strokeWidth = 1.dp.toPx()
            )
        }

        VirtualControlGroup.entries.forEach { group ->
            val placement = settings.placements[group]
                ?: VirtualControlsDefaults.placements(settings.profile).getValue(group)
            val previewScale = minOf(
                availableWidth / with(density) { 800.dp.toPx() },
                availableHeight / with(density) { 360.dp.toPx() }
            ).coerceIn(0.42f, 1f)
            val baseWidthPx = with(density) { group.widthDp.dp.toPx() }
            val baseHeightPx = with(density) { group.heightDp.dp.toPx() }
            val visualScale = placement.scale * previewScale
            val visualWidthPx = baseWidthPx * visualScale
            val visualHeightPx = baseHeightPx * visualScale
            val visualLeft = (availableWidth * placement.x - visualWidthPx / 2f)
                .coerceIn(0f, (availableWidth - visualWidthPx).coerceAtLeast(0f))
            val visualTop = (availableHeight * placement.y - visualHeightPx / 2f)
                .coerceIn(0f, (availableHeight - visualHeightPx).coerceAtLeast(0f))
            val left = visualLeft + (visualWidthPx - baseWidthPx) / 2f
            val top = visualTop + (visualHeightPx - baseHeightPx) / 2f
            val currentPlacement by rememberUpdatedState(placement)
            val placementChange by rememberUpdatedState(onPlacementChange)

            Box(
                Modifier
                    .offset { IntOffset(left.roundToInt(), top.roundToInt()) }
                    .size(group.widthDp.dp, group.heightDp.dp)
                    .graphicsLayer {
                        alpha = placement.opacity * if (placement.visible) 1f else 0.28f
                        scaleX = visualScale
                        scaleY = visualScale
                    }
                    .border(
                        if (group == selectedGroup) 2.dp else 1.dp,
                        if (group == selectedGroup) Ps2Colors.Cyan else Ps2Colors.GlassBorder,
                        RoundedCornerShape(12.dp)
                    )
                    .clickable { onSelectGroup(group) }
                    .pointerInput(group, availableWidth, availableHeight) {
                        detectDragGestures(
                            onDragStart = { onSelectGroup(group) },
                            onDrag = { change, dragAmount ->
                                change.consume()
                                val current = currentPlacement
                                placementChange(
                                    group,
                                    current.copy(
                                        x = (current.x + dragAmount.x / availableWidth).coerceIn(0.04f, 0.96f),
                                        y = (current.y + dragAmount.y / availableHeight).coerceIn(0.08f, 0.94f)
                                    )
                                )
                            }
                        )
                    }
            ) {
                ControlGroupContent(
                    group = group,
                    interactive = false,
                    modifier = Modifier.fillMaxSize(),
                    onPress = { _, _ -> },
                    onAxisMove = { _, _, _, _ -> }
                )
            }
        }
    }
}

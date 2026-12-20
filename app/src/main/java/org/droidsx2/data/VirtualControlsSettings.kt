package org.droidsx2.data

import android.content.Context
import org.json.JSONObject

enum class VirtualControlsProfile(val label: String) {
    CLASSIC("Clássico"),
    COMPACT("Compacto"),
    CUSTOM("Personalizado")
}

enum class VirtualControlGroup(
    val id: String,
    val label: String,
    val widthDp: Float,
    val heightDp: Float,
    val defaultX: Float,
    val defaultY: Float
) {
    DPAD("dpad", "Direcional", 116f, 116f, 0.10f, 0.70f),
    LEFT_STICK("left_stick", "Analógico esquerdo", 104f, 136f, 0.28f, 0.79f),
    RIGHT_STICK("right_stick", "Analógico direito", 104f, 136f, 0.72f, 0.79f),
    FACE_BUTTONS("face_buttons", "Botões de ação", 116f, 116f, 0.90f, 0.70f),
    LEFT_SHOULDERS("left_shoulders", "L2 / L1", 150f, 48f, 0.16f, 0.17f),
    RIGHT_SHOULDERS("right_shoulders", "R1 / R2", 150f, 48f, 0.84f, 0.17f),
    SYSTEM("system", "Select / Start", 140f, 48f, 0.50f, 0.91f)
}

data class VirtualControlPlacement(
    val x: Float,
    val y: Float,
    val scale: Float = 1f,
    val opacity: Float = 0.78f,
    val visible: Boolean = true
)

data class AnalogStickSettings(
    val deadzone: Float = 0.18f,
    val sensitivity: Float = 1f,
    val centerX: Float = 0f,
    val centerY: Float = 0f
)

data class VirtualControlsSettings(
    val enabled: Boolean = true,
    val dpadGlideEnabled: Boolean = true,
    val autoHideDelaySeconds: Int = 0,
    val rumbleEnabled: Boolean = false,
    val leftStick: AnalogStickSettings = AnalogStickSettings(),
    val rightStick: AnalogStickSettings = AnalogStickSettings(),
    val profile: VirtualControlsProfile = VirtualControlsProfile.CLASSIC,
    val placements: Map<VirtualControlGroup, VirtualControlPlacement> =
        VirtualControlsDefaults.placements(VirtualControlsProfile.CLASSIC)
)

object VirtualControlsDefaults {
    fun create(profile: VirtualControlsProfile = VirtualControlsProfile.CLASSIC): VirtualControlsSettings {
        return VirtualControlsSettings(
            enabled = true,
            profile = profile,
            placements = placements(profile)
        )
    }

    fun placements(profile: VirtualControlsProfile): Map<VirtualControlGroup, VirtualControlPlacement> {
        val compact = profile == VirtualControlsProfile.COMPACT
        val scale = if (compact) 0.82f else 1f
        val opacity = if (compact) 0.60f else 0.78f
        return VirtualControlGroup.entries.associateWith { group ->
            VirtualControlPlacement(
                x = group.defaultX,
                y = group.defaultY,
                scale = scale,
                opacity = opacity,
                visible = true
            )
        }
    }

    fun sanitizeAutoHideDelaySeconds(seconds: Int): Int =
        if (seconds <= 0) 0 else seconds.coerceIn(3, 30)

    fun withProfile(
        current: VirtualControlsSettings,
        profile: VirtualControlsProfile
    ): VirtualControlsSettings {
        return when (profile) {
            VirtualControlsProfile.CUSTOM -> current.copy(
                profile = profile,
                leftStick = sanitize(current.leftStick),
                rightStick = sanitize(current.rightStick)
            )
            else -> create(profile).copy(
                enabled = current.enabled,
                dpadGlideEnabled = current.dpadGlideEnabled,
                autoHideDelaySeconds = sanitizeAutoHideDelaySeconds(current.autoHideDelaySeconds),
                rumbleEnabled = current.rumbleEnabled,
                leftStick = sanitize(current.leftStick),
                rightStick = sanitize(current.rightStick)
            )
        }
    }

    fun updatePlacement(
        current: VirtualControlsSettings,
        group: VirtualControlGroup,
        placement: VirtualControlPlacement
    ): VirtualControlsSettings {
        return current.copy(
            profile = VirtualControlsProfile.CUSTOM,
            placements = current.placements + (group to sanitize(placement))
        )
    }

    fun sanitize(settings: AnalogStickSettings): AnalogStickSettings {
        return settings.copy(
            deadzone = settings.deadzone.takeIf { it.isFinite() }?.coerceIn(0.05f, 0.45f) ?: 0.18f,
            sensitivity = settings.sensitivity.takeIf { it.isFinite() }?.coerceIn(0.5f, 2f) ?: 1f,
            centerX = settings.centerX.takeIf { it.isFinite() }?.coerceIn(-0.20f, 0.20f) ?: 0f,
            centerY = settings.centerY.takeIf { it.isFinite() }?.coerceIn(-0.20f, 0.20f) ?: 0f
        )
    }

    fun sanitize(placement: VirtualControlPlacement): VirtualControlPlacement {
        return placement.copy(
            x = placement.x.takeIf { it.isFinite() }?.coerceIn(0.04f, 0.96f) ?: 0.5f,
            y = placement.y.takeIf { it.isFinite() }?.coerceIn(0.08f, 0.94f) ?: 0.5f,
            scale = placement.scale.takeIf { it.isFinite() }?.coerceIn(0.65f, 1.35f) ?: 1f,
            opacity = placement.opacity.takeIf { it.isFinite() }?.coerceIn(0.20f, 1f) ?: 0.78f
        )
    }
}

/** Stores layouts in app-private preferences; no account or network is required. */
class VirtualControlsSettingsStore(context: Context) {
    private val preferences = context.applicationContext
        .getSharedPreferences("droidsx2", Context.MODE_PRIVATE)

    fun load(): VirtualControlsSettings {
        val raw = preferences.getString(KEY, null) ?: return VirtualControlsDefaults.create()
        return runCatching {
            val root = JSONObject(raw)
            val profile = runCatching {
                VirtualControlsProfile.valueOf(root.optString("profile", "CLASSIC"))
            }.getOrDefault(VirtualControlsProfile.CLASSIC)
            val fallback = VirtualControlsDefaults.placements(profile)
            val objectByGroup = root.optJSONObject("placements")
            val placements = VirtualControlGroup.entries.associateWith { group ->
                val item = objectByGroup?.optJSONObject(group.id)
                if (item == null) {
                    fallback.getValue(group)
                } else {
                    VirtualControlsDefaults.sanitize(
                        VirtualControlPlacement(
                            x = item.optDouble("x", group.defaultX.toDouble()).toFloat(),
                            y = item.optDouble("y", group.defaultY.toDouble()).toFloat(),
                            scale = item.optDouble("scale", 1.0).toFloat(),
                            opacity = item.optDouble("opacity", 0.78).toFloat(),
                            visible = item.optBoolean("visible", true)
                        )
                    )
                }
            }
            VirtualControlsSettings(
                enabled = root.optBoolean("enabled", true),
                dpadGlideEnabled = root.optBoolean("dpadGlideEnabled", true),
                autoHideDelaySeconds = VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(
                    root.optInt("autoHideDelaySeconds", 0)
                ),
                rumbleEnabled = root.optBoolean("rumbleEnabled", false),
                leftStick = readStickSettings(root.optJSONObject("leftStick")),
                rightStick = readStickSettings(root.optJSONObject("rightStick")),
                profile = profile,
                placements = placements
            )
        }.getOrDefault(VirtualControlsDefaults.create())
    }

    fun save(settings: VirtualControlsSettings) {
        val placements = JSONObject()
        VirtualControlGroup.entries.forEach { group ->
            val placement = settings.placements[group]
                ?: VirtualControlsDefaults.placements(settings.profile).getValue(group)
            placements.put(
                group.id,
                JSONObject()
                    .put("x", placement.x)
                    .put("y", placement.y)
                    .put("scale", placement.scale)
                    .put("opacity", placement.opacity)
                    .put("visible", placement.visible)
            )
        }
        val root = JSONObject()
            .put("enabled", settings.enabled)
            .put("dpadGlideEnabled", settings.dpadGlideEnabled)
            .put(
                "autoHideDelaySeconds",
                VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(settings.autoHideDelaySeconds)
            )
            .put("rumbleEnabled", settings.rumbleEnabled)
            .put("leftStick", writeStickSettings(settings.leftStick))
            .put("rightStick", writeStickSettings(settings.rightStick))
            .put("profile", settings.profile.name)
            .put("placements", placements)
        preferences.edit().putString(KEY, root.toString()).apply()
    }

    private fun readStickSettings(value: JSONObject?): AnalogStickSettings {
        if (value == null) return AnalogStickSettings()
        return VirtualControlsDefaults.sanitize(
            AnalogStickSettings(
                deadzone = value.optDouble("deadzone", 0.18).toFloat(),
                sensitivity = value.optDouble("sensitivity", 1.0).toFloat(),
                centerX = value.optDouble("centerX", 0.0).toFloat(),
                centerY = value.optDouble("centerY", 0.0).toFloat()
            )
        )
    }

    private fun writeStickSettings(settings: AnalogStickSettings): JSONObject {
        val safe = VirtualControlsDefaults.sanitize(settings)
        return JSONObject()
            .put("deadzone", safe.deadzone)
            .put("sensitivity", safe.sensitivity)
            .put("centerX", safe.centerX)
            .put("centerY", safe.centerY)
    }

    private companion object {
        const val KEY = "virtual_controls_v1"
    }
}

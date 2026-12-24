package org.droidsx2.data

import android.content.Context
import java.util.Locale

internal data class GamePerformanceIniEntry(
    val section: String,
    val key: String,
    val value: String
)

/**
 * Safe, sparse per-game CPU options. Values map to the upstream PCSX2 INI contract.
 *
 * Thread choices are Auto=0, On=1, Off=2. Auto is recommended: the native IOP
 * scheduler still refuses threaded execution when the host or the current VM
 * cannot safely support it.
 */
internal data class GamePerformanceSettings(
    val iopThreadChoice: Int = THREAD_AUTO,
    val vu1ThreadChoice: Int = THREAD_AUTO,
    val vuAot: Boolean = true
) {
    fun normalized(): GamePerformanceSettings = copy(
        iopThreadChoice = normalizeThreadChoice(iopThreadChoice),
        vu1ThreadChoice = normalizeThreadChoice(vu1ThreadChoice)
    )

    fun toIniEntries(): List<GamePerformanceIniEntry> {
        val safe = normalized()
        return listOf(
            GamePerformanceIniEntry(
                section = "EmuCore/Speedhacks",
                key = "IOPThreadChoice",
                value = safe.iopThreadChoice.toString()
            ),
            GamePerformanceIniEntry(
                section = "EmuCore/Speedhacks",
                key = "VU1ThreadChoice",
                value = safe.vu1ThreadChoice.toString()
            ),
            GamePerformanceIniEntry(
                section = "EmuCore/CPU/Recompiler",
                key = "EnableVUAot",
                value = safe.vuAot.toString()
            )
        )
    }

    companion object {
        const val THREAD_AUTO = 0
        const val THREAD_ON = 1
        const val THREAD_OFF = 2

        fun normalizeThreadChoice(value: Int): Int =
            value.takeIf { it in THREAD_AUTO..THREAD_OFF } ?: THREAD_AUTO
    }
}

/**
 * Stores options separately from the game library. A serial is used instead of
 * a filename because regional/revision naming in filenames is not reliable.
 * A missing record means "use the core defaults", not a forced global setting.
 */
internal class GamePerformanceSettingsStore(context: Context) {
    private val preferences = context.applicationContext
        .getSharedPreferences(PREFERENCES_NAME, Context.MODE_PRIVATE)

    fun load(serial: String): GamePerformanceSettings? {
        val prefix = keyPrefix(serial) ?: return null
        if (!preferences.getBoolean(prefix + KEY_CONFIGURED, false)) return null

        return runCatching {
            GamePerformanceSettings(
                iopThreadChoice = GamePerformanceSettings.normalizeThreadChoice(
                    preferences.getInt(prefix + KEY_IOP_THREAD, GamePerformanceSettings.THREAD_AUTO)
                ),
                vu1ThreadChoice = GamePerformanceSettings.normalizeThreadChoice(
                    preferences.getInt(prefix + KEY_VU1_THREAD, GamePerformanceSettings.THREAD_AUTO)
                ),
                vuAot = preferences.getBoolean(prefix + KEY_VU_AOT, true)
            )
        }.getOrDefault(GamePerformanceSettings())
    }

    fun save(serial: String, settings: GamePerformanceSettings) {
        val prefix = keyPrefix(serial)
            ?: throw IllegalArgumentException("O serial do jogo está vazio ou inválido.")
        val safe = settings.normalized()
        preferences.edit()
            .putBoolean(prefix + KEY_CONFIGURED, true)
            .putInt(prefix + KEY_IOP_THREAD, safe.iopThreadChoice)
            .putInt(prefix + KEY_VU1_THREAD, safe.vu1ThreadChoice)
            .putBoolean(prefix + KEY_VU_AOT, safe.vuAot)
            .apply()
    }

    private fun keyPrefix(serial: String): String? {
        val normalized = serial.trim().uppercase(Locale.ROOT)
            .filter { it.isLetterOrDigit() || it == '-' || it == '_' }
        if (normalized.isEmpty()) return null
        return "game.performance.$normalized."
    }

    private companion object {
        const val PREFERENCES_NAME = "droidsx2"
        const val KEY_CONFIGURED = "configured"
        const val KEY_IOP_THREAD = "iop_thread"
        const val KEY_VU1_THREAD = "vu1_thread"
        const val KEY_VU_AOT = "vu_aot"
    }
}

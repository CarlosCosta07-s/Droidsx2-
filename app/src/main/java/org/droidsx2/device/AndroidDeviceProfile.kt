// SPDX-License-Identifier: GPL-3.0-or-later
//
// Adapted from ARMSX2 platforms/android/app/src/main/java/com/armsx2/DeviceTier.kt
// at ARMSX2/ARMSX2 revision 82ebc6e67e0362784e031b786cef1c755de454fb.
// The corresponding upstream file history identifies Brian Degenhardt as the
// author/committer of the version used. See docs/UPSTREAM_CODE_IMPORTS.md.

package org.droidsx2.device

import android.app.ActivityManager
import android.content.Context
import android.os.Build
import java.util.Locale

/**
 * Read-only Android hardware snapshot for diagnostics and later performance tuning.
 *
 * Adapted from ARMSX2's DeviceTier.kt. The upstream low-end heuristic is
 * intentionally not carried over: CPU count and total RAM are diagnostics,
 * not a PS2 performance benchmark and must not impose limits on this device.
 */
data class AndroidDeviceProfile(
    val socOrHardware: String,
    val processorCount: Int,
    val totalMemoryBytes: Long?,
    val lowRamDevice: Boolean?,
    val apiLevel: Int
) {
    fun summary(): String {
        val deviceName = socOrHardware.takeIf { it.isNotBlank() } ?: "desconhecido"
        val cores = processorCount.coerceIn(1, MAX_PROCESSORS)
        val coreLabel = if (cores == 1) "núcleo" else "núcleos"
        val memory = totalMemoryBytes
            ?.takeIf { it > 0L }
            ?.let { bytes -> String.format(Locale.getDefault(), "%.1f GB RAM", bytes / BYTES_PER_GB) }
            ?: "RAM indisponível"
        val ramClass = when (lowRamDevice) {
            true -> "Android sinaliza pouca RAM"
            false -> "RAM padrão"
            null -> "classe de RAM desconhecida"
        }
        return "$deviceName · $cores $coreLabel · $memory · $ramClass · Android API $apiLevel"
    }

    companion object {
        private const val MAX_PROCESSORS = 64
        private const val BYTES_PER_GB = 1_000_000_000.0

        /**
         * Collects only public Android properties. All probes are best-effort:
         * unavailable data is marked unknown instead of being guessed.
         */
        fun read(context: Context): AndroidDeviceProfile {
            val appContext = context.applicationContext
            val activityManager = runCatching {
                appContext.getSystemService(Context.ACTIVITY_SERVICE) as? ActivityManager
            }.getOrNull()

            val totalMemory = activityManager?.let { manager ->
                runCatching {
                    val info = ActivityManager.MemoryInfo()
                    manager.getMemoryInfo(info)
                    info.totalMem.takeIf { it > 0L }
                }.getOrNull()
            }
            val lowRam = activityManager?.let { manager ->
                runCatching { manager.isLowRamDevice }.getOrNull()
            }

            val socOrHardware = runCatching {
                val soc = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                    Build.SOC_MODEL
                } else {
                    null
                }
                soc?.takeIf { it.isNotBlank() }
                    ?: Build.HARDWARE.takeIf { it.isNotBlank() }
                    ?: Build.DEVICE.takeIf { it.isNotBlank() }
                    ?: "desconhecido"
            }.getOrDefault("desconhecido")

            val processorCount = runCatching {
                Runtime.getRuntime().availableProcessors().coerceIn(1, MAX_PROCESSORS)
            }.getOrDefault(1)

            return AndroidDeviceProfile(
                socOrHardware = socOrHardware,
                processorCount = processorCount,
                totalMemoryBytes = totalMemory,
                lowRamDevice = lowRam,
                apiLevel = Build.VERSION.SDK_INT
            )
        }
    }
}

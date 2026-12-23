package org.droidsx2.engine

import kr.co.iefriends.pcsx2.NativeApp
import org.json.JSONObject
import java.util.Locale

/**
 * On-demand snapshot of Android CPU/GPU clocks and thermal zones.
 *
 * This reads sysfs through the native host and is intentionally not polled
 * during gameplay. Missing vendor nodes remain unknown instead of being guessed.
 */
internal data class AndroidPowerSnapshot(
    val cpuCurrentMhz: Long?,
    val cpuPolicyMaxMhz: Long?,
    val gpuCurrentMhz: Long?,
    val gpuSource: String?,
    val hottestThermalZone: String?,
    val hottestTemperatureC: Double?,
    val threadPlacement: String?
) {
    fun displayText(): String = buildString {
        append("CPU (maior clock observado): ")
        append(cpuCurrentMhz?.let { "$it MHz" } ?: "indisponível")
        append("\nLimite de política observado: ")
        append(cpuPolicyMaxMhz?.let { "$it MHz" } ?: "indisponível")
        append("\nGPU: ")
        append(gpuCurrentMhz?.let { "$it MHz" } ?: "indisponível")
        gpuSource?.takeIf { it.isNotBlank() }?.let { append(" ($it)") }
        append("\nZona térmica mais quente: ")
        append(
            if (hottestTemperatureC != null && hottestThermalZone != null) {
                "$hottestThermalZone · ${String.format(Locale.US, "%.1f", hottestTemperatureC)} °C"
            } else {
                "indisponível"
            }
        )
        append("\nPosicionamento de threads: ")
        append(threadPlacement?.takeIf { it.isNotBlank() } ?: "indisponível")
        append("\n\nOs clocks são uma amostra instantânea, não uso médio nem garantia de desempenho.")
    }

    companion object {
        fun read(): AndroidPowerSnapshot? {
            val encoded = runCatching { NativeApp.getPowerSnapshot() }.getOrNull()
                ?.takeIf { it.isNotBlank() }
                ?: return null
            return runCatching {
                val root = JSONObject(encoded)
                if (!root.optBoolean("supported", false)) return@runCatching null

                var maximumCurrentCpuKhz: Long? = null
                var maximumPolicyCpuKhz: Long? = null
                val cpu = root.optJSONArray("cpu")
                if (cpu != null) {
                    for (index in 0 until cpu.length()) {
                        val core = cpu.optJSONObject(index) ?: continue
                        maximumCurrentCpuKhz = maxNullable(
                            maximumCurrentCpuKhz,
                            core.positiveLongOrNull("cur_khz")
                        )
                        maximumPolicyCpuKhz = maxNullable(
                            maximumPolicyCpuKhz,
                            core.positiveLongOrNull("policy_max_khz")
                                ?: core.positiveLongOrNull("max_khz")
                        )
                    }
                }

                val gpu = root.optJSONObject("gpu")
                val gpuCurrentKhz = gpu?.positiveLongOrNull("cur_khz")
                    ?: gpu?.positiveLongOrNull("devfreq_cur_khz")
                val gpuSource = gpu?.optString("source")
                    ?.takeIf { !it.isNullOrBlank() && it != "null" }

                var hottestZone: String? = null
                var hottestTemperature: Double? = null
                val thermal = root.optJSONArray("thermal")
                if (thermal != null) {
                    for (index in 0 until thermal.length()) {
                        val zone = thermal.optJSONObject(index) ?: continue
                        val celsius = zone.optDouble("c", Double.NaN)
                        if (celsius.isFinite() &&
                            (hottestTemperature == null || celsius > hottestTemperature)
                        ) {
                            hottestTemperature = celsius
                            hottestZone = zone.optString("type")
                                .takeIf { it.isNotBlank() && it != "null" }
                        }
                    }
                }

                AndroidPowerSnapshot(
                    cpuCurrentMhz = maximumCurrentCpuKhz?.div(1000L),
                    cpuPolicyMaxMhz = maximumPolicyCpuKhz?.div(1000L),
                    gpuCurrentMhz = gpuCurrentKhz?.div(1000L),
                    gpuSource = gpuSource,
                    hottestThermalZone = hottestZone,
                    hottestTemperatureC = hottestTemperature,
                    threadPlacement = root.optString("placement")
                        .takeIf { it.isNotBlank() && it != "null" }
                )
            }.getOrNull()
        }

        private fun JSONObject.positiveLongOrNull(key: String): Long? {
            if (isNull(key)) return null
            val value = optLong(key, -1L)
            return value.takeIf { it > 0L }
        }

        private fun maxNullable(current: Long?, candidate: Long?): Long? = when {
            current == null -> candidate
            candidate == null -> current
            else -> maxOf(current, candidate)
        }
    }
}

package org.droidsx2.engine

import kr.co.iefriends.pcsx2.NativeApp
import org.json.JSONObject

/**
 * One coherent sample of the active native VM's performance counters.
 *
 * Values are read from the backend's existing PerformanceMetrics snapshot;
 * a missing GPU timer remains null instead of being displayed as zero.
 */
internal data class AndroidPerformanceSnapshot(
    val fps: Float,
    val speedPercent: Float,
    val eePercent: Float,
    val gsPercent: Float,
    val gsBackPercent: Float?,
    val vuPercent: Float,
    val iopPercent: Float?,
    val gpuPercent: Float?,
    val averageFrameTimeMs: Float
) {
    companion object {
        fun read(): AndroidPerformanceSnapshot? {
            val encoded = runCatching { NativeApp.getPerfSnapshot() }.getOrNull()
                ?.takeIf { it.isNotBlank() }
                ?: return null

            return runCatching {
                val json = JSONObject(encoded)
                if (!json.optBoolean("valid", false)) {
                    return@runCatching null
                }

                AndroidPerformanceSnapshot(
                    fps = json.finiteFloat("fps") ?: return@runCatching null,
                    speedPercent = json.finiteFloat("speed_percent") ?: 0f,
                    eePercent = json.finiteFloat("ee_percent") ?: 0f,
                    gsPercent = json.finiteFloat("gs_percent") ?: 0f,
                    gsBackPercent = json.finiteFloat("gs_back_percent"),
                    vuPercent = json.finiteFloat("vu_percent") ?: 0f,
                    iopPercent = json.finiteFloat("iop_percent"),
                    gpuPercent = json.finiteFloat("gpu_percent"),
                    averageFrameTimeMs = json.finiteFloat("frame_ms_avg") ?: 0f
                )
            }.getOrNull()
        }

        private fun JSONObject.finiteFloat(key: String): Float? {
            if (isNull(key)) return null
            val value = optDouble(key, Double.NaN)
            return value.takeIf { it.isFinite() }?.toFloat()
        }
    }
}

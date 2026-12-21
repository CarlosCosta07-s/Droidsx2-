package org.droidsx2.engine

/**
 * Combines physical controller input by device so disconnecting one pad cannot
 * leave its buttons stuck or release a button still held by another pad.
 */
internal class AndroidControllerInputState(
    private val maximumPressure: Int = 32767
) {
    private val digitalByDevice = mutableMapOf<Int, MutableSet<Int>>()
    private val analogByDevice = mutableMapOf<Int, MutableMap<Int, Int>>()
    private val reportedPressure = mutableMapOf<Int, Int>()

    internal data class Change(val key: Int, val pressure: Int)

    fun setDigital(deviceId: Int, key: Int, pressed: Boolean): Change? {
        val keys = digitalByDevice.getOrPut(deviceId) { mutableSetOf() }
        if (pressed) {
            keys.add(key)
        } else {
            keys.remove(key)
            if (keys.isEmpty()) digitalByDevice.remove(deviceId)
        }
        return publish(key)
    }

    fun setAnalog(deviceId: Int, key: Int, pressure: Int): Change? {
        val safePressure = pressure.coerceIn(0, maximumPressure)
        if (safePressure > 0) {
            analogByDevice.getOrPut(deviceId) { mutableMapOf() }[key] = safePressure
        } else {
            analogByDevice[deviceId]?.let { inputs ->
                inputs.remove(key)
                if (inputs.isEmpty()) analogByDevice.remove(deviceId)
            }
        }
        return publish(key)
    }

    fun removeDevice(deviceId: Int): List<Change> {
        val affectedKeys = buildSet {
            addAll(digitalByDevice.remove(deviceId).orEmpty())
            addAll(analogByDevice.remove(deviceId)?.keys.orEmpty())
        }
        return affectedKeys.mapNotNull(::publish)
    }

    fun clear(): List<Change> {
        val affectedKeys = buildSet {
            addAll(reportedPressure.keys)
            digitalByDevice.values.forEach { addAll(it) }
            analogByDevice.values.forEach { addAll(it.keys) }
        }
        digitalByDevice.clear()
        analogByDevice.clear()
        return affectedKeys.mapNotNull(::publish)
    }

    private fun publish(key: Int): Change? {
        val digitallyPressed = digitalByDevice.values.any { key in it }
        val analogPressure = analogByDevice.values.maxOfOrNull { it[key] ?: 0 } ?: 0
        val pressure = if (digitallyPressed) maximumPressure else analogPressure

        if ((reportedPressure[key] ?: 0) == pressure) return null
        if (pressure > 0) {
            reportedPressure[key] = pressure
        } else {
            reportedPressure.remove(key)
        }
        return Change(key, pressure)
    }
}

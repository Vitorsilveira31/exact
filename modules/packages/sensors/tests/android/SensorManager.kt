package android.hardware

class Sensor {
    companion object { const val TYPE_HINGE_ANGLE = 36 }
}

class SensorEvent(@JvmField val values: FloatArray)

interface SensorEventListener {
    fun onSensorChanged(event: SensorEvent)
    fun onAccuracyChanged(sensor: Sensor, accuracy: Int)
}

/** A reading arrives when the check sends it, also at a listener that has just left. */
class SensorManager {
    companion object { const val SENSOR_DELAY_GAME = 1 }

    var hinge: Sensor? = Sensor()
    var starts = true
    val listeners = mutableListOf<SensorEventListener>()

    fun getDefaultSensor(type: Int): Sensor? = hinge.also { check(type == Sensor.TYPE_HINGE_ANGLE) }
    fun registerListener(listener: SensorEventListener, sensor: Sensor, period: Int): Boolean {
        check(sensor === hinge && listener !in listeners)
        if (starts) listeners.add(listener)
        return starts
    }
    fun unregisterListener(listener: SensorEventListener) { listeners.remove(listener) }
}

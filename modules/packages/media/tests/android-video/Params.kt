package android.hardware.camera2.params

import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CaptureRequest
import android.util.Size
import android.view.Surface
import java.util.concurrent.Executor

class StreamConfigurationMap(private val sizes: Array<Size>?) {
    fun getOutputSizes(format: Int) = arrayOf(
        Size(4200, 2900), Size(4096, 3074), Size(4000, 3000), Size(1280, 720),
    )
    fun getOutputSizes(type: Class<*>) = sizes ?: emptyArray()
}

class OutputConfiguration(val surface: Surface)

class SessionConfiguration(
    type: Int, val outputs: List<OutputConfiguration>, val executor: Executor, val callback: CameraCaptureSession.StateCallback,
) {
    companion object { const val SESSION_REGULAR = 0 }

    var sessionParameters: CaptureRequest? = null
}

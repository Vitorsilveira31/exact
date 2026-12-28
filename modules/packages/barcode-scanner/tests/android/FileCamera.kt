package exact.modules.exact_barcode_scanner

import android.content.Context
import android.graphics.SurfaceTexture
import android.os.Handler
import android.util.Size

/** Stands in for the camera and reads the pictures that the test draws. */
internal class ScannerCamera(context: Context, thread: Handler, texture: SurfaceTexture, private val viewer: Viewer) {
    companion object {
        var last: ScannerCamera? = null
        val running get() = last?.opened == true
        /** The directions of the cameras that the device has. */
        var cameras = listOf("environment", "user")
    }

    private var reader = CodeReader(emptySet())
    private var opened = false
    var facing = ""
        private set
    var torch = false
        private set
    var rotation = 0

    init { last = this }

    fun set(formats: Set<String>, torch: Boolean) {
        reader = CodeReader(formats)
        this.torch = torch
    }

    fun open(facing: String) {
        this.facing = if (facing in cameras) facing else cameras.single()
        opened = true
        viewer.opened(Size(1280, 720), 90, this.facing == "user")
    }

    fun close() { opened = false }

    /** Reads the picture once in each of the four ways. */
    fun show(picture: Luma) = repeat(4) {
        viewer.read(reader.read(Luma(picture.width, picture.height, picture.bytes.clone())), picture.width, picture.height)
    }

    fun fail(reason: String) = viewer.failed(reason, "Stopped")
}

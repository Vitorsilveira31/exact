package android.view

/** What the camera and the recorder did to the pictures, in order. */
class Surface(texture: Any? = null) {
    var capture: () -> Unit = { error("No still output") }
    val events = mutableListOf<String>()
    fun release() { events.add("released") }
}

class Display { var rotation = 0 }

class WindowManager { val defaultDisplay = Display() }

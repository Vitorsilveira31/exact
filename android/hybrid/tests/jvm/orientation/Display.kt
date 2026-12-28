package android.view

/** `rotation` is one of the four `Surface.ROTATION_*` values. */
class Display(width: Int, height: Int) {
    class Mode(val physicalWidth: Int, val physicalHeight: Int)

    var mode = Mode(width, height)
    var rotation = 0
}

package exact.android

/** No action saves a picture of a canvas. */
internal const val CANVAS_CAPTURE = false
typealias CaptureActivity = PictureActivity

@Suppress("UnusedReceiverParameter")
internal inline fun ExactActivity.captureCanvases() {}

@Suppress("UnusedReceiverParameter", "UNUSED_PARAMETER")
internal inline fun ExactActivity.finishCaptures(applied: Boolean) {}

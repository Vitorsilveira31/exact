package exact.modules.exact_barcode_scanner

import android.app.Activity
import android.graphics.SurfaceTexture
import android.os.HandlerThread
import android.os.SystemClock
import android.view.TextureView
import com.google.zxing.BarcodeFormat
import com.google.zxing.MultiFormatWriter
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import kotlin.math.abs
import org.json.JSONArray
import org.json.JSONObject

private val square = setOf(BarcodeFormat.AZTEC, BarcodeFormat.DATA_MATRIX, BarcodeFormat.QR_CODE)

/** A picture of 480 by 240 pixels with codes around the given points. */
private fun picture(vararg codes: Triple<String, BarcodeFormat, Int>) =
    Luma(480, 240, ByteArray(480 * 240) { -1 }).also { luma ->
        for ((value, format, middle) in codes) {
            val (width, height) = if (format in square) 120 to 120 else 220 to 80
            val code = MultiFormatWriter().encode(value, format, width, height)
            for (y in 0 until code.height) for (x in 0 until code.width) if (code[x, y])
                luma.bytes[(120 - code.height / 2 + y) * 480 + middle - code.width / 2 + x] = 0
        }
    }

/** Part of a sheet of equal codes, whose marks also form squares with those of the codes beside them. */
private fun sheet(): Luma {
    val code = MultiFormatWriter().encode("ticket 42", BarcodeFormat.QR_CODE, 120, 120)
    return Luma(480, 240, ByteArray(480 * 240) {
        if (code[(it % 480 + 60) % 120, (it / 480 + 60) % 120]) 0 else -1
    })
}

/** Whether a point is to the left and above, clockwise from the top left. */
private val clockwise = listOf(true to true, false to true, false to false, true to false)

/** ZXing's writers draw a code of every format in the list, and the reader finds it on each of its four sides. */
private fun list(activity: Activity) {
    var formats = emptyList<String>()
    suspend { getSupportedFormats(ExactModuleContext(activity)) }
        .startCoroutine(Continuation(EmptyCoroutineContext) { formats = it.getOrThrow() })
    check(formats.size == 13) { "the list of formats is wrong" }
    for (name in formats) for (turns in 0..3) {
        val format = BarcodeFormat.valueOf(name.uppercase().replace("PDF", "PDF_"))
        val value = when (name) {
            "ean_8" -> "96385074"
            "ean_13" -> "4006381333931"
            "upc_a" -> "012345678905"
            "upc_e" -> "01234565"
            "itf", "codabar" -> "30712345000010"
            else -> "HELD 42"
        }
        val held = picture(Triple(value, format, 240)).turned(turns)
        val reader = CodeReader(setOf(name))
        val code = (1..4).firstNotNullOfOrNull {
            reader.read(Luma(held.width, held.height, held.bytes.clone())).firstOrNull()
        }
        check(code?.format == name) { "$name was not read after $turns turns" }
        // The first corner belongs to the code, not to the picture. The reader cannot tell it for Aztec.
        val first = if (name == "aztec") 0 else turns
        check(code?.corners?.map { (it.x < held.width / 2) to (it.y < held.height / 2) } ==
            clockwise.drop(first) + clockwise.take(first)) { "the corners of $name are wrong after $turns turns" }
    }
}

fun main() {
    val activity = Activity()
    list(activity)
    check(CodeReader(setOf("qr_code")).read(sheet()).map { it.value } == List(3) { "ticket 42" }) {
        "the whole codes of a sheet were not read"
    }
    val module = exactModule(ExactModuleContext(activity))
    val events = ExactNativeEvents({ _, _ -> }, { _, _, _ -> })
    val scanner = module.views.getValue("barcode-scanner").create(module, mapOf("torch" to "true"), events)
    val view = scanner.view as TextureView
    fun values() = JSONObject.sent.map { event ->
        val value = (event["args"] as JSONArray).items.single() as JSONObject
        (if (event["exact:event"] == "detect") value["rawValue"] else value["reason"]) as String
    }.sorted().also { JSONObject.sent.clear() }
    fun show(picture: Luma) = checkNotNull(ScannerCamera.last).show(picture)
    fun wait(milliseconds: Long) { SystemClock.now += milliseconds }

    // The window shows 240 of the 480 pixels, and two device pixels are one CSS pixel.
    view.width = 480
    view.height = 480
    val texture = SurfaceTexture()
    val surface = checkNotNull(view.surfaceTextureListener)
    view.focused = true
    surface.onSurfaceTextureAvailable(texture, 480, 480)
    check(activity.asked == 0 && !ScannerCamera.running) { "the camera ran while nobody could see the view" }
    view.focused = false
    view.onVisibilityAggregated(true)
    check(activity.asked == 0) { "the scanner asked behind another window" }
    view.focused = true
    view.onWindowFocusChanged(true)
    check(activity.asked == 1 && !ScannerCamera.running) { "the scanner did not start with its first properties" }
    scanner.setProps(mapOf("facing" to "user"))
    view.onVisibilityAggregated(false)
    view.onVisibilityAggregated(true)
    check(values().isEmpty()) { "a question without an answer counted as refused" }
    scanner.setProps(mapOf("active" to "false"))
    scanner.setProps(emptyMap())
    activity.answer(false)
    check(activity.asked == 1 && !ScannerCamera.running && values() == listOf("denied")) { "a refused permission was silent" }
    scanner.setProps(mapOf("active" to "false"))
    scanner.setProps(mapOf("active" to "true"))
    check(activity.asked == 2) { "the next activation did not ask" }
    scanner.setProps(mapOf("active" to "false"))
    activity.answer(false)
    scanner.setProps(emptyMap())
    check(activity.asked == 3 && values().isEmpty()) { "an answer after the end counted for the next activation" }
    activity.granted = true
    view.onVisibilityAggregated(false)
    view.onVisibilityAggregated(true)
    val first = ScannerCamera.last
    activity.answer(true)
    check(ScannerCamera.running && activity.watchers.isEmpty()) { "the camera did not start" }
    check(ScannerCamera.last === first) { "the answer opened a second camera" }
    check(ScannerCamera.last?.facing == "environment") { "the first camera is not the back camera" }

    // The sensor is turned by 90 degrees, so the upright picture is 720 by 1280.
    check(view.placed.map(0, 0) == 0L to -187L && view.placed.map(480, 480) == 480L to 667L) { "the picture does not fill the view" }
    view.display?.rotation = 1
    surface.onSurfaceTextureUpdated(texture)
    check(ScannerCamera.last?.rotation == 90 && view.placed.map(0, 0) == -187L to 480L) { "the picture does not stand upright" }

    val tickets = picture(Triple("ticket 42", BarcodeFormat.QR_CODE, 160), Triple("ticket 43", BarcodeFormat.QR_CODE, 400))
    /** The only code that arrived has to be around a point [middle] CSS pixels from the left. */
    fun placed(middle: Int, message: String) {
        val code = (JSONObject.sent.single()["args"] as JSONArray).items.single() as JSONObject
        val box = code["boundingBox"] as JSONObject
        check(code["format"] == "qr_code" && abs(box.number("x") + box.number("width") / 2 - middle) < 3 &&
            abs(box.number("y") + box.number("height") / 2 - 120) < 3) { message }
        val corners = (code["cornerPoints"] as JSONArray).items.map { it as JSONObject }
        check(corners.map { (it.number("x") < middle) to (it.number("y") < 120) } == clockwise) {
            "the corners do not run clockwise from the top left"
        }
    }
    show(tickets)
    check(JSONObject.sent.size == 1) { "a code outside the view was reported" }
    placed(40, "the code has the wrong name or place")
    check(values() == listOf("ticket 42")) { "the code has the wrong value" }

    val back = checkNotNull(ScannerCamera.last)
    scanner.setProps(mapOf("facing" to "user"))
    val front = checkNotNull(ScannerCamera.last)
    check(back !== front && front.facing == "user") { "the camera did not switch" }
    back.show(tickets)
    back.fail("failed")
    check(values().isEmpty()) { "a late report of the earlier camera counted" }
    show(tickets)
    placed(200, "the front camera is not a mirror")
    check(values() == listOf("ticket 42")) { "a new camera did not report its codes" }
    for (only in ScannerCamera.cameras) {
        ScannerCamera.cameras = listOf(only)
        for (wanted in listOf("environment", "user")) {
            scanner.setProps(mapOf("facing" to wanted))
            check(ScannerCamera.last?.facing == only) { "a device with one camera did not use it" }
        }
    }
    ScannerCamera.cameras = listOf("environment", "user")
    scanner.setProps(mapOf("active" to "false"))
    scanner.setProps(emptyMap())
    show(tickets)
    check(values() == listOf("ticket 42")) { "the camera did not switch back" }

    view.width = 960
    show(tickets)
    check(values() == listOf("ticket 43")) { "a second code did not report itself alone" }
    repeat(2) { wait(600); show(tickets) }
    check(values().isEmpty()) { "a code that stayed in the picture was reported again" }
    wait(1100)
    show(tickets)
    check(values() == listOf("ticket 42", "ticket 43")) { "a code that came back was not reported" }

    scanner.setProps(mapOf("active" to "false", "torch" to "true"))
    check(!ScannerCamera.running) { "the camera ran while the view was not active" }
    scanner.setProps(mapOf("torch" to "true"))
    check(ScannerCamera.last?.torch == true) { "the torch did not reach the camera" }
    val milk = picture(Triple("0012345678905", BarcodeFormat.EAN_13, 240), Triple("ticket 44", BarcodeFormat.QR_CODE, 420))
    scanner.setProps(mapOf("torch" to "true", "formats" to """["upc_a"]"""))
    show(milk)
    check(values().isEmpty()) { "one picture was enough for a linear code" }
    wait(80)
    show(milk)
    check(values() == listOf("012345678905")) { "UPC-A did not arrive alone with its 12 digits" }
    scanner.setProps(mapOf("formats" to """["ean_13"]"""))
    repeat(2) { wait(80); show(milk) }
    check(values() == listOf("0012345678905")) { "EAN-13 lost a digit" }
    check(ScannerCamera.last?.torch == false) { "the torch stayed lit" }
    for (reason in listOf("failed", "missing")) ScannerCamera.last?.fail(reason)
    check(values() == listOf("failed", "missing")) { "a failure was silent" }

    view.onVisibilityAggregated(false)
    check(!ScannerCamera.running) { "the camera ran after the view was hidden" }
    view.onVisibilityAggregated(true)
    check(ScannerCamera.running && activity.asked == 3) { "the camera did not start again" }
    surface.onSurfaceTextureDestroyed(texture)
    check(!ScannerCamera.running) { "the camera ran without a texture" }
    surface.onSurfaceTextureAvailable(SurfaceTexture(), 960, 480)
    check(ScannerCamera.running) { "the camera did not start with a new texture" }
    scanner.destroy()
    check(!ScannerCamera.running && HandlerThread.running == 0) { "destroy left the camera running" }
    println("passed")
}

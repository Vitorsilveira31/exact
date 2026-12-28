package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.os.Build
import android.os.Bundle
import android.view.HapticFeedbackConstants
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction
import java.math.BigDecimal
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.roundToInt

internal const val SLIDERS = true

private const val CONTROL_INPUT = 19
private const val CONTROL_CHANGE = 20

/** The parts that a slider's app styles. The platform's look stands for each that is null. Sizes are in dp. */
internal class SliderParts(
    val track: Int? = null, val fill: Int? = null, val thumb: Int? = null,
    val trackHeight: Float? = null, val thumbWidth: Float? = null,
)

// The handle, its distance from the track and the track, in dp (m3.material.io/components/sliders/specs).
private const val HANDLE_WIDTH = 4f
private const val HANDLE_HEIGHT = 44f
private const val GAP = 6f
private const val TRACK = 16f

/** What the app says of a range, and where the person has put it since. */
internal class Slider(val generation: Int) {
    var value = 0f
    var min = 0.0
    var max = 0.0

    /** 0 for a range without stops. */
    var step = 0.0

    var parts = SliderParts()

    /** How wide the thumb is in a box of this width. A styled width makes it round. */
    fun thumb(width: Float) = minOf(parts.thumbWidth ?: HANDLE_WIDTH, width)

    /** The person's value, until the app has answered to it. */
    var moved: Float? = null

    /** How many edits the app has not answered. */
    var sent = 0

    val shown get() = moved ?: value

    private val span get() = max - min

    /** One step, or a part of a range without stops. */
    fun stride(parts: Int, whole: Boolean = false) =
        if (step > 0.0 && !whole) step else maxOf(span / parts, step)

    /** The stop next to a value. The last one can lie before the end. */
    fun stop(at: Double): Float {
        val from = at.coerceIn(min, max) - min
        if (step <= 0.0) return (min + from).toFloat()
        var steps = floor(from / step + 0.5)
        if (steps * step > span + step * 1e-3) steps--
        return (min + steps * step).coerceIn(min, max).toFloat()
    }

    /** The middle of the thumb, from the left of a box that is as wide as this. */
    fun place(width: Float, mirrored: Boolean): Float {
        val way = if (span > 0.0) ((shown - min) / span).toFloat() else 0f
        val thumb = thumb(width)
        return thumb / 2f + (width - thumb) * if (mirrored) 1f - way else way
    }

    fun at(place: Float, width: Float, mirrored: Boolean): Float {
        val thumb = thumb(width)
        val way = (place - thumb / 2f) / (width - thumb).coerceAtLeast(1f)
        return stop(min + span * if (mirrored) 1f - way else way)
    }

    fun settle() {
        if (sent == 0) moved = null
    }
}

/** A touch that began on a slider. */
internal class Slide(
    val node: SceneNode, val slider: Slider, val pointer: Int, private val downX: Float, private val downY: Float,
    private val from: Float, private val scale: Float,
) {
    val start = slider.shown

    /** Whether the slider has the touch. Until then the page can still scroll with it. */
    var moving = false

    fun far(x: Float, y: Float, slop: Int) = ExactCanvasView.exceededTouchSlop(x - downX, y - downY, slop.toFloat())

    fun isAlong(x: Float, y: Float) = abs(x - downX) > abs(y - downY)

    fun value(x: Float) = slider.at(from + (x - downX) / scale, node.shownWidth, node.isMirrored)
}

open class SliderOwner : ToggleOwner() {
    internal val sliders = HashMap<SceneNode, Slider>()
    internal var slide: Slide? = null

    /** The slider that the arrow keys move: the last one that the person touched or reached with Tab. */
    internal var keyed: SceneNode? = null
}

private val SceneNode.isMirrored get() = flags and FLAG_LAYOUT_RTL != 0

internal fun SceneState.sliderOf(node: SceneNode) = sliders[node]?.takeIf {
    node.kind == KIND_RANGE && nodes[node.id] === node && it.generation == node.generation &&
        !node.isDisabled && !node.inert && !node.isCovered
}

/** The slider if the person can see it: another page or an open sheet can cover the one around it. */
private fun SceneState.seenSlider(canvas: ExactCanvasView, node: SceneNode) =
    sliderOf(node)?.takeIf { isCanvasTargetLive(this, node.id, node.generation, canvas.renderRootOverride) }

/** The number that the app wrote: nine times 0.1f is more than 0.9f. */
private fun ByteBuffer.decimal() = "$float".toDouble()

internal fun SceneState.readSlider(node: SceneNode, buf: ByteBuffer): FieldHints? {
    val slider = sliders[node]?.takeIf { it.generation == node.generation }
        ?: Slider(node.generation).also { sliders[node] = it }
    slider.value = buf.float
    slider.min = buf.decimal()
    slider.max = buf.decimal()
    slider.step = buf.decimal()
    check(slider.min <= slider.max && slider.value >= slider.min.toFloat() && slider.value <= slider.max.toFloat() &&
        slider.step >= 0.0) { "invalid range" }
    val styled = buf.get().toInt()
    fun colour(part: Int) = if (styled and part != 0) buf.int else null
    fun size(part: Int) = if (styled and part != 0) buf.float else null
    slider.parts = SliderParts(colour(1), colour(2), colour(4), size(8), size(16))
    return null
}

internal fun SceneState.forgetSlider(node: SceneNode) {
    sliders.remove(node)
    if (keyed === node) keyed = null
}

internal fun Canvas.drawSlider(scene: SceneState, node: SceneNode, w: Float, h: Float, density: Float, paint: Paint) {
    val slider = scene.sliders[node] ?: return
    val parts = slider.parts
    val wide = slider.thumb(w / density)
    val high = if (parts.thumbWidth == null) HANDLE_HEIGHT else wide
    val thick = parts.trackHeight ?: TRACK
    // A box lower than the slider shrinks what is drawn in it.
    val dp = minOf(density, h / maxOf(high, thick, 1f))
    val mirrored = node.isMirrored
    val handle = slider.place(w / density, mirrored) * density
    val middle = h / 2f
    val round = thick / 2f * dp
    // The track runs on under a round thumb.
    val gap = if (parts.thumbWidth == null) (HANDLE_WIDTH / 2f + GAP) * dp else 0f
    val ink = node.textColor
    // As on the web, a disabled slider keeps only the colour of its track.
    val fill = parts.fill?.takeIf { !node.isDisabled } ?: ink
    fun track(from: Float, to: Float, colour: Int) {
        if (to <= from) return
        val save = save()
        clipRect(from, middle - round, to, middle + round)
        paint.color = colour
        drawRoundRect(0f, middle - round, w, middle + round, round, round, paint)
        restoreToCount(save)
    }
    val rest = parts.track ?: ((ink and 0xffffff) or (((ink ushr 24) / 5) shl 24))
    track(0f, handle - gap, if (mirrored) rest else fill)
    track(handle + gap, w, if (mirrored) fill else rest)
    paint.color = fill
    // A dot marks the end of the rest.
    val end = if (mirrored) round else w - round
    if (abs(end - handle) > gap + round) drawCircle(end, middle, minOf(2f * dp, round), paint)
    paint.color = parts.thumb?.takeIf { !node.isDisabled } ?: ink
    if (parts.thumbWidth != null) return drawCircle(handle, middle, wide / 2f * dp, paint)
    val thin = (if (scene.slide?.slider === slider) HANDLE_WIDTH / 4f else HANDLE_WIDTH / 2f) * dp
    val tall = HANDLE_HEIGHT / 2f * dp
    drawRoundRect(handle - thin, middle - tall, handle + thin, middle + tall, thin, thin, paint)
}

private fun SceneState.redraw(canvas: ExactCanvasView, node: SceneNode) {
    markEnclosingRowDirty(node.id)
    canvas.invalidate()
}

/** Give the arrow keys to [node], or to no slider. The canvas has one keyboard focus for all that it draws. */
internal fun SceneState.keySlider(canvas: ExactCanvasView, node: SceneNode?) {
    keyed = node
    if (node != null) canvas.setOnKeyListener { _, key, press -> press.action == KeyEvent.ACTION_DOWN && slideByKey(canvas, key) }
}

/** Remember a touch that begins on a slider. Its first way decides whether the slider or the page takes it. */
internal fun SceneState.holdSlider(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) {
    slide = null
    keySlider(canvas, nodes[hit.pressableId]?.takeIf { sliderOf(it) != null })
    val node = keyed ?: return
    // The thumb shows the press, not a ripple.
    hit.pressableW = 0f
    if (KEY_SURFACES) canvas.commandKeys(0, blur = true)
    var scale = canvas.primitives.density
    var at: SceneNode? = node
    while (at != null) {
        canvas.restingTransform(at.id)?.let { scale *= it.scale }
        at = if (at.id == canvas.renderRootOverride) null else nodes[at.parentId]
    }
    val from = hit.pressableTouchX - hit.pressableX
    slide = Slide(node, sliders.getValue(node), event.getPointerId(0), event.x, event.y, from, scale)
    redraw(canvas, node)
}

/** Move the thumb with its touch. False leaves the touch to the canvas. */
internal fun SceneState.slide(canvas: ExactCanvasView, event: MotionEvent): Boolean {
    val slide = slide ?: return false
    val node = slide.node
    val action = event.actionMasked
    if (seenSlider(canvas, node) !== slide.slider || !slide.moving && canvas.pressedId != node.id) return end(canvas, slide)
    if (action == MotionEvent.ACTION_CANCEL) return cancelSlide(canvas)
    val lifts = action == MotionEvent.ACTION_UP ||
        action == MotionEvent.ACTION_POINTER_UP && event.getPointerId(event.actionIndex) == slide.pointer
    val index = event.findPointerIndex(slide.pointer)
    if (index < 0 || !lifts && action != MotionEvent.ACTION_MOVE) return slide.moving
    val x = event.getX(index)
    val y = event.getY(index)
    if (!slide.moving) {
        val far = slide.far(x, y, canvas.touchSlop)
        if (far && !slide.isAlong(x, y) || !far && !lifts) return false
        slide.moving = true
        canvas.yieldTouch(event, keepsPointer = true)
    }
    put(canvas, node, slide.slider, slide.value(x), felt = !lifts)
    if (!lifts) return true
    if (slide.slider.shown != slide.start) canvas.commitGesture(node.id, CONTROL_CHANGE, "${slide.slider.shown}")
    return end(canvas, slide)
}

/** A touch that the system takes back leaves the value that it found. */
internal fun SceneState.cancelSlide(canvas: ExactCanvasView): Boolean {
    val slide = slide ?: return false
    if (slide.moving && sliderOf(slide.node) === slide.slider) put(canvas, slide.node, slide.slider, slide.start)
    return end(canvas, slide)
}

private fun SceneState.end(canvas: ExactCanvasView, slide: Slide): Boolean {
    this.slide = null
    slide.slider.settle()
    redraw(canvas, slide.node)
    return slide.moving
}

private fun SceneState.put(
    canvas: ExactCanvasView, node: SceneNode, slider: Slider, value: Float, felt: Boolean = false,
) {
    if (value == slider.shown) return
    slider.moved = value
    if (felt && slider.step > 0.0) canvas.performHapticFeedback(
        if (Build.VERSION.SDK_INT >= 34) HapticFeedbackConstants.SEGMENT_FREQUENT_TICK else HapticFeedbackConstants.CLOCK_TICK,
    )
    canvas.commitGesture(node.id, CONTROL_INPUT, "$value")
    redraw(canvas, node)
}

/** Called for each edit that goes to the app. The result runs once the app has answered. */
internal fun SceneState.sliderSettlement(canvas: ExactCanvasView, id: Int, wireKind: Int): (() -> Unit)? {
    if (wireKind != CONTROL_INPUT && wireKind != CONTROL_CHANGE) return null
    val node = nodes[id] ?: return null
    val slider = sliders[node] ?: return null
    slider.sent++
    return {
        slider.sent--
        if (slide?.slider !== slider) {
            slider.settle()
            redraw(canvas, node)
        }
    }
}

/** An adjustment without a touch is an `input` and a `change`. */
private fun SceneState.set(canvas: ExactCanvasView, node: SceneNode, slider: Slider, at: Double): Boolean {
    val value = slider.stop(at)
    if (value == slider.shown) return false
    put(canvas, node, slider, value)
    canvas.commitGesture(node.id, CONTROL_CHANGE, "$value")
    slider.settle()
    return true
}

private fun SceneState.slideByKey(canvas: ExactCanvasView, key: Int): Boolean {
    val node = keyed ?: return false
    val slider = seenSlider(canvas, node) ?: return false
    val step = slider.stride(100)
    val page = slider.stride(10, whole = true)
    val by = when (key) {
        KeyEvent.KEYCODE_DPAD_UP -> step
        KeyEvent.KEYCODE_DPAD_DOWN -> -step
        KeyEvent.KEYCODE_DPAD_RIGHT -> if (node.isMirrored) -step else step
        KeyEvent.KEYCODE_DPAD_LEFT -> if (node.isMirrored) step else -step
        KeyEvent.KEYCODE_PAGE_UP -> page
        KeyEvent.KEYCODE_PAGE_DOWN -> -page
        KeyEvent.KEYCODE_MOVE_END -> slider.stride(1, whole = true)
        KeyEvent.KEYCODE_MOVE_HOME -> -slider.stride(1, whole = true)
        else -> return false
    }
    set(canvas, node, slider, slider.shown + by)
    return true
}

internal fun SceneState.describeSlider(info: AccessibilityNodeInfo, node: SceneNode) {
    val slider = sliders[node] ?: return
    val value = slider.shown
    info.text = null
    val type = AccessibilityNodeInfo.RangeInfo.RANGE_TYPE_FLOAT
    if (Build.VERSION.SDK_INT >= 30) {
        info.rangeInfo = AccessibilityNodeInfo.RangeInfo(type, slider.min.toFloat(), slider.max.toFloat(), value)
        // The app's words belong to the app's value.
        info.stateDescription = node.text.takeIf { it.isNotEmpty() && value == slider.value }
            ?: BigDecimal("$value").stripTrailingZeros().toPlainString()
    } else {
        @Suppress("DEPRECATION")
        info.rangeInfo = AccessibilityNodeInfo.RangeInfo.obtain(type, slider.min.toFloat(), slider.max.toFloat(), value)
    }
    if (sliderOf(node) == null) return
    info.addAction(AccessibilityAction.ACTION_SET_PROGRESS)
    if (slider.stop(value + slider.stride(20)) > value) info.addAction(AccessibilityAction.ACTION_SCROLL_FORWARD)
    if (value > slider.min.toFloat()) info.addAction(AccessibilityAction.ACTION_SCROLL_BACKWARD)
}

internal fun SceneState.adjustSlider(canvas: ExactCanvasView, node: SceneNode, action: Int, arguments: Bundle?): Boolean {
    val slider = sliderOf(node) ?: return false
    val at = when (action) {
        AccessibilityAction.ACTION_SET_PROGRESS.id ->
            (arguments ?: return false).getFloat(AccessibilityNodeInfo.ACTION_ARGUMENT_PROGRESS_VALUE, slider.shown).toDouble()
        AccessibilityNodeInfo.ACTION_SCROLL_FORWARD -> slider.shown + slider.stride(20)
        AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD -> slider.shown - slider.stride(20)
        else -> return false
    }
    return set(canvas, node, slider, at)
}

/** At the side of the screen a finger moves the thumb and does not go back, as on Android's own SeekBar. */
internal fun SceneState.keepThumbs(canvas: ExactCanvasView) {
    val density = canvas.primitives.density
    val place = FieldPlacement()
    val thumbs = ArrayList<Rect>(sliders.size)
    for ((node, slider) in sliders) {
        if (sliderOf(node) == null || !place.resolve(this, node, canvas.renderRootOverride, density, canvas::restingTransform) ||
            place.alpha <= 0f || place.bottom <= place.top
        ) continue
        val thumb = slider.place(node.shownWidth, node.isMirrored)
        val left = maxOf(thumb - 24f, place.left)
        val right = minOf(thumb + 24f, place.right)
        if (right <= left) continue
        fun x(at: Float) = ((place.x + at * place.scale) * density).roundToInt()
        fun y(at: Float) = ((place.y + at * place.scaleY) * density).roundToInt()
        thumbs.add(Rect(x(left), y(place.top), x(right), y(place.bottom)).apply { sort() })
    }
    if (thumbs != canvas.systemGestureExclusionRects) canvas.systemGestureExclusionRects = thumbs
}

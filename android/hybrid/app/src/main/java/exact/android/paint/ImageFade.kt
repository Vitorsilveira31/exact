package exact.android

import android.animation.ValueAnimator
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.os.SystemClock
import java.nio.ByteBuffer
import kotlin.math.ceil
import kotlin.math.roundToInt

internal const val IMAGE_FADES = true

/** A picture that comes this soon after the first frame without it needs no fade. */
private const val AT_ONCE_MS = 50L

/** What an image shows until its own picture at [url] is ready, from `placeholder` and `fadeDuration`. */
internal class StandIn(val source: String, val fadeMs: Float, val url: String) {
    /** When a frame first missed the picture, or 0. */
    var missedAt = 0L
    /** When the store reported the picture that a frame missed, or 0. A row out of view is not drawn then. */
    var arrivedAt = 0L
    /** When the picture began to fade in, or 0. */
    var fadesFrom = 0L
    /** The stand-in as drawn last, kept for the fade also when the cache drops it. */
    var picture: Bitmap? = null

    fun settle() {
        missedAt = 0L
        arrivedAt = 0L
        fadesFrom = 0L
        picture = null
    }
}

open class ImageFadeHost : BorderHost() {
    internal val standIns = HashMap<SceneNode, StandIn>()
    internal val fading = ArrayList<Int>()
    internal val addPaint = Paint().apply { xfermode = PorterDuffXfermode(PorterDuff.Mode.ADD) }
}

/** Until the picture is ready, the image is also a user of the stand-in, so the demand and the redraw reach it. */
private fun SceneState.useStandIn(node: SceneNode, source: String, uses: Boolean) {
    if (source.isEmpty() || source == node.imageUrl) return
    if (uses) {
        imageNodesByUrl.getOrPut(source) { HashSet() }.add(node.id)
    } else {
        val users = imageNodesByUrl[source] ?: return
        users.remove(node.id)
        if (users.isEmpty()) imageNodesByUrl.remove(source)
    }
}

internal fun SceneState.removeStandIn(node: SceneNode) {
    useStandIn(node, standIns.remove(node)?.source ?: return, false)
}

internal fun SceneState.readStandIn(node: SceneNode, buf: ByteBuffer) {
    if (buf.get(buf.position()).toInt() != 0x2e) return removeStandIn(node)
    buf.get()
    val fade = buf.float
    val source = readUtf8(buf)
    val last = standIns[node]
    if (last?.source == source && last.fadeMs == fade && last.url == node.imageUrl) return
    // Another picture starts over here, because a row out of view is not drawn.
    removeStandIn(node)
    standIns[node] = StandIn(source, fade, node.imageUrl)
    markEnclosingRowDirty(node.id)
}

/** Whether [url] is only the stand-in of [node], so its result is no news of the image. */
internal fun SceneState.standsIn(node: SceneNode, url: String) = url != node.imageUrl && standIns[node]?.source == url

internal fun SceneState.pictureArrived(node: SceneNode) {
    standIns[node]?.arrivedAt = SystemClock.uptimeMillis()
}

/** Draws the rows of the fading images again. Each of them that still fades then asks for another frame. */
internal fun SceneState.stepFades() {
    for (id in fading) markEnclosingRowDirty(id)
    fading.clear()
}

/** Draws the picture of [node] if it is [ready], or its stand-in, or the one fading into the other. */
internal fun ExactCanvasView.drawFading(canvas: Canvas, node: SceneNode, ready: Bitmap?, w: Float, h: Float, rounded: Boolean) {
    val state = scene.standIns[node]
    if (ready == null) {
        if (state == null) return
        state.arrivedAt = 0L
        state.fadesFrom = 0L
        if (state.missedAt == 0L) {
            state.missedAt = SystemClock.uptimeMillis()
            scene.useStandIn(node, state.source, true)
        }
        if (state.source.isNotEmpty()) {
            val fit = if (IMAGE_BLUR) scene.imageFit(node, density) else node.objectFit
            val wide = ceil((scene.keyboardMotion.imageWidth(node) ?: node.width) * density).toInt()
            val high = ceil((scene.keyboardMotion.imageHeight(node) ?: node.height) * density).toInt()
            images.getOrFetch(state.source, wide, high, fit)?.let { state.picture = it }
        }
        state.picture?.let { drawPicture(canvas, it, node, w, h, rounded) }
        return
    }
    val shown = if (state == null) 1f else scene.shownPart(node, state)
    if (shown >= 1f) return drawPicture(canvas, ready, node, w, h, rounded)
    // The two parts add up to one, so nothing behind the image shows through on the way.
    val both = canvas.saveLayer(0f, 0f, w, h, null)
    state?.picture?.let {
        val under = canvas.saveLayerAlpha(0f, 0f, w, h, 255 - (shown * 255f).roundToInt())
        drawPicture(canvas, it, node, w, h, rounded)
        canvas.restoreToCount(under)
    }
    scene.addPaint.alpha = (shown * 255f).roundToInt()
    canvas.saveLayer(0f, 0f, w, h, scene.addPaint)
    drawPicture(canvas, ready, node, w, h, rounded)
    canvas.restoreToCount(both)
    scene.fading.add(node.id)
    postInvalidateOnAnimation()
}

/** How much of the ready picture this frame shows, from 0 to 1. */
private fun SceneState.shownPart(node: SceneNode, state: StandIn): Float {
    val now = SystemClock.uptimeMillis()
    if (state.missedAt != 0L) {
        useStandIn(node, state.source, false)
        val from = if (state.arrivedAt == 0L) now else state.arrivedAt
        val fades = state.fadeMs > 0f && from - state.missedAt >= AT_ONCE_MS && ValueAnimator.areAnimatorsEnabled()
        state.missedAt = 0L
        if (fades) state.fadesFrom = from
    }
    val part = if (state.fadesFrom == 0L) 1f else (now - state.fadesFrom) / state.fadeMs
    if (part >= 1f) state.settle()
    return part
}

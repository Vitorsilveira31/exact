package exact.android

import android.animation.ValueAnimator
import android.os.Build
import android.view.View

internal const val KEYFRAMES = true

private object KeyframesNative {
    @JvmStatic external fun play(handle: Long, node: Long, wire: String, now: Double, still: Boolean): Int
    @JvmStatic external fun fill(handle: Long, node: Long, resting: Int): Int
}

/** The fill that keyframes show on a box with the [resting] one, at the time of the last sample. */
internal fun keyframeFill(handle: Long, key: Long, resting: Int): Int = KeyframesNative.fill(handle, key, resting)

/**
 * Play a box's `animation` list over the styles of its slot, or stop it without a [wire]. Returns
 * whether the list follows a drag instead of the clock.
 */
internal fun playKeyframes(handle: Long, key: Long, wire: String?, now: Double, still: Boolean): Boolean {
    val played = KeyframesNative.play(handle, key, wire.orEmpty(), now, still)
    check(played != 0) { "Invalid keyframes" }
    return played == 2
}

/** Call [changed], on any thread, when the system's animation scale changes, until the result is collected. */
internal fun watchAnimators(changed: () -> Unit): Any {
    if (Build.VERSION.SDK_INT < 33) return Unit
    return ValueAnimator.DurationScaleChangeListener { changed() }.also(ValueAnimator::registerDurationScaleChangeListener)
}

/**
 * Whether [view] draws [node] now. An endless animation asks for no frames on a covered page, in a
 * dialog that another canvas draws, or behind another app. Its clock goes on, as in a browser.
 */
internal fun GestureController.showsKeyframes(view: View, node: SceneNode): Boolean {
    if (view.windowVisibility != View.VISIBLE) return false
    var at = node
    repeat(MAX_SCENE_DEPTH) {
        if (at.id == canvasRoot) return true
        if (at.isCovered || at.isDialogRoot) return false
        if (at.parentId == 0) return canvasRoot == 0
        at = scene.nodes[at.parentId] ?: return false
    }
    return false
}

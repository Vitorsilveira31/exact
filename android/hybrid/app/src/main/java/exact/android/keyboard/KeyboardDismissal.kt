package exact.android

import android.animation.Animator
import android.animation.AnimatorListenerAdapter
import android.animation.ValueAnimator
import android.annotation.TargetApi
import android.content.Context
import android.graphics.Insets
import android.os.Build
import android.view.Gravity
import android.view.View
import android.view.ViewConfiguration
import android.view.WindowInsets
import android.view.WindowInsetsAnimationControlListener
import android.view.WindowInsetsAnimationController
import android.view.animation.PathInterpolator
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import kotlin.math.abs

internal const val KEYBOARD_DISMISSAL = true

open class KeyboardDismissalOwner : ScrollSnapHost() {
    internal val keyboardDismissal = KeyboardDismissal(this as SceneState)
}

/**
 * What a finger's drag of a scroller does to the software keyboard (LLP 1172.012 E10). The field
 * keeps its focus, so a press on it shows the keyboard again.
 */
internal class KeyboardDismissal(private val scene: SceneState) {
    private var hand: KeyboardHand? = null

    /** A finger's drag took [node]. */
    fun dragBegan(view: ExactCanvasView, node: SceneNode, across: Boolean) {
        // The keyboard can still be on its way from the drag before.
        hand?.end()
        hand = null
        val follows = node.flags and FLAG_KEYBOARD_FOLLOWS != 0
        if (follows && Build.VERSION.SDK_INT >= 30) {
            if (!across) hand = KeyboardHand(view, node, scene.keyboardMotion)
        } else if (follows || node.flags and FLAG_KEYBOARD_ON_DRAG != 0) {
            hideKeyboard(view)
        }
    }

    /** The finger moved down [by] to [y]. Returns what is left of that for the scroll offset. */
    fun dragMoved(node: SceneNode, y: Float, by: Float): Float {
        val card = hand?.moved(y) ?: return by
        // The rows ride on a sheet's card, so they scroll only by what the card leaves of the move.
        return scene.keyboardMotion.dragRows(node, by - card)
    }

    /** The finger lifted at [velocity] pixels a second downwards. */
    fun dragEnded(velocity: Float) {
        hand = hand?.takeIf { it.lifted(velocity) }
    }
}

/**
 * What a sheet's card rests in. A finger that moves the keyboard sets the inset here, because the system
 * reports the keyboard as hidden from the start of that drag.
 */
internal class KeyboardBackdrop(context: Context) : FrameLayout(context) {
    /** The keyboard's height by the finger, or -1 to follow the system. */
    private var held = -1
    private var landing = false
    private var reported: WindowInsets? = null
    private val giveUp = Runnable { release() }

    /** Where the next layout puts the card. */
    val cardTop: Int
        get() {
            val card = getChildAt(0).layoutParams as LayoutParams
            val top = height - paddingBottom - card.bottomMargin - card.height
            return if (card.gravity and Gravity.VERTICAL_GRAVITY_MASK == Gravity.BOTTOM) top else (paddingTop + top) / 2
        }

    override fun dispatchApplyWindowInsets(insets: WindowInsets): WindowInsets {
        reported = insets
        if (held < 0 || Build.VERSION.SDK_INT < 30) return super.dispatchApplyWindowInsets(insets)
        val keyboard = WindowInsets.Type.ime()
        if (landing && insets.isVisible(keyboard) == held > 0) {
            removeCallbacks(giveUp)
            held = -1
            return super.dispatchApplyWindowInsets(insets)
        }
        return super.dispatchApplyWindowInsets(
            WindowInsets.Builder(insets).setInsets(keyboard, Insets.of(0, 0, 0, held)).setVisible(keyboard, held > 0).build(),
        )
    }

    fun hold(keyboard: Int) {
        removeCallbacks(giveUp)
        landing = false
        held = keyboard
        reported?.let(::dispatchApplyWindowInsets)
    }

    /** The keyboard reached its end. The card stays there until the system reports the same. */
    fun land() {
        landing = true
        reported?.let(::dispatchApplyWindowInsets)
        if (held >= 0) postDelayed(giveUp, 500)
    }

    fun release() {
        removeCallbacks(giveUp)
        held = -1
        reported?.let(::dispatchApplyWindowInsets)
    }
}

private fun hideKeyboard(view: View) {
    view.context.getSystemService(InputMethodManager::class.java)?.hideSoftInputFromWindow(view.windowToken, 0)
}

/**
 * Moves the keyboard with one finger, from where the finger reaches it, through the platform's
 * [control](https://developer.android.com/reference/android/view/WindowInsetsController#controlWindowInsetsAnimation(int,%20long,%20android.view.animation.Interpolator,%20android.os.CancellationSignal,%20android.view.WindowInsetsAnimationControlListener))
 * of its animation.
 */
@TargetApi(30)
private class KeyboardHand(
    private val view: ExactCanvasView,
    private val node: SceneNode,
    private val motion: KeyboardMotion,
) : WindowInsetsAnimationControlListener {
    /** The sheet around the scroller. A popover has none, and its keyboard leaves by itself. */
    private val sheet = generateSequence(view.parent) { it.parent }.firstNotNullOfOrNull { it as? KeyboardBackdrop }
    private var cardTop = sheet?.cardTop ?: 0
    // A touch keeps the origin it began with, also when its sheet was still on its way then.
    private val edge = view.rootView.run { IntArray(2).also(::getLocationOnScreen)[1] + height } - view.gestures.top
    private var asked = false
    private var control: WindowInsetsAnimationController? = null
    private var settling: Animator? = null
    private var bottom = 0
    private var velocity = Float.NaN

    /** Returns how far a sheet's card moved down since the last call, in density-independent pixels. */
    fun moved(y: Float): Float {
        bottom = (edge - y).toInt()
        if (asked) place() else ask()
        val from = cardTop
        cardTop = sheet?.cardTop ?: return 0f
        return (cardTop - from) / view.resources.displayMetrics.density
    }

    private fun ask() {
        val keyboard = view.rootWindowInsets?.getInsets(WindowInsets.Type.ime())?.bottom ?: 0
        if (keyboard == 0 || bottom > keyboard) return
        asked = true
        if (sheet != null) sheet.hold(keyboard)
        else if (view.renderRootOverride != 0) return hideKeyboard(view)
        else motion.dragged = node.id
        view.windowInsetsController?.controlWindowInsetsAnimation(WindowInsets.Type.ime(), -1, null, null, this)
    }

    /**
     * The keyboard goes on the way that the finger threw it, or to the nearer end. Returns whether this
     * hand had it.
     */
    fun lifted(velocity: Float): Boolean {
        this.velocity = velocity
        motion.dropRows()
        settle()
        return asked
    }

    /** The keyboard takes its end at once. */
    fun end() {
        if (velocity.isNaN()) lifted(0f)
        settling?.end()
    }

    override fun onReady(controller: WindowInsetsAnimationController, types: Int) {
        // A floating keyboard covers nothing.
        if (controller.shownStateInsets.bottom == 0) {
            sheet?.release()
            return controller.finish(true)
        }
        control = controller
        place()
        if (!velocity.isNaN()) settle()
    }

    override fun onFinished(controller: WindowInsetsAnimationController) {}

    override fun onCancelled(controller: WindowInsetsAnimationController?) {
        control = null
        settling?.cancel()
        sheet?.release()
        if (velocity.isNaN()) motion.dropRows()
    }

    private fun place() {
        val control = control ?: return
        val shown = control.shownStateInsets.bottom
        bottom = bottom.coerceIn(control.hiddenStateInsets.bottom, shown)
        // The page is laid out for a hidden keyboard, so that is where this animation ends.
        control.setInsetsAndAlpha(Insets.of(0, 0, 0, bottom), 1f, 1f - bottom / shown.toFloat())
        sheet?.hold(bottom)
    }

    private fun settle() {
        val control = control ?: return
        val shown = control.shownStateInsets.bottom
        val thrown = abs(velocity) >= ViewConfiguration.get(view.context).scaledMinimumFlingVelocity
        val hides = if (thrown) velocity > 0 else bottom < shown / 2
        val end = if (hides) control.hiddenStateInsets.bottom else shown
        settling = ValueAnimator.ofInt(bottom, end).apply {
            duration = 250L * abs(end - bottom) / shown
            interpolator = PathInterpolator(0f, 0f, 0.2f, 1f)
            addUpdateListener {
                bottom = it.animatedValue as Int
                place()
            }
            addListener(object : AnimatorListenerAdapter() {
                override fun onAnimationEnd(animation: Animator) = settled(hides)
            })
            start()
        }
    }

    /** Only the first end counts: the platform refuses to move a finished keyboard. */
    private fun settled(hides: Boolean) {
        val keyboard = control ?: return
        control = null
        if (!hides && sheet == null) motion.keyboardReturns(node) { view.scrollRows(node, it) }
        keyboard.finish(!hides)
        sheet?.land()
    }
}

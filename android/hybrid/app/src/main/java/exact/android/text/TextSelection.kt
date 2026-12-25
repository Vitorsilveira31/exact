package exact.android

import android.content.ClipData
import android.content.ClipboardManager
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.drawable.Drawable
import android.os.Build
import android.text.Layout
import android.view.ActionMode
import android.view.HapticFeedbackConstants
import android.view.Menu
import android.view.MenuItem
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.widget.Magnifier
import android.widget.TextView
import android.window.OnBackInvokedCallback
import android.window.OnBackInvokedDispatcher
import java.text.BreakIterator
import kotlin.math.abs
import kotlin.math.roundToInt

internal const val TEXT_SELECTION = true

internal val SceneNode.isSelectable get() = kind == KIND_TEXT && flags and FLAG_SELECTABLE != 0

/** A session shows one selection. */
open class SelectionOwner : SliderOwner() {
    internal var selection: TextSelection? = null
    internal var held: TextSelection? = null
}

/** A range of UTF-16 offsets in one text. Neither end splits a character or crosses the other. */
internal class SelectedText private constructor(var text: String, var start: Int, var end: Int) {
    private val characters = BreakIterator.getCharacterInstance().also { it.setText(text) }
    private val wordStart: Int
    private var wordEnd: Int

    init {
        start = edge(start, back = true)
        end = edge(end, back = false)
        wordStart = start
        wordEnd = end
    }

    private fun edge(offset: Int, back: Boolean): Int = when {
        characters.isBoundary(offset) -> offset
        back -> characters.preceding(offset)
        else -> characters.following(offset)
    }

    fun move(first: Boolean, offset: Int) {
        val next = edge(offset, first)
        if (first) start = minOf(next, characters.preceding(end)) else end = maxOf(next, characters.following(start))
    }

    /** Add what lies between the pressed word and [offset]. */
    fun extend(offset: Int) {
        start = minOf(wordStart, edge(offset, back = true))
        end = maxOf(wordEnd, edge(offset, back = false))
    }

    fun all() {
        start = 0
        end = text.length
    }

    /** Stay on the same characters while the text changes behind them. */
    fun follow(next: String): Boolean {
        if (next == text) return true
        if (!next.regionMatches(0, text, 0, end)) return false
        text = next
        characters.setText(next)
        end = edge(end, back = false)
        wordEnd = edge(wordEnd, back = false)
        return true
    }

    override fun toString() = text.substring(start, end)

    companion object {
        fun word(text: String, offset: Int): SelectedText? {
            if (offset !in text.indices) return null
            val words = BreakIterator.getWordInstance().also { it.setText(text) }
            val end = words.following(offset)
            val start = words.previous()
            return if (text.substring(start, end).isBlank()) null else SelectedText(text, start, end)
        }
    }
}

/** One of the platform's two handles, with the line edge that it hangs from. */
private class SelectionHandle {
    val caret = RectF()
    private var image: Drawable? = null
    private var left: Boolean? = null

    fun place(style: TextView, leading: Boolean) {
        if (left != leading) image = if (leading) style.textSelectHandleLeft else style.textSelectHandleRight
        left = leading
        val image = image ?: return
        // The point of the platform's handle lies a quarter of its width from one side.
        val x = (caret.left - image.intrinsicWidth * if (leading) 0.75f else 0.25f).roundToInt()
        val y = caret.bottom.roundToInt()
        image.setBounds(x, y, x + image.intrinsicWidth, y + image.intrinsicHeight)
    }

    fun holds(x: Float, y: Float, slop: Int): Boolean {
        val box = image?.bounds ?: return false
        return x >= box.left - slop && x <= box.right + slop && y >= box.top - slop && y <= box.bottom + slop
    }

    fun draw(canvas: Canvas) = image?.draw(canvas)
}

/** A long press that waits for its time, and then the selection that it made. */
internal class TextSelection(
    private val scene: SceneState, private val canvas: ExactCanvasView, private val node: SceneNode, down: MotionEvent,
) : ActionMode.Callback2(), Runnable {
    private val density = canvas.density
    private val generation = node.generation
    private val token = node.inputIdentity()
    private val downX = down.x
    private val downY = down.y
    private val place = FieldPlacement()
    private val toView = Matrix()
    private val toText = Matrix()
    private val clip = RectF()
    private val path = Path()
    private val bounds = RectF()
    private val shownAt = Rect()
    private val menuAt = Rect()
    private val point = FloatArray(2)
    private val style by lazy { TextView(canvas.context) }
    private val ink by lazy { Paint().also { it.color = style.highlightColor } }
    private val first = SelectionHandle()
    private val last = SelectionHandle()
    var range: SelectedText? = null
        private set
    private var menu: ActionMode? = null
    private var glass: Magnifier? = null
    private var back: OnBackInvokedCallback? = null

    /** The handle in the finger, or neither while a long press extends its word. */
    private var handle: SelectionHandle? = null
    private var finger = down.getPointerId(0)
    private var byX = 0f
    private var byY = 0f
    var dragging = false
        private set
    private var pressed = false
    private var tapX = Float.NaN
    private var tapY = 0f

    fun on(view: View) = view === canvas

    fun live() = canvas.isAttachedToWindow && scene.nodes[node.id] === node && node.inputToken === token &&
        node.isSelectable && isCanvasTargetLive(scene, node.id, generation, canvas.renderRootOverride) &&
        range?.follow(node.text) != false

    /** The lines on the screen and where they are, or null while the text is not drawn. */
    private fun lines(): Layout? {
        if (!live()) return null
        var turned = false
        val on = place.resolve(scene, node, canvas.renderRootOverride, density) { id ->
            canvas.gestureTransform(id).also { if (it != null && it.rotateDeg != 0f) turned = true }
        }
        if (!on || turned) return null
        val edges = node.fieldHints
        var left = (edges?.left ?: 0f) * density
        var top = (edges?.top ?: 0f) * density
        val layout = canvas.primitives.linesOf(node, canvas.ink()) { x, y -> left += x; top += y }
        toView.setScale(place.scale, place.scale)
        toView.preTranslate(left, top)
        toView.postTranslate(place.x * density, place.y * density)
        clip.set(place.left, place.top, place.right, place.bottom)
        clip.set(
            (clip.left * place.scale + place.x) * density, (clip.top * place.scale + place.y) * density,
            (clip.right * place.scale + place.x) * density, (clip.bottom * place.scale + place.y) * density,
        )
        return layout.takeIf { toView.invert(toText) }
    }

    private fun offset(layout: Layout, x: Float, y: Float): Int {
        point[0] = x
        point[1] = y
        toText.mapPoints(point)
        return layout.getOffsetForHorizontal(layout.getLineForVertical(point[1].roundToInt()), point[0])
    }

    fun startWaiting() = canvas.postDelayed(this, ViewConfiguration.getLongPressTimeout().toLong())

    fun stopWaiting() = canvas.removeCallbacks(this)

    /** Select the word under the finger. */
    override fun run() {
        scene.held = null
        val layout = lines() ?: return
        val at = offset(layout, downX, downY)
        val line = layout.getLineForVertical(point[1].roundToInt())
        if (point[0] < layout.getLineLeft(line) || point[0] > layout.getLineRight(line)) return
        // The nearest gap can lie behind the character under the finger.
        val before = at > layout.getLineStart(line) &&
            (at >= layout.getLineVisibleEnd(line) || point[0] < layout.getPrimaryHorizontal(at) != layout.isRtlCharAt(at - 1))
        // A press between two words takes the nearer one.
        range = SelectedText.word(node.text, if (before) at - 1 else at)
            ?: SelectedText.word(node.text, if (before) at else at - 1) ?: return
        scene.selection?.clear()
        scene.selection = this
        dragging = true
        pressed = true
        canvas.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
        redraw()
    }

    /** At a soft wrap, the end belongs to the line before it. */
    private fun caret(layout: Layout, at: Int, leading: Boolean, out: RectF): Boolean {
        val character = if (leading) at else at - 1
        val line = layout.getLineForOffset(character)
        val rtl = layout.isRtlCharAt(character)
        val lineRtl = layout.getParagraphDirection(line) < 0
        val x = when {
            line != layout.getLineForOffset(at) -> if (lineRtl) layout.getLineLeft(line) else layout.getLineRight(line)
            rtl != lineRtl -> layout.getSecondaryHorizontal(at)
            else -> layout.getPrimaryHorizontal(at)
        }
        out.set(x, layout.getLineTop(line).toFloat(), x, layout.getLineBottom(line).toFloat())
        toView.mapRect(out)
        return rtl
    }

    fun highlight(target: Canvas, node: SceneNode) {
        val range = range?.takeIf { node === this.node && live() } ?: return
        var left = 0f
        var top = 0f
        val layout = canvas.primitives.linesOf(node, canvas.ink()) { x, y -> left = x; top = y }
        layout.getSelectionPath(range.start, range.end, path)
        path.offset(left, top)
        target.drawPath(path, ink)
    }

    /** Draw the handles over the page and keep the menu beside the selection. */
    fun drawHandles(target: Canvas) {
        val range = range ?: return
        val layout = lines()
        bounds.setEmpty()
        if (layout != null) {
            layout.getSelectionPath(range.start, range.end, path)
            path.computeBounds(bounds, true)
            toView.mapRect(bounds)
            if (!bounds.intersect(clip)) bounds.setEmpty()
            first.place(style, !caret(layout, range.start, true, first.caret))
            last.place(style, caret(layout, range.end, false, last.caret))
            for (at in arrayOf(first, last)) if (shown(at)) at.draw(target)
        }
        // The platform hides the menu while its place is outside the view.
        if (bounds.isEmpty) shownAt.set(0, -2, 1, -1) else bounds.roundOut(shownAt)
        if (shownAt == menuAt) return
        menuAt.set(shownAt)
        menu?.invalidateContentRect()
    }

    private fun shown(handle: SelectionHandle) = !bounds.isEmpty && handle.caret.left in clip.left - 1..clip.right + 1 &&
        handle.caret.bottom in clip.top - 1..clip.bottom + 1

    fun holds(x: Float, y: Float) = handleAt(x, y) != null

    private fun handleAt(x: Float, y: Float): SelectionHandle? =
        listOf(first, last).filter { shown(it) && it.holds(x, y, canvas.touchSlop) }.minByOrNull { abs(x - it.caret.left) }

    fun grab(event: MotionEvent): Boolean {
        tapX = event.x
        tapY = event.y
        val handle = handleAt(event.x, event.y) ?: return false
        this.handle = handle
        finger = event.getPointerId(0)
        byX = handle.caret.left - event.x
        byY = handle.caret.centerY() - event.y
        dragging = true
        canvas.parent?.requestDisallowInterceptTouchEvent(true)
        menu?.hide(ActionMode.DEFAULT_HIDE_DURATION.toLong())
        return true
    }

    fun drag(event: MotionEvent) {
        if (pressed) canvas.yieldTouch(event)
        pressed = false
        val action = event.actionMasked
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) return lift()
        val index = event.findPointerIndex(finger)
        val range = range ?: return
        if (action != MotionEvent.ACTION_MOVE || index < 0 || handle == null && glass == null && !moved(event)) return
        val x = event.getX(index) + byX
        val y = event.getY(index) + byY
        val at = offset(lines() ?: return, x, y)
        if (handle == null) range.extend(at) else range.move(handle === first, at)
        val glass = glass ?: Magnifier.Builder(canvas).build().also { glass = it }
        glass.show(x, y)
        redraw()
    }

    private fun lift() {
        dragging = false
        handle = null
        glass?.dismiss()
        glass = null
        if (menu != null) menu?.hide(0) else open()
        redraw()
    }

    private fun open() {
        menu = canvas.startActionMode(this, ActionMode.TYPE_FLOATING)
        if (Build.VERSION.SDK_INT < 33) return
        // Back ends the selection before it leaves the page.
        val back = OnBackInvokedCallback(::clear)
        canvas.findOnBackInvokedDispatcher()?.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_OVERLAY, back)
        this.back = back
    }

    private fun far(event: MotionEvent, x: Float, y: Float) =
        ExactCanvasView.exceededTouchSlop(event.x - x, event.y - y, canvas.touchSlop.toFloat())

    /** Whether the finger has moved too far to be a press. */
    fun moved(event: MotionEvent) = far(event, downX, downY)

    /** A press beside the handles ends the selection. */
    fun tapped(event: MotionEvent): Boolean {
        if (far(event, tapX, tapY)) tapX = Float.NaN
        return event.actionMasked == MotionEvent.ACTION_UP && !tapX.isNaN()
    }

    private fun redraw() {
        scene.markEnclosingRowDirty(node.id)
        canvas.invalidate()
    }

    fun clear() {
        if (scene.selection === this) scene.selection = null
        dragging = false
        glass?.dismiss()
        val shown = menu
        menu = null
        shown?.finish()
        if (Build.VERSION.SDK_INT >= 33) back?.let { canvas.findOnBackInvokedDispatcher()?.unregisterOnBackInvokedCallback(it) }
        back = null
        redraw()
    }

    override fun onCreateActionMode(mode: ActionMode, menu: Menu): Boolean {
        menu.add(0, android.R.id.copy, 0, android.R.string.copy).setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        menu.add(0, android.R.id.selectAll, 1, android.R.string.selectAll).setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        return true
    }

    override fun onPrepareActionMode(mode: ActionMode, menu: Menu): Boolean {
        val rest = range?.let { it.start > 0 || it.end < it.text.length } == true
        val item = menu.findItem(android.R.id.selectAll)
        if (item.isVisible == rest) return false
        item.isVisible = rest
        return true
    }

    override fun onGetContentRect(mode: ActionMode, view: View, rect: Rect) = rect.set(menuAt)

    override fun onActionItemClicked(mode: ActionMode, item: MenuItem): Boolean {
        val range = range?.takeIf { live() } ?: return false
        if (item.itemId == android.R.id.selectAll) {
            range.all()
            mode.invalidate()
            redraw()
        } else {
            canvas.context.getSystemService(ClipboardManager::class.java)
                .setPrimaryClip(ClipData.newPlainText(null, range.toString()))
            clear()
        }
        return true
    }

    override fun onDestroyActionMode(mode: ActionMode) {
        if (mode === menu) {
            menu = null
            clear()
        }
    }
}

/** Remember a press on a selectable text. It selects a word unless the finger moves or lifts first. */
internal fun SceneState.holdText(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) {
    val node = nodes[hit.textId]?.takeIf { hit.pressableId == 0 && hit.gestures.isEmpty() && it.text.isNotBlank() } ?: return
    held = TextSelection(this, canvas, node, event).also(TextSelection::startWaiting)
}

/** Offer a touch to the handles, or to the long press that waits. False leaves it to the canvas. */
internal fun SceneState.touchSelection(canvas: ExactCanvasView, event: MotionEvent): Boolean {
    val action = event.actionMasked
    held?.let { if (action != MotionEvent.ACTION_MOVE || it.moved(event)) dropHeld() }
    val shown = selection?.takeIf { it.on(canvas) } ?: return false
    if (action == MotionEvent.ACTION_DOWN) return shown.grab(event)
    if (shown.dragging) {
        shown.drag(event)
        return true
    }
    if (shown.tapped(event)) shown.clear()
    return false
}

/** Whether a field takes a press, which ends the selection. A handle can hang over the field. */
internal fun SceneState.leaveSelection(canvas: ExactCanvasView, x: Float, y: Float): Boolean {
    if (selection?.let { it.on(canvas) && it.holds(x, y) } == true) return false
    endSelection(canvas)
    return true
}

internal fun SceneState.drawHighlight(canvas: ExactCanvasView, target: Canvas, node: SceneNode) {
    selection?.let { if (it.on(canvas)) it.highlight(target, node) }
}

internal fun SceneState.drawHandles(canvas: ExactCanvasView, target: Canvas) {
    selection?.let { if (it.on(canvas)) it.drawHandles(target) }
}

private fun SceneState.dropHeld() {
    held?.stopWaiting()
    held = null
}

internal fun SceneState.keepSelection(canvas: ExactCanvasView) {
    selection?.let { if (it.on(canvas) && !it.live()) it.clear() }
}

internal fun SceneState.endSelection(canvas: ExactCanvasView): Boolean {
    if (held?.on(canvas) == true) dropHeld()
    val shown = selection?.takeIf { it.on(canvas) } ?: return false
    shown.clear()
    return true
}

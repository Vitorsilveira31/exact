package exact.android

import android.content.Context
import android.graphics.Rect
import android.os.Build
import android.text.InputType
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.View
import android.view.WindowInsets
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager
import java.text.BreakIterator

internal const val KEY_SURFACES = true
internal const val KEY = 6

/** The element hears keys while it has the focus. */
private const val FLAG_KEYS = 1 shl 14
private const val TAKES_KEYS = FLAG_KEYS or FLAG_FOCUSABLE
/** On a canvas: `inputmode="text"`. */
private const val OPENS_KEYBOARD = 1 shl 8
/** A keyboard may ask to delete more than any line holds. */
private const val MOST_DELETED = 256
/** The last line of a release. */
private const val RELEASED = "\nup"

internal object KeyNative {
    /** Runs the actions of a key. Returns whether one of them called `preventDefault()`. */
    @JvmStatic external fun send(handle: Long, revision: Long, node: Int, generation: Int, key: String, nowMs: Long): Boolean
}

/** A canvas or box with `tabindex` that hears keys. */
internal val SceneNode.takesKeys: Boolean
    get() = flags and (TAKES_KEYS or FLAG_DISABLED) == TAKES_KEYS &&
        (kind == KIND_BOX || kind == KIND_PRESSABLE || kind == KIND_SCROLL)

/** A scroller uses the bits of these flags for its drags. */
private fun SceneNode.hears(focused: Boolean) =
    kind != KIND_SCROLL && if (focused) listensFieldFocus else listensFieldBlur

private val SceneNode.asksForKeys get() = takesKeys && kind != KIND_SCROLL && scrollFlags.toInt() and 16 != 0

internal open class KeyHit : PointerHit() {
    /** The innermost element under the touch that takes keys, unless a control inside it has the touch. */
    var keysId = 0
}

internal fun CanvasHitResult.meetKeys(node: SceneNode) {
    if (keysId == 0 && pressableId == 0 && fieldId == 0 && nativeViewId == 0 && videoTap == null && node.takesKeys) {
        keysId = node.id
    }
}

private class HeldKey(
    val canvas: ExactCanvasView, val node: Int, val generation: Int, val name: String, val code: String,
)

/**
 * The hardware keys that are down, each with the element that heard its press. That element hears the
 * release, once, also when the focus moved, a sheet covers it or the system took the key back.
 */
open class KeyOwner : ExitOwner() {
    private val heldKeys = HashMap<Int, HeldKey>()
    /** The accent of a dead key, for the next character. */
    internal var accent = 0
    /** The new elements with `autofocus`, until a canvas that shows one gives it the keys. */
    internal val newKeys = ArrayList<Int>()

    /** Notes [node], which had the generation [previous] until this update. */
    internal fun noteKeys(node: SceneNode, previous: Int?) {
        if (previous != node.generation && node.asksForKeys) newKeys.add(node.id)
    }

    /** Sends a press to [node]. Returns false for a key that Android can turn into another one. */
    internal fun pressKey(canvas: ExactCanvasView, node: SceneNode, event: KeyEvent, composing: Boolean = false): Boolean {
        val name = keyOf(event) ?: return false
        val old = heldKeys[event.keyCode]
        if (old != null && (event.repeatCount == 0 || old.node != node.id || old.generation != node.generation)) {
            release(event.keyCode, event.modifiers())
        }
        val key = HeldKey(canvas, node.id, node.generation, name, codeOf(event.keyCode))
        heldKeys[event.keyCode] = key
        canvas.sendKey(node.id, event.modifiers() + name, key.code, event.repeatCount > 0, composing)
        return true
    }

    /** Each window calls this before its views hear [event]. */
    internal fun releaseKey(event: KeyEvent) {
        // A canceled release still names the modifiers of the press.
        if (event.action == KeyEvent.ACTION_UP) release(event.keyCode, if (event.isCanceled) "" else event.modifiers())
    }

    /** Another window hears the rest of each key. */
    internal fun releaseKeys() = heldKeys.keys.toList().forEach { release(it, "") }

    private fun release(code: Int, modifiers: String) {
        val key = heldKeys.remove(code) ?: return
        if ((this as SceneState).nodes[key.node]?.generation != key.generation) return
        key.canvas.commitGesture(key.node, KEY, "$modifiers${key.name}\n${key.code}\nfalse\nfalse$RELEASED")
    }
}

/** An editor that lets the page hear a hardware key before the software keyboard and the editor use it. */
internal open class KeyEditText(context: Context) : PillEditText(context) {
    private var keyCanvas: ExactCanvasView? = null
    private var field = 0

    fun hearKeys(canvas: ExactCanvasView, id: Int) {
        keyCanvas = canvas
        field = id
    }

    override fun dispatchKeyEventPreIme(event: KeyEvent): Boolean {
        keyCanvas?.let { hear(it, event) }
        return super.dispatchKeyEventPreIme(event)
    }

    private fun hear(canvas: ExactCanvasView, event: KeyEvent) {
        val node = canvas.scene.nodes[field]
        if (event.action != KeyEvent.ACTION_DOWN) canvas.scene.releaseKey(event)
        else if (node != null && node.flags and (FLAG_KEYS or FLAG_DISABLED) == FLAG_KEYS && !node.inert && !event.isAndroids) {
            canvas.scene.pressKey(canvas, node, event, BaseInputConnection.getComposingSpanStart(text) >= 0)
        }
    }

    /** The window of an alert has no canvas that sees it lose the focus. */
    override fun onWindowFocusChanged(focused: Boolean) {
        super.onWindowFocusChanged(focused)
        if (!focused) keyCanvas?.scene?.releaseKeys()
    }
}

/** The view that has Android's focus for whichever element of the scene takes the keys. */
abstract class KeyCanvas(context: Context) : StopCanvas(context) {
    internal val keys = KeyFocus(this)

    override fun dispatchKeyEvent(event: KeyEvent) = keys.hears(event) || super.dispatchKeyEvent(event)

    override fun onCheckIsTextEditor() = keys.typing

    override fun onCreateInputConnection(attributes: EditorInfo): InputConnection? = keys.connect(attributes)

    override fun onFocusChanged(gained: Boolean, direction: Int, from: Rect?) {
        super.onFocusChanged(gained, direction, from)
        if (!gained) keys.lost()
    }

    override fun onWindowFocusChanged(focused: Boolean) {
        super.onWindowFocusChanged(focused)
        if (focused) return keys.windowReady()
        keys.windowLeft()
        (this as ExactCanvasView).scene.releaseKeys()
    }
}

/** Gives [id] the keys. Returns false for an element that is hidden, disabled, inert or covered. */
internal fun ExactCanvasView.focusKeys(id: Int): Boolean = keys.focus(id)

/** `focus("id")` and `blur()`. An [id] of 0 takes the keys from any element. */
internal fun ExactCanvasView.commandKeys(id: Int, blur: Boolean) {
    when {
        !blur -> keys.focus(id)
        keys.has(id) -> keys.release()
        SURFACE_KEYBOARD -> blurSurface(id)
    }
}

/** An opened dialog starts in its first element with `autofocus`, which can have mounted with the page. */
internal fun ExactCanvasView.autofocusKeys(dialog: Int) {
    fun first(id: Int): SceneNode? {
        val node = scene.nodes[id] ?: return null
        return if (node.asksForKeys) node else node.children.asSequence().mapNotNull(::first).firstOrNull()
    }
    first(dialog)?.let { keys.autofocus(it.id) }
}

/**
 * Learns from [pair] which element of another view has a focus event of this canvas for its other one.
 * [isActive] is false while a dialog or a popover is in front.
 */
internal fun ExactCanvasView.pairKeys(
    isActive: () -> Boolean,
    pair: (id: Int, gen: Int, focused: Boolean, send: (String) -> Unit) -> Unit,
) {
    keys.isActive = isActive
    keys.pair = pair
}

/** The element that takes the keys, or that took them until the canvas [left] the focus. */
internal fun ExactCanvasView.keysNode(left: Boolean): Int? = if (left) keys.left else keys.next

internal fun ExactCanvasView.syncKeys() = keys.sync()

/** Tab moves the focus, and Enter and Space press the element, once the app has let them. */
internal fun ExactActivity.dispatchKeyOnOwner(canvas: ExactCanvasView, rev: Long, node: Int, gen: Int, key: String) {
    checkInputFrame()
    owner.execute {
        val h = sessionHandle
        if (h == 0L) return@execute
        val taken = KeyNative.send(h, rev, node, gen, key, nowMs())
        val chord = key.withoutLocks()
        val after: (KeyFocus.() -> Unit)? = if (taken || key.endsWith(RELEASED)) null else when {
            chord.startsWith("Tab\n") -> { { moveOn(node, View.FOCUS_FORWARD) } }
            chord.startsWith("Shift+Tab\n") -> { { moveOn(node, View.FOCUS_BACKWARD) } }
            "\ntrue\n" in key -> null
            chord.startsWith("Enter\n") -> { { press(node) } }
            chord.startsWith(" \n") -> { { press(node, space = true) } }
            else -> null
        }
        if (after != null) postOwnerResult { canvas.keys.after() }
        drainOwner()
    }
}

/** Which element of one canvas takes the keys, and its connection to the software keyboard (LLP 1172.015 §2.2). */
internal class KeyFocus(private val view: KeyCanvas) {
    private val canvas get() = view as ExactCanvasView
    private val scene get() = canvas.scene
    private val input get() = view.context.getSystemService(InputMethodManager::class.java)
    var id = 0
        private set
    /** The element that had the keys when another view took the focus. */
    var left = 0
        private set
    /** The element that takes the keys once the canvas has the focus. */
    val next get() = if (asks != 0) asks else id
    private var asks = 0
    private var generation = 0
    private var awaitsWindow = false
    /** The element that last heard that it has the focus, and its generation. */
    private var told = 0 to 0
    var isActive: () -> Boolean = { true }
    var pair: (Int, Int, Boolean, (String) -> Unit) -> Unit = { _, _, _, send -> send("") }

    /** Whether the element asks for the software keyboard. */
    var typing = false
        private set

    fun has(id: Int) = this.id != 0 && (id == 0 || id == this.id)

    private fun target(id: Int) = scene.nodes[id]?.takeIf {
        it.takesKeys && it.width > 0f && it.height > 0f &&
            isCanvasTargetLive(scene, id, it.generation, canvas.renderRootOverride)
    }

    private fun current() = if (id != 0) target(id)?.takeIf { it.generation == generation } else null

    fun focus(id: Int): Boolean {
        val node = target(id) ?: return false
        view.stops.leave()
        val arrives = !view.isFocused
        if (arrives && !arrivesFor(id)) {
            forget()
            tell(true)
            return false
        }
        this.id = id
        generation = node.generation
        scene.accent = 0
        typing = node.flags and OPENS_KEYBOARD != 0
        tell(arrives)
        if (SURFACE_KEYBOARD) canvas.blurSurface(0)
        showKeyboard()
        return true
    }

    /** The view that loses the focus names the element that gets it, so [next] has it during the request. */
    private fun arrivesFor(id: Int): Boolean {
        asks = id
        return view.requestFocus().also { asks = 0 }
    }

    fun release() {
        forget()
        tell(false)
        showKeyboard()
    }

    /** Another view took the focus. */
    fun lost() {
        if (typing) view.post {
            if (!typing && view.rootView.findFocus()?.onCheckIsTextEditor() != true) hide()
        }
        left = id
        forget()
        tell(true)
    }

    /** Sends `blur` and then `focus` once the focus moved. It [crosses] to or from another view. */
    private fun tell(crosses: Boolean) {
        val old = told
        val new = id to if (id == 0) 0 else generation
        if (new == old) return
        told = new
        send(old, false, new, crosses)
        send(new, true, old, crosses)
    }

    private fun send(to: Pair<Int, Int>, focused: Boolean, other: Pair<Int, Int>, crosses: Boolean) {
        val (id, gen) = to
        if (scene.nodes[id]?.takeIf { it.generation == gen }?.hears(focused) != true) return
        val event = if (focused) ExactActivity.NATIVE_EVENT_FOCUS else ExactActivity.NATIVE_EVENT_BLUR
        if (crosses) return pair(id, gen, focused) { canvas.commitGesture(id, event, it) }
        canvas.commitGesture(id, event, if (FOCUS_PAIRS && other.first != 0) "${other.first} ${other.second}" else "")
    }

    /** Gives a new element the keys, unless the person types or something else took them first. */
    fun autofocus(id: Int) {
        scene.newKeys.remove(id)
        val gen = scene.nodes[id]?.generation
        view.post {
            val typesElsewhere = !view.isFocused && view.rootView.findFocus()?.onCheckIsTextEditor() == true
            if (this.id == 0 && isActive() && !typesElsewhere && scene.nodes[id]?.generation == gen) focus(id)
        }
    }

    private fun forget() {
        id = 0
        typing = false
        awaitsWindow = false
    }

    /** The scene changed. */
    fun sync() {
        if (id != 0) follow()
        if (scene.newKeys.isEmpty() || !isActive()) return
        scene.newKeys.firstOrNull { target(it) != null }?.let(::autofocus)
    }

    private fun follow() {
        val node = current() ?: return release()
        val types = node.flags and OPENS_KEYBOARD != 0
        if (types == typing) return
        typing = types
        showKeyboard()
    }

    private fun showKeyboard() {
        input?.restartInput(view)
        if (!typing) return hide()
        // Android connects the keyboard after the focus change.
        view.post {
            awaitsWindow = typing && !view.hasWindowFocus()
            if (typing && !awaitsWindow) input?.showSoftInput(view, 0)
        }
    }

    private fun hide() {
        input?.hideSoftInputFromWindow(view.windowToken, 0)
    }

    /** A sheet or another app is in front. The keyboard closes, and comes back with the window if it was open. */
    fun windowLeft() {
        if (typing && view.rootWindowInsets?.showKeyboard() == true) awaitsWindow = true
    }

    fun windowReady() {
        if (awaitsWindow) showKeyboard()
    }

    fun moveOn(from: Int, direction: Int) {
        if (current()?.id != from) return
        view.focusSearch(direction)?.takeIf { it !== view }?.requestFocus(direction)
    }

    fun press(from: Int, space: Boolean = false) {
        val node = current() ?: return
        if (node.id == from && node.isPressable && !(space && node.role == ROLE_LINK)) canvas.ax.press(node)
    }

    fun connect(attributes: EditorInfo): InputConnection? {
        if (!typing) return null
        attributes.inputType = InputType.TYPE_NULL
        attributes.imeOptions = EditorInfo.IME_ACTION_NONE or EditorInfo.IME_FLAG_NO_FULLSCREEN or
            EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
        return Keyboard()
    }

    /** Returns whether the key goes no further. */
    fun hears(event: KeyEvent, soft: Boolean = false): Boolean {
        val node = current() ?: return false
        if (event.isAndroids) return false
        if (event.action == KeyEvent.ACTION_DOWN) {
            if (soft) type(event.modifiers() + (scene.keyOf(event) ?: return false), event.repeatCount > 0)
            else if (!scene.pressKey(canvas, node, event)) return false
        }
        // Chords with Meta are Android's too.
        return !event.isMetaPressed
    }

    /** A software keyboard names no key that stays down. */
    private fun type(key: String, repeats: Boolean = false) {
        val node = current() ?: return
        canvas.sendKey(node.id, key, repeats = repeats)
        canvas.sendKey(node.id, key, end = RELEASED)
    }

    private fun typeAll(text: CharSequence) {
        val whole = text.toString()
        val characters = BreakIterator.getCharacterInstance().apply { setText(whole) }
        var from = characters.first()
        var to = characters.next()
        while (to != BreakIterator.DONE) {
            when (val character = whole.substring(from, to)) {
                "\n", "\r", "\r\n" -> type("Enter")
                "\t" -> type("Tab")
                else -> type(character)
            }
            from = to
            to = characters.next()
        }
    }

    /**
     * Each edit of the software keyboard is a key. The connection holds no text, so a delete arrives
     * with nothing before the caret. `TYPE_NULL` asks for no suggestions or corrections.
     */
    private inner class Keyboard : BaseInputConnection(view, false) {
        private var composed: CharSequence = ""

        override fun commitText(text: CharSequence, position: Int): Boolean {
            composed = ""
            typeAll(text)
            return true
        }

        override fun setComposingText(text: CharSequence, position: Int): Boolean {
            composed = text.toString()
            return true
        }

        override fun finishComposingText(): Boolean = commitText(composed, 1)

        override fun deleteSurroundingText(before: Int, after: Int): Boolean {
            repeat(before.coerceAtMost(MOST_DELETED)) { type("Backspace") }
            repeat(after.coerceAtMost(MOST_DELETED)) { type("Delete") }
            return true
        }

        override fun deleteSurroundingTextInCodePoints(before: Int, after: Int) = deleteSurroundingText(before, after)

        override fun performEditorAction(action: Int): Boolean {
            type("Enter")
            return true
        }

        // A key sent through the window would arrive after text that the keyboard commits later.
        override fun sendKeyEvent(event: KeyEvent) = hears(event, soft = true) || super.sendKeyEvent(event)
    }
}

private fun ExactCanvasView.sendKey(
    id: Int, key: String, code: String = "", repeats: Boolean = false, composing: Boolean = false, end: String = "",
) = commitGesture(id, KEY, "$key\n$code\n$repeats\n$composing$end")

/** Android keeps the volume keys, Back and the like for itself. */
private val KeyEvent.isAndroids get() = isSystem || keyCode == KeyEvent.KEYCODE_BACK

/** The key's name in a `KeyboardEvent`, or null for a key that Android can turn into another one. */
private fun KeyOwner.keyOf(event: KeyEvent): String? = when (event.keyCode) {
    KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> "Enter"
    KeyEvent.KEYCODE_SPACE -> " "
    KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_SHIFT_RIGHT -> "Shift"
    KeyEvent.KEYCODE_CTRL_LEFT, KeyEvent.KEYCODE_CTRL_RIGHT -> "Control"
    KeyEvent.KEYCODE_ALT_LEFT, KeyEvent.KEYCODE_ALT_RIGHT -> "Alt"
    KeyEvent.KEYCODE_META_LEFT, KeyEvent.KEYCODE_META_RIGHT -> "Meta"
    else -> named(event.keyCode) ?: characterOf(event)
}

private fun KeyOwner.characterOf(event: KeyEvent): String? {
    val chord = event.isCtrlPressed || event.isMetaPressed
    var character = if (chord) 0 else event.unicodeChar
    // With Alt, many layouts have no character. The key then has its own.
    if (character == 0) {
        character = event.getUnicodeChar(
            event.metaState and (KeyEvent.META_SHIFT_MASK or KeyEvent.META_CAPS_LOCK_ON or KeyEvent.META_NUM_LOCK_ON),
        )
    }
    if (character == 0) return null
    if (character and KeyCharacterMap.COMBINING_ACCENT != 0) {
        accent = character and KeyCharacterMap.COMBINING_ACCENT_MASK
        return "Dead"
    }
    val joined = if (accent == 0) 0 else KeyEvent.getDeadChar(accent, character)
    accent = 0
    return String(Character.toChars(if (joined != 0) joined else character))
}

@Suppress("DEPRECATION")
private fun WindowInsets.showKeyboard() =
    if (Build.VERSION.SDK_INT >= 30) isVisible(WindowInsets.Type.ime()) else systemWindowInsetBottom > stableInsetBottom

private fun KeyEvent.modifiers() = buildString {
    append(locks())
    if (isShiftPressed) append("Shift+")
    if (isCtrlPressed) append("Control+")
    if (isAltPressed) append("Alt+")
    if (isMetaPressed) append("Meta+")
}

/** The key's place on the keyboard, as [UI Events](https://www.w3.org/TR/uievents-code/) names it. */
private fun codeOf(key: Int): String = named(key) ?: when (key) {
    in KeyEvent.KEYCODE_A..KeyEvent.KEYCODE_Z -> "Key${'A' + (key - KeyEvent.KEYCODE_A)}"
    in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 -> "Digit${key - KeyEvent.KEYCODE_0}"
    in KeyEvent.KEYCODE_NUMPAD_0..KeyEvent.KEYCODE_NUMPAD_9 -> "Numpad${key - KeyEvent.KEYCODE_NUMPAD_0}"
    KeyEvent.KEYCODE_ENTER -> "Enter"
    KeyEvent.KEYCODE_SPACE -> "Space"
    KeyEvent.KEYCODE_MINUS -> "Minus"
    KeyEvent.KEYCODE_EQUALS -> "Equal"
    KeyEvent.KEYCODE_LEFT_BRACKET -> "BracketLeft"
    KeyEvent.KEYCODE_RIGHT_BRACKET -> "BracketRight"
    KeyEvent.KEYCODE_BACKSLASH -> "Backslash"
    KeyEvent.KEYCODE_SEMICOLON -> "Semicolon"
    KeyEvent.KEYCODE_APOSTROPHE -> "Quote"
    KeyEvent.KEYCODE_GRAVE -> "Backquote"
    KeyEvent.KEYCODE_COMMA -> "Comma"
    KeyEvent.KEYCODE_PERIOD -> "Period"
    KeyEvent.KEYCODE_SLASH -> "Slash"
    KeyEvent.KEYCODE_NUMPAD_ENTER -> "NumpadEnter"
    KeyEvent.KEYCODE_NUMPAD_ADD -> "NumpadAdd"
    KeyEvent.KEYCODE_NUMPAD_SUBTRACT -> "NumpadSubtract"
    KeyEvent.KEYCODE_NUMPAD_MULTIPLY -> "NumpadMultiply"
    KeyEvent.KEYCODE_NUMPAD_DIVIDE -> "NumpadDivide"
    KeyEvent.KEYCODE_NUMPAD_DOT -> "NumpadDecimal"
    KeyEvent.KEYCODE_SHIFT_LEFT -> "ShiftLeft"
    KeyEvent.KEYCODE_SHIFT_RIGHT -> "ShiftRight"
    KeyEvent.KEYCODE_CTRL_LEFT -> "ControlLeft"
    KeyEvent.KEYCODE_CTRL_RIGHT -> "ControlRight"
    KeyEvent.KEYCODE_ALT_LEFT -> "AltLeft"
    KeyEvent.KEYCODE_ALT_RIGHT -> "AltRight"
    KeyEvent.KEYCODE_META_LEFT -> "MetaLeft"
    KeyEvent.KEYCODE_META_RIGHT -> "MetaRight"
    else -> ""
}

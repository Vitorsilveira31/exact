package exact.android

import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.KeyboardShortcutGroup
import android.view.KeyboardShortcutInfo
import android.view.Menu
import android.view.Window
import android.widget.EditText
import java.nio.ByteBuffer

internal const val SHORTCUTS = true

/** The tag, modifiers and key names of `shortcuts.rs`. */
private const val CHORDS = 0x27
private const val SHIFT = 1
private const val CONTROL = 2
private const val ALT = 4

internal class Chord(val held: Int, val key: String)

/** The buttons with `aria-keyshortcuts` and their chords. */
open class ShortcutOwner : KeyOwner() {
    internal val shortcuts = HashMap<SceneNode, List<Chord>>()
    /** The held keys that pressed a button. No view hears the rest of such a key, in any window. */
    internal val usedKeys = HashSet<Int>()
}

/** Adds the buttons to the list that Android shows for Meta+/. */
open class ShortcutActivity : AudioActivity() {
    override fun onProvideKeyboardShortcuts(data: MutableList<KeyboardShortcutGroup>, menu: Menu?, deviceId: Int) {
        super.onProvideKeyboardShortcuts(data, menu, deviceId)
        val keys = (this as ExactActivity).run { scene.listShortcuts(dialogHost) }
        if (keys.isNotEmpty()) data += KeyboardShortcutGroup(applicationInfo.loadLabel(packageManager), keys)
    }
}

internal fun SceneState.readShortcuts(node: SceneNode, buf: ByteBuffer) {
    if (buf.get(buf.position()).toInt() != CHORDS) return forgetShortcuts(node)
    buf.get()
    shortcuts[node] = List(buf.get().toInt() and 0xFF) { Chord(buf.get().toInt(), readUtf8(buf)) }
}

internal fun SceneState.forgetShortcuts(node: SceneNode) {
    shortcuts.remove(node)
}

/**
 * Presses the button that the key names. A text field keeps the keys that edit it, and any other
 * focused view hears the key first. Returns whether the key goes no further.
 */
internal fun SceneState.pressShortcut(
    window: Window, event: KeyEvent, dialogs: ExactDialogHost, press: (Long, Int, Int) -> Unit,
): Boolean {
    val code = event.keyCode
    if (event.action == KeyEvent.ACTION_UP) {
        // A window that closes hears a canceled release. The next window hears the real one.
        return if (event.isCanceled) code in usedKeys else usedKeys.remove(code)
    }
    if (event.repeatCount == 0) usedKeys.remove(code) else if (code in usedKeys) return true
    if (shortcuts.isEmpty() || event.action != KeyEvent.ACTION_DOWN || event.isMetaPressed) return false
    val field = window.currentFocus is EditText
    if (field && event.edits()) return false
    val button = shortcutButtons(dialogs) { chords -> chords.any(event::isChord) }.firstOrNull {
        code != KeyEvent.KEYCODE_ESCAPE || dialogs.leavesEscape(windowRoot(it))
    } ?: return false
    if (!field && window.superDispatchKeyEvent(event)) return true
    if (event.repeatCount == 0) {
        usedKeys += code
        press(revision, button.id, button.generation)
    }
    return true
}

/** The dialog that a node is in, or 0 for the page. */
private fun SceneState.windowRoot(node: SceneNode): Int =
    generateSequence(node) { nodes[it.parentId] }.take(MAX_SCENE_DEPTH).find { it.isDialogRoot }?.id ?: 0

/** The buttons that a person can press now and whose chords match: the front window first, each in reading order. */
private fun SceneState.shortcutButtons(dialogs: ExactDialogHost, matches: (List<Chord>) -> Boolean): List<SceneNode> {
    val found = HashSet<SceneNode>()
    for ((node, chords) in shortcuts) {
        if (!node.isPressable || node.isDisabled || node.width <= 0f && node.height <= 0f || !matches(chords)) continue
        val root = windowRoot(node)
        if (dialogs.isExposed(root) && isCanvasTargetLive(this, node.id, node.generation, root)) found += node
    }
    if (found.size < 2) return found.toList()
    val ordered = ArrayList<SceneNode>(found.size)
    fun visit(id: Int) {
        val node = nodes[id] ?: return
        if (node in found) ordered += node
        for (child in if (PAINT_ORDER) node.readingChildren else node.children) visit(child)
    }
    roots.forEach(::visit)
    return ordered.sortedByDescending { dialogs.depth(windowRoot(it)) }
}

private fun KeyEvent.isChord(chord: Chord): Boolean {
    val held = (if (isShiftPressed) SHIFT else 0) or (if (isCtrlPressed) CONTROL else 0) or (if (isAltPressed) ALT else 0)
    val name = keyName(keyCode)
    if (name != null) return chord.held == held && chord.key == name
    if (chord.held == held && (chord.key == character(0) || held > SHIFT && chord.key == latinLetter())) return true
    // `?` and `+` need Shift or Alt on many keyboards. The chord does not have to name the one that types it.
    val extra = chord.held xor held
    val typing = metaState and (KeyEvent.META_SHIFT_MASK or KeyEvent.META_ALT_MASK)
    return chord.held and extra == 0 && extra and CONTROL == 0 &&
        chord.key == character(typing) && !chord.key[0].isLetter() &&
        (extra and SHIFT == 0 || chord.key != character(typing and KeyEvent.META_SHIFT_MASK.inv())) &&
        (extra and ALT == 0 || chord.key != character(typing and KeyEvent.META_ALT_MASK.inv()))
}

/** The character of the key with the given modifiers, or an empty string. */
private fun KeyEvent.character(modifiers: Int): String {
    val character = getUnicodeChar(modifiers or (metaState and KeyEvent.META_NUM_LOCK_ON)) and KeyCharacterMap.COMBINING_ACCENT_MASK
    return if (character == 0) "" else String(Character.toChars(character)).lowercase()
}

/** A keyboard for another script has Latin letters for chords such as Ctrl+K. */
private fun KeyEvent.latinLetter(): String? =
    if (keyCode in KeyEvent.KEYCODE_A..KeyEvent.KEYCODE_Z) "${'a' + (keyCode - KeyEvent.KEYCODE_A)}" else null

/** The lowercase name of a key that types no visible character. */
private fun keyName(key: Int): String? = when (key) {
    KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> "enter"
    KeyEvent.KEYCODE_SPACE -> " "
    else -> named(key)?.lowercase()
}

/** Whether a text field types the key, moves its caret or edits with it. */
private fun KeyEvent.edits(): Boolean = when (keyCode) {
    KeyEvent.KEYCODE_ESCAPE, in KeyEvent.KEYCODE_F1..KeyEvent.KEYCODE_F12 -> false
    KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT,
    KeyEvent.KEYCODE_MOVE_HOME, KeyEvent.KEYCODE_MOVE_END,
    KeyEvent.KEYCODE_DEL, KeyEvent.KEYCODE_FORWARD_DEL, KeyEvent.KEYCODE_INSERT,
    -> true
    KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_C, KeyEvent.KEYCODE_V, KeyEvent.KEYCODE_X, KeyEvent.KEYCODE_Y, KeyEvent.KEYCODE_Z,
    -> !isAltPressed || types()
    else -> types()
}

private fun KeyEvent.types() = !isCtrlPressed && (!isAltPressed || unicodeChar != 0)

private fun SceneState.listShortcuts(dialogs: ExactDialogHost) = shortcutButtons(dialogs) { true }.flatMap { button ->
    val label = button.label.ifEmpty { StringBuilder().also { descendantText(button, it) }.toString() }
    shortcuts.getValue(button).mapNotNull { chord ->
        val modifiers = (if (chord.held and SHIFT != 0) KeyEvent.META_SHIFT_ON else 0) or
            (if (chord.held and CONTROL != 0) KeyEvent.META_CTRL_ON else 0) or
            (if (chord.held and ALT != 0) KeyEvent.META_ALT_ON else 0)
        // The center key of a D-pad has a lower code than Enter and the same name.
        val code = if (chord.key == "enter") KeyEvent.KEYCODE_ENTER else (1..KeyEvent.getMaxKeyCode()).find { keyName(it) == chord.key }
        if (code != null) KeyboardShortcutInfo(label, code, modifiers)
        else chord.key.singleOrNull()?.let { KeyboardShortcutInfo(label, it, modifiers) }
    }
}

package exact.android

import android.app.Activity
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Rect
import android.text.SpannableString
import android.text.Spanned
import android.text.style.ForegroundColorSpan
import android.util.TypedValue
import android.view.ContextThemeWrapper
import android.view.Gravity
import android.view.View
import android.widget.PopupMenu
import exact.android.power.WINDOW_REQUESTS
import exact.android.power.secureNewWindow
import java.nio.ByteBuffer
import kotlin.math.roundToInt

internal const val SELECT_MENUS = true

/** An option of a select. [row] names its place in the scene to the session. */
internal data class Choice(val row: Long, val title: String, val value: String, val enabled: Boolean)

/** The label of a group. Nobody can choose it. */
internal val Choice.isHeading get() = row == -1L

/** The options after it stand in no group. */
internal val Choice.endsGroup get() = row == -2L

/** A select's options in order, and the index of the one its button names, or -1. */
internal data class Choices(val options: List<Choice>, val selected: Int)

internal class OpenMenu(val live: () -> Boolean) {
    var dismiss: () -> Unit = {}
}

// Only products with a select add this state to the scene.
open class SelectHost : ExactPickerHost() {
    internal val selects = HashMap<Int, Choices>()
    internal var openMenu: OpenMenu? = null

    internal fun dismissMenu() {
        val menu = openMenu ?: return
        openMenu = null
        menu.dismiss()
    }

    internal fun reconcileMenu() {
        if (openMenu?.live?.invoke() == false) dismissMenu()
    }
}

internal fun SceneState.clearSelects(hardReset: Boolean) {
    if (hardReset) dismissMenu()
    selects.clear()
}

internal fun SceneState.removeSelect(id: Int) {
    selects.remove(id)
}

internal fun SceneState.isSelect(id: Int) = id in selects

/** Read the options, which replace the tail that a field would have. */
internal fun SceneState.readSelect(node: SceneNode, buf: ByteBuffer): FieldHints? {
    val selected = buf.int
    val options = List(buf.int) { Choice(buf.long, readUtf8(buf), readUtf8(buf), buf.get() != 0.toByte()) }
    selects[node.id] = Choices(options, selected)
    if (node.label.isNotEmpty() && node.text.isNotEmpty()) node.label = "${node.label}, ${node.text}"
    return null
}

/**
 * Take over from any open menu, unless the select cannot open one. New options leave the menu as it
 * is, so that no other option comes under a finger. The session finds the chosen one again. The menu
 * closes when nothing is left to choose.
 */
internal fun SceneState.beginMenu(id: Int, generation: Int, root: Int): OpenMenu? {
    val menu = OpenMenu {
        val node = nodes[id]
        node != null && isCanvasTargetLive(this, id, generation, root) && node.isPressable && !node.isDisabled &&
            !node.isPointerNone && selects[id]?.options.orEmpty().any { it.enabled }
    }
    if (!menu.live()) return null
    dismissMenu()
    openMenu = menu
    return menu
}

private inline fun SceneState.choose(menu: OpenMenu, choices: Choices, index: Int, commit: (String) -> Unit) {
    if (openMenu === menu && menu.live()) {
        openMenu = null
        val choice = choices.options[index]
        commit("${choice.row}\u0000${choice.title}\u0000${choice.value}")
    }
}

@Suppress("NOTHING_TO_INLINE")
private inline fun SceneState.closed(menu: OpenMenu, canvas: ExactCanvasView, anchor: View) {
    canvas.removeView(anchor)
    if (openMenu === menu) openMenu = null
}

/**
 * [title] in the disabled look of [colours]. From Android 16 on, the platform's themes give the titles of
 * menu and list rows one colour for every state, so that only the radio button would look disabled.
 */
internal fun Context.disabledTitle(title: CharSequence, colours: ColorStateList): CharSequence {
    val usual = colours.defaultColor
    // An empty state set is a disabled view.
    var ink = colours.getColorForState(intArrayOf(), usual)
    if (ink == usual) {
        val alpha = TypedValue()
        theme.resolveAttribute(android.R.attr.disabledAlpha, alpha, true)
        ink = (usual and 0xffffff) or ((Color.alpha(usual) * alpha.float).roundToInt() shl 24)
    }
    return SpannableString(title).apply {
        setSpan(ForegroundColorSpan(ink), 0, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    }
}

/** What a popup menu shows for [choice]. A heading is no choice and keeps its look. */
private fun Context.menuTitle(choice: Choice): CharSequence {
    if (choice.enabled || choice.isHeading) return choice.title
    val style = TypedValue()
    theme.resolveAttribute(android.R.attr.textAppearanceLargePopupMenu, style, true)
    val row = obtainStyledAttributes(style.resourceId, intArrayOf(android.R.attr.textColor))
    val colours = row.getColorStateList(0)
    row.recycle()
    return if (colours == null) choice.title else disabledTitle(choice.title, colours)
}

/** Whether [id] is a select, whose press this handled. */
internal fun SceneState.showMenu(
    activity: Activity,
    id: Int,
    generation: Int,
    dark: Boolean,
    canvas: ExactCanvasView,
    commit: (String) -> Unit,
): Boolean {
    val choices = selects[id] ?: return false
    val shown = (canvas.accessibilityNodeProvider as CanvasAccessibility).shownBounds(id) ?: return true
    val menu = beginMenu(id, generation, canvas.renderRootOverride) ?: return true
    val bounds = Rect(shown)
    val origin = IntArray(2).also(canvas::getLocationOnScreen)
    bounds.offset(-origin[0], -origin[1])
    val anchor = View(canvas.context)
    anchor.importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
    canvas.addView(anchor)
    anchor.layout(bounds.left, bounds.top, bounds.right, bounds.bottom)
    // START resolves against the anchor, which can differ from the window.
    val rtl = nodes.getValue(id).flags and FLAG_LAYOUT_RTL != 0
    val direction = if (rtl) View.LAYOUT_DIRECTION_RTL else View.LAYOUT_DIRECTION_LTR
    anchor.layoutDirection = direction
    val theme = if (dark) android.R.style.Theme_DeviceDefault else android.R.style.Theme_DeviceDefault_Light
    val themed = ContextThemeWrapper(activity, theme)
    if (OPTION_LINES && hasLines(choices)) {
        menu.dismiss = showRows(
            themed, anchor, choices, direction,
            { index -> choose(menu, choices, index, commit) }, { closed(menu, canvas, anchor) },
        )
        return true
    }
    val popup = PopupMenu(themed, anchor, Gravity.START)
    if (OPTION_GROUPS) {
        popup.menu.addSections(choices, themed::menuTitle)
    } else {
        choices.options.forEachIndexed { index, choice ->
            popup.menu.add(0, index, index, themed.menuTitle(choice)).isEnabled = choice.enabled
        }
        popup.menu.setGroupCheckable(0, true, true)
        if (choices.selected >= 0) popup.menu.getItem(choices.selected).isChecked = true
    }
    popup.setOnMenuItemClickListener { item ->
        choose(menu, choices, item.itemId, commit)
        true
    }
    menu.dismiss = popup::dismiss
    popup.setOnDismissListener { closed(menu, canvas, anchor) }
    popup.show()
    if (WINDOW_REQUESTS) themed.secureNewWindow()
    return true
}

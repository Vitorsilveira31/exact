package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder

internal fun testSelectMenus(emptyScene: () -> ByteArray) {
    val sizes = listOf(Choice(1L shl 32 or 8, "Small", "s", true), Choice(9, "Large", "l", false), Choice(10, "None", "", true))
    var revision = 0L
    fun delta(options: List<Choice>, selected: Int, whole: Boolean = false): ByteArray {
        val buf = ByteBuffer.allocate(512).order(ByteOrder.LITTLE_ENDIAN)
        fun string(text: String) {
            val bytes = text.toByteArray()
            buf.putInt(bytes.size).put(bytes)
        }
        buf.putLong(++revision).putInt(1).put(if (whole) 1.toByte() else 0.toByte())
        buf.putInt(1).putInt(7).putInt(0).putInt(0)
        buf.putInt(1).putInt(7)
        val mask = MASK_TEXT_STR or MASK_META_STR
        buf.put((if (whole) mask or MASK_GEOM else mask).toByte())
        if (whole) {
            buf.putInt(4).put(KIND_BUTTON.toByte()).put(ROLE_NONE.toByte())
            buf.putInt(FLAG_PRESSABLE).putInt(0)
            buf.putFloat(0f).putFloat(0f).putFloat(150f).putFloat(44f).put(0.toByte())
        }
        string(if (selected < 0) "" else options[selected].title)
        string("Size")
        string("size")
        string("")
        string("")
        buf.put(8.toByte()).putInt(selected).putInt(options.size)
        for (option in options) {
            buf.putLong(option.row)
            string(option.title)
            string(option.value)
            buf.put(if (option.enabled) 1.toByte() else 0.toByte())
        }
        repeat(4) { buf.putInt(0) }
        return buf.array().copyOf(buf.position())
    }

    val scene = SceneState()
    scene.applyDelta(delta(sizes, 0, whole = true))
    val node = scene.nodes.getValue(7)
    requireHybridEquals("Small", scene.buttonCaption(node).title.toString(), "the button names the option")
    requireHybridEquals("Size, Small", node.label, "accessible name and value")
    requireHybridEquals(Choices(sizes, 0), scene.selects[7], "ordered options")
    requireHybridEquals(false, scene.recordsPress(7), "a press opens the menu")
    var dismissed = 0
    fun tap() = scene.beginMenu(7, scene.nodes.getValue(7).generation, 0)?.apply { dismiss = { dismissed++ } }
    for (flag in listOf(FLAG_DISABLED, FLAG_COVERED)) {
        node.flags = FLAG_PRESSABLE or flag
        requireHybridEquals(null, tap(), "a blocked select stays closed")
    }
    node.flags = FLAG_PRESSABLE
    requireHybridEquals(null, scene.beginMenu(7, node.generation + 1, 0), "a press on a replaced select")

    val open = checkNotNull(tap())
    scene.applyDelta(delta(sizes, 0))
    check(open.live() && dismissed == 0) { "the same options leave the menu open" }
    val renamed = listOf(sizes[2], sizes[0].copy(title = "Short"))
    scene.applyDelta(delta(renamed, 1))
    check(open.live() && dismissed == 0 && scene.openMenu === open) { "other options leave the menu open" }
    requireHybridEquals("Size, Short", node.label, "renamed selection")
    requireHybridEquals(Choices(renamed, 1), scene.selects[7], "the next menu has the new options")
    scene.applyDelta(delta(renamed, -1))
    check(open.live() && dismissed == 0) { "a lost selection leaves the menu open" }
    requireHybridEquals("", scene.buttonCaption(node).title.toString(), "no option has the bound value")
    checkNotNull(tap())
    check(dismissed == 1 && scene.openMenu !== open) { "one menu at a time" }
    val blocked = checkNotNull(scene.openMenu)
    node.flags = FLAG_PRESSABLE or FLAG_DISABLED
    scene.reconcileMenu()
    check(!blocked.live() && dismissed == 2) { "a disabled select closes its menu" }
    node.flags = FLAG_PRESSABLE
    for (left in listOf(emptyList(), renamed.map { it.copy(enabled = false) })) {
        scene.applyDelta(delta(renamed, 1))
        val emptied = checkNotNull(tap())
        val before = dismissed
        scene.applyDelta(delta(left, -1))
        check(!emptied.live() && dismissed == before + 1) { "a menu closes when nothing is left to choose" }
    }
    requireHybridEquals(null, tap(), "nothing to choose")
    requireHybridEquals("Size", node.label, "no selection to read")
    scene.applyDelta(delta(renamed, 1))
    val rows = listOf(
        Choice(-1, "Common", "", false), sizes[0], Choice(-1, "Rare", "", false), Choice(11, "Huge\t\nTwice as wide", "h", true),
    )
    scene.applyDelta(delta(rows, 1))
    requireHybridEquals(Choices(rows, 1), scene.selects[7], "rows of a menu with groups")
    requireHybridEquals(listOf(true, false, true, false), rows.map { it.isHeading }, "headings")
    checkNotNull(tap())
    scene.applyDelta(delta(rows.map { it.copy(enabled = false) }, 1))
    requireHybridEquals(null, tap(), "headings leave nothing to choose")
    scene.applyDelta(delta(renamed, 1))
    val removed = checkNotNull(tap())
    scene.applyDelta(emptyScene())
    check(scene.selects.isEmpty() && !removed.live()) { "a removed select closes its menu and drops its options" }
    scene.applyDelta(delta(sizes, 0, whole = true))
    val before = dismissed
    checkNotNull(tap())
    scene.resetOnDecodeFailure()
    check(scene.selects.isEmpty() && dismissed == before + 1) { "a reset closes the menu" }
}

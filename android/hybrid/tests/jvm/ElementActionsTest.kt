package exact.android

import android.content.Context
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction
import java.nio.ByteBuffer
import java.nio.ByteOrder

private fun expectEqual(expected: Any?, actual: Any?, what: String) =
    check(expected == actual) { "$what: expected $expected, got $actual" }

/** TalkBack lists the actions of an element, and running one presses the button it names. */
internal fun testElementActions() {
    val view = ExactCanvasView(Context()).apply { setSizeForTest(200, 200) }
    val scene = SceneState().apply { roots = intArrayOf(1) }
    fun button(id: Int, y: Float) =
        NativeViewHostTest.addNode(scene, id, 1, KIND_BUTTON, y = y, h = 40f, flags = FLAG_PRESSABLE)
    NativeViewHostTest.addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3, 4, 5))
    val boxes = NativeViewHostTest.addNode(scene, 2, 1, KIND_TEXT, h = 40f).apply { text = "2 boxes" }
    val reset = button(3, 50f).apply { label = "Reset" }
    button(4, 100f).apply { text = "Clear" }
    val crates = NativeViewHostTest.addNode(scene, 5, 1, KIND_TEXT, y = 150f, h = 40f).apply { text = "3 crates" }
    // The buttons 4, 3 and 9, of which the last is gone.
    val record = ByteBuffer.allocate(18).order(ByteOrder.LITTLE_ENDIAN)
    record.put(0x23).putInt(3).putInt(4).putInt(3).putInt(9).put(0).flip()
    scene.readElementActions(boxes, record)
    expectEqual(1, record.remaining(), "the record ends before the next one")
    record.rewind()
    scene.readElementActions(crates, record)

    val presses = mutableListOf<Pair<Int, Int>>()
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, id, generation -> presses += id to generation }, { _, _ -> })
    fun actions(): List<AccessibilityAction> =
        ax.createAccessibilityNodeInfo(2)!!.actionList.filter { it.label != null }
    fun expect(vararg names: String) =
        expectEqual(names.toList(), actions().map { it.label.toString() }, "the offered actions")

    expect("Clear", "Reset")
    val run = actions().last().id
    expectEqual(true, ax.performAction(2, run, null), "run Reset")
    expectEqual(listOf(3 to reset.generation), presses, "Reset is pressed")

    // The button that took the place of the one TalkBack read is not pressed.
    ax.createAccessibilityNodeInfo(5)
    reset.generation++
    expectEqual(false, ax.performAction(2, run, null), "run an earlier action")
    expect("Clear", "Reset")
    expectEqual(false, ax.performAction(5, run, null), "run the earlier action of another element")
    expectEqual(true, ax.performAction(2, run, null), "run the new action")

    val flags = reset.flags
    val width = reset.width
    for (hide in listOf<() -> Unit>(
        { reset.flags = flags or FLAG_DISABLED }, { reset.flags = flags or FLAG_COVERED },
        { reset.flags = flags or FLAG_AX_HIDDEN }, { reset.inert = true }, { reset.width = 0f },
        { reset.flags = flags or FLAG_DIALOG_ROOT },
    )) {
        hide()
        expect("Clear")
        expectEqual(false, ax.performAction(2, run, null), "run an action that is gone")
        reset.flags = flags
        reset.inert = false
        reset.width = width
    }
    expectEqual(2, presses.size, "presses")

    scene.readElementActions(boxes, ByteBuffer.wrap(byteArrayOf(0)))
    expect()
    testClosedRows()
}

/** Two rows show no Delete. Each part of a row offers its own row's, in either direction. */
private fun testClosedRows() = listOf(false, true).forEach { rtl ->
    val view = ExactCanvasView(Context()).apply { setSizeForTest(200, 200) }
    val scene = SceneState().apply { roots = intArrayOf(1) }
    NativeViewHostTest.addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(10, 20))
    for (row in listOf(10, 20)) {
        val scroll = NativeViewHostTest.addNode(
            scene, row, 1, KIND_SCROLL, y = row * 5f - 50f, w = 200f, h = 40f, flags = FLAG_SCROLLS or FLAG_SWIPE_ROW,
            children = intArrayOf(row + 1, row + 3),
        )
        scroll.contentWidth = 280f
        scroll.scrollX = if (rtl) 80f else 0f
        NativeViewHostTest.addNode(
            scene, row + 1, row, KIND_BUTTON, x = if (rtl) 80f else 0f, w = 200f, h = 40f,
            flags = FLAG_PRESSABLE, children = intArrayOf(row + 2),
        )
        NativeViewHostTest.addNode(scene, row + 2, row + 1, KIND_TEXT, w = 100f, h = 40f).text = "Row $row"
        NativeViewHostTest.addNode(
            scene, row + 3, row, KIND_BUTTON, x = if (rtl) 0f else 200f, w = 80f, h = 40f, flags = FLAG_PRESSABLE,
        ).label = "Delete"
    }
    val presses = mutableListOf<Int>()
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, id, _ -> presses += id }, { _, _ -> })
    fun actions(id: Int) = ax.createAccessibilityNodeInfo(id)!!.actionList.filter { it.label != null }
    val first = actions(11).single()
    val second = actions(21).single()
    expectEqual(listOf("Delete", "Delete"), listOf(first, second).map { it.label.toString() }, "closed rows, rtl $rtl")
    expectEqual(false, ax.performAction(21, first.id, null), "run another row's action")
    // The scroll can change after TalkBack read the action.
    scene.readElementActions(scene.nodes[20]!!, ByteBuffer.wrap(byteArrayOf(0)))
    expectEqual(true, ax.performAction(21, second.id, null), "delete the second row")
    expectEqual(listOf(23), presses, "only the second row, once")
    scene.nodes[23]!!.flags = FLAG_PRESSABLE or FLAG_DISABLED
    expectEqual(0, actions(21).size, "a disabled Delete")
    // An element in the first row also names a button outside it. A row without children offers nothing.
    NativeViewHostTest.addNode(scene, 30, 1, KIND_BUTTON, y = 150f, w = 80f, h = 40f, flags = FLAG_PRESSABLE).label = "Undo"
    val record = ByteBuffer.allocate(9).order(ByteOrder.LITTLE_ENDIAN).put(0x23).putInt(1).putInt(30)
    record.flip()
    scene.readElementActions(scene.nodes[12]!!, record)
    presses.clear()
    expectEqual(listOf("Undo", "Delete"), actions(12).map { it.label.toString() }, "the text's own action and the row's")
    // What the scene says about the actions of the row's scroll leaves its Delete alone.
    record.rewind()
    scene.readElementActions(scene.nodes[10]!!, record)
    for (action in listOf(first.id, actions(12).first().id)) expectEqual(true, ax.performAction(12, action, null), "run")
    expectEqual("Delete", actions(11).single().label.toString(), "the row after its text was read")
    expectEqual(true, ax.performAction(11, first.id, null), "delete from the row")
    expectEqual(listOf(13, 30, 13), presses, "each action presses its own button")
    val row = scene.nodes[10]!!
    val parts = row.children
    row.children = SceneNode.EMPTY_INTS
    expectEqual(0, actions(11).size, "a row without children")
    row.children = parts
    // Once the row is open, a tap at its edge meets Delete, which offers no action to press itself.
    fun tap(x: Float) = hitTestScene(scene, 0, { null }, x, 20f).pressableId
    expectEqual(11, tap(if (rtl) 20f else 180f), "a tap on the closed row, rtl $rtl")
    scene.nodes[10]!!.scrollX = if (rtl) 0f else 80f
    expectEqual(null, scene.elementActionButton(scene.nodes[13]!!, first.id, view), "Delete pressing itself")
    expectEqual(13, scene.elementActionButton(scene.nodes[11]!!, first.id, view)?.id, "the open row's Delete")
}

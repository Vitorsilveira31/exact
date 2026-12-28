package exact.android

import android.content.Context
import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.nio.ByteOrder

private const val HEARS_KEYS = 1 shl 14
private val STEPS = listOf(AccessibilityAction.ACTION_SCROLL_FORWARD, AccessibilityAction.ACTION_SCROLL_BACKWARD)

internal fun <T> expect(expected: T, actual: T, what: String) =
    check(expected == actual) { "$what: expected $expected, got $actual" }

/** The app publishes one row of a node again. */
internal fun SceneState.publish(id: Int, mask: Int, row: ByteBuffer.() -> Unit) {
    val buf = ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
    buf.putLong(revision + 1).putInt(generation).put(0).putInt(1).putInt(roots.single())
    // Nothing is removed or renewed, and one node changes.
    buf.putInt(0).putInt(0).putInt(1)
    buf.putInt(id).put(mask.toByte()).row()
    repeat(4) { buf.putInt(0) }
    applyDelta(buf.array().copyOf(buf.position()))
}

private fun SceneState.publishText(id: Int, text: String) =
    publish(id, MASK_TEXT_STR) { putInt(text.length).put(text.toByteArray()) }

private fun SceneState.publishFlags(node: SceneNode, flags: Int) = publish(node.id, MASK_GEOM) {
    putInt(node.generation).put(node.kind.toByte()).put(node.role.toByte()).putInt(flags).putInt(node.parentId)
    putFloat(node.x).putFloat(node.y).putFloat(node.width).putFloat(node.height).put(node.scrollFlags)
}

/** A screen reader reads the value of a spinbutton that the app draws, and changes it with the arrow keys. */
internal fun testSpinbutton() {
    for (level in listOf(29, 30)) SdkLevel.at(level) { spinbutton(level) }
}

private fun spinbutton(level: Int) {
    val context = Context()
    context.getAccessibilityManagerForTest().setEnabledForTest(true)
    val scene = SceneState().apply { roots = intArrayOf(1) }
    val view = ExactCanvasView(context).apply { setSizeForTest(200, 200) }
    val events = mutableListOf<AccessibilityEvent>()
    object : FrameLayout(context) {
        override fun onRequestSendAccessibilityEvent(child: View, event: AccessibilityEvent) = events.add(event)
    }.addView(view)
    fun box(id: Int, y: Float, flags: Int, vararg children: Int) =
        NativeViewHostTest.addNode(scene, id, 1, y = y, h = 40f, flags = flags, children = children).apply {
            role = ROLE_SPINBUTTON
            label = "Boxes"
            text = "2 boxes"
        }
    NativeViewHostTest.addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
    val boxes = box(2, 0f, FLAG_FOCUSABLE or HEARS_KEYS or FLAG_AX_VALUED, 4)
    boxes.axValue = 250_000
    NativeViewHostTest.addNode(scene, 4, 2, KIND_TEXT, h = 40f).text = "2"
    // Nothing would hear its arrow keys.
    box(3, 50f, 0)
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> error("a press") }, { _, _ -> })
    fun info(id: Int = 2) = checkNotNull(ax.createAccessibilityNodeInfo(id))
    fun AccessibilityNodeInfo.steps() = STEPS.filter { it in actionList }
    fun AccessibilityNodeInfo.value() = if (level >= 30) stateDescription else extras.getCharSequence(
        "androidx.view.accessibility.AccessibilityNodeInfoCompat.STATE_DESCRIPTION_KEY",
    )

    val read = info()
    expect("android.widget.SeekBar", read.className.toString(), "the class")
    expect("Boxes", read.contentDescription.toString(), "the name")
    expect<CharSequence?>("2 boxes", read.value(), "the value")
    expect<CharSequence?>(null, read.text, "the value a second time")
    expect(listOf(0f, 100f, 25f), read.rangeInfo.run { listOf(min, max, current) }, "the range")
    check(read.isFocusable) { "the box is no stop" }
    expect(setOf(2, 3), ax.exposedVirtualIds(), "what a screen reader can reach")
    expect(2, ax.getVirtualViewAt(10f, 10f), "the node under a finger on the text inside")
    expect(STEPS, read.steps(), "the steps")
    for (step in STEPS) expect(true, ax.performAction(2, step.id, null), "a step")
    val keys = listOf("ArrowUp", "ArrowDown").map { "2 6 $it\n$it\nfalse\nfalse" }
    expect<List<String>>(keys, view.inputs, "the keys")
    check(AccessibilityAction.ACTION_SET_PROGRESS !in read.actionList) { "a value that no key can set" }

    expect(emptyList(), info(3).steps(), "the steps of a box without a key action")
    expect("android.widget.Spinner", info(3).className.toString(), "its class")
    boxes.flags = boxes.flags or FLAG_DISABLED
    expect(emptyList(), info().steps(), "the steps of a disabled box")
    expect<CharSequence?>("2 boxes", info().value(), "the value of a disabled box")
    for (id in 2..3) expect(false, ax.performAction(id, STEPS[0].id, null), "a step that is not offered")
    expect(2, view.inputs.size, "the inputs after that")

    ax.onSceneUpdated()
    events.clear()
    scene.publishText(2, "3 boxes")
    ax.onSceneUpdated()
    val told = events.filter { it.contentChangeTypes and AccessibilityEvent.CONTENT_CHANGE_TYPE_STATE_DESCRIPTION != 0 }
    expect(listOf(2), told.map { it.sourceVirtualIdForTest }, "whose value is new")
    expect<CharSequence?>("3 boxes", info().value(), "the new value")

    // One with a press is a button to a screen reader, and the text inside is there again.
    scene.publishFlags(boxes, FLAG_FOCUSABLE or HEARS_KEYS or FLAG_PRESSABLE)
    ax.onSceneUpdated()
    expect(emptyList(), info().steps(), "the steps of a box with a press")
    expect(setOf(2, 3, 4), ax.exposedVirtualIds(), "what a screen reader can reach after that")
}

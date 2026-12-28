package exact.android

import android.content.Context
import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.FrameLayout

/** The app publishes the texts of a button that shows a word and has a name and a value of its own. */
private fun SceneState.publishTexts(id: Int, label: String, value: String) = publish(id, MASK_META_STR) {
    for (text in listOf(label, "", "", value)) text.toByteArray().let { putInt(it.size).put(it) }
    put(0)
}

/** A screen reader reads the value of a button after its name, and again when it changes. */
internal fun testButtonValue() {
    for (level in listOf(29, 30)) SdkLevel.at(level) { buttonValue(level) }
}

private fun buttonValue(level: Int) {
    val context = Context()
    context.getAccessibilityManagerForTest().setEnabledForTest(true)
    val scene = SceneState().apply { roots = intArrayOf(1) }
    val view = ExactCanvasView(context).apply { setSizeForTest(200, 200) }
    val events = mutableListOf<AccessibilityEvent>()
    object : FrameLayout(context) {
        override fun onRequestSendAccessibilityEvent(child: View, event: AccessibilityEvent) = events.add(event)
    }.addView(view)
    NativeViewHostTest.addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2))
    val button = NativeViewHostTest.addNode(
        scene, 2, 1, KIND_BUTTON, h = 40f, flags = FLAG_PRESSABLE or FLAG_FOCUSABLE, children = intArrayOf(3),
    )
    NativeViewHostTest.addNode(scene, 3, 2, KIND_TEXT, h = 40f).text = "せい"
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> error("a press") }, { _, _ -> })
    fun info() = checkNotNull(ax.createAccessibilityNodeInfo(2))
    fun AccessibilityNodeInfo.value() = if (level >= 30) stateDescription else extras.getCharSequence(
        "androidx.view.accessibility.AccessibilityNodeInfoCompat.STATE_DESCRIPTION_KEY",
    )
    fun tell(value: String): List<Int> {
        events.clear()
        scene.publishTexts(2, "Edit reading for 生", value)
        ax.onSceneUpdated()
        val state = AccessibilityEvent.CONTENT_CHANGE_TYPE_STATE_DESCRIPTION
        return events.filter { it.contentChangeTypes and state != 0 }.map { it.sourceVirtualIdForTest }
    }

    expect<CharSequence?>(null, info().value(), "the value of a button without one")
    for (value in listOf("せい", "なま", "")) {
        expect(listOf(2), tell(if (value.isEmpty()) "" else "\u0001$value"), "whose value is new")
        expect("Edit reading for 生", info().contentDescription.toString(), "the name with $value")
        expect<CharSequence?>(value.ifEmpty { null }, info().value(), "the value")
        expect("android.widget.Button", info().className.toString(), "the class with $value")
    }
    // A date input is a button too, and has a placeholder.
    expect(emptyList(), tell("Pick a day"), "a placeholder that is no value")
    expect<CharSequence?>(null, info().value(), "the value of a date input")
    check(button.isPressable) { "the button is still one" }
}

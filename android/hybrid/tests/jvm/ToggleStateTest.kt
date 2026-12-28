package exact.android

import android.content.Context
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.widget.FrameLayout

/** A screen reader reads the platform's word for the state, and learns of a new one from the event's type. */
internal fun testToggleState() = SdkLevel.at(30) {
    val context = Context()
    context.getAccessibilityManagerForTest().setEnabledForTest(true)
    val view = ExactCanvasView(context).apply { setSizeForTest(400, 400) }
    val events = mutableListOf<AccessibilityEvent>()
    object : FrameLayout(context) {
        override fun onRequestSendAccessibilityEvent(child: View, event: AccessibilityEvent) = events.add(event)
    }.addView(view)
    val scene = SceneState().apply { roots = intArrayOf(1) }
    NativeViewHostTest.addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
    val box = NativeViewHostTest.addNode(scene, 2, 1, KIND_CHECKBOX, w = 18f, h = 18f, flags = FLAG_PRESSABLE)
    NativeViewHostTest.addNode(scene, 3, 1, KIND_SWITCH, y = 50f, w = 52f, h = 32f, flags = FLAG_PRESSABLE or FLAG_AX_CHECKED)
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    fun words() = listOf(1, 2, 3).map { ax.createAccessibilityNodeInfo(it)?.stateDescription }
    check(words() == listOf(null, "not checked", "ON")) { "the words for the state: ${words()}" }

    ax.onSceneUpdated()
    events.clear()
    box.flags = box.flags or FLAG_AX_CHECKED
    scene.revision++
    SceneState::class.java.getDeclaredField("_axStateChanged").apply { isAccessible = true }
        .set(scene, hashMapOf(1 to AX_CHANGE_CHECKED, 2 to AX_CHANGE_CHECKED))
    ax.onSceneUpdated()
    val told = events.filter { it.contentChangeTypes and AccessibilityEvent.CONTENT_CHANGE_TYPE_STATE_DESCRIPTION != 0 }
    check(told.map { it.sourceVirtualIdForTest } == listOf(2)) { "the new state: ${told.size}" }
    check(words()[1] == "checked") { "the word for the new state" }

    // The same for a button with the role, and for a role that the author gives a native switch.
    scene.nodes[1]!!.children = intArrayOf(2, 3, 4, 5, 6, 7, 8, 9)
    fun button(id: Int, role: Int, checked: Int) = NativeViewHostTest.addNode(
        scene, id, 1, KIND_BUTTON, y = 20f * id, w = 100f, h = 18f, flags = FLAG_PRESSABLE or checked,
    ).also { it.role = role }
    val off = button(4, ROLE_CHECKBOX, 0)
    button(5, ROLE_SWITCH, 0)
    button(6, ROLE_SWITCH, FLAG_AX_CHECKED)
    button(7, ROLE_BUTTON, 0)
    button(8, ROLE_RADIO, 0)
    button(9, ROLE_MENUITEM_RADIO, FLAG_AX_CHECKED)
    ax.stale = true
    scene.revision++
    ax.onSceneUpdated()
    fun authored(id: Int) = checkNotNull(ax.createAccessibilityNodeInfo(id)).run {
        listOf(className, isCheckable, isChecked, stateDescription)
    }
    val expected = listOf(
        listOf("android.widget.CheckBox", true, false, "not checked"),
        listOf("android.widget.Switch", true, false, "OFF"),
        listOf("android.widget.Switch", true, true, "ON"),
        listOf("android.widget.Button", false, false, null),
        listOf("android.widget.RadioButton", true, false, "not selected"),
        listOf("android.widget.RadioButton", true, true, "selected"),
    )
    check((4..9).map(::authored) == expected) { "authored toggles: ${(4..9).map(::authored)}" }
    events.clear()
    off.flags = off.flags or FLAG_AX_CHECKED
    scene.revision++
    scene.axDeltaSeq++
    SceneState::class.java.getDeclaredField("_axStateChanged").apply { isAccessible = true }
        .set(scene, hashMapOf(4 to AX_CHANGE_CHECKED, 7 to AX_CHANGE_CHECKED))
    ax.onSceneUpdated()
    val heard = events.filter { it.contentChangeTypes and AccessibilityEvent.CONTENT_CHANGE_TYPE_STATE_DESCRIPTION != 0 }
    check(heard.map { it.sourceVirtualIdForTest } == listOf(4)) { "the new state of an authored checkbox" }
}

/** A finger on the words of a label finds its switch, which has them as its name. */
internal fun testToggleLabels() {
    val view = ExactCanvasView(Context()).apply { setSizeForTest(400, 400) }
    val scene = SceneState().apply { roots = intArrayOf(1) }
    fun add(id: Int, parent: Int, kind: Int, x: Float, y: Float, w: Float, flags: Int, vararg children: Int) =
        NativeViewHostTest.addNode(scene, id, parent, kind, x = x, y = y, w = w, h = 40f, flags = flags, children = children)
    add(1, 0, KIND_BOX, 0f, 0f, 200f, 0, 2, 6, 7).height = 200f
    val label = add(2, 1, KIND_BOX, 0f, 0f, 200f, FLAG_TOGGLE_LABEL, 3, 4, 5)
    add(3, 2, KIND_TEXT, 0f, 0f, 80f, FLAG_AX_HIDDEN).text = "Wi-Fi"
    add(4, 2, KIND_TEXT, 80f, 0f, 60f, FLAG_PRESSABLE).apply { text = "Learn more"; role = ROLE_LINK }
    val switch = add(5, 2, KIND_SWITCH, 140f, 4f, 52f, FLAG_PRESSABLE)
    add(6, 1, KIND_TEXT, 0f, 60f, 200f, 0).text = "A plain text"
    add(7, 1, KIND_SWITCH, 0f, 120f, 52f, FLAG_PRESSABLE)
    for (id in listOf(5, 7)) scene.trackToggle(scene.nodes[id]!!)
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    fun expect(id: Int, x: Float, y: Float, what: String) {
        val density = view.resources.displayMetrics.density
        val found = ax.getVirtualViewAt(x * density, y * density)
        check(found == id) { "$what: found $found and not $id" }
    }
    expect(5, 40f, 20f, "the words of a label")
    expect(5, 160f, 20f, "the switch itself")
    expect(4, 100f, 20f, "a link in the label")
    expect(6, 100f, 80f, "a text outside a label")
    expect(View.NO_ID, 100f, 140f, "beside a switch without a label")
    switch.flags = FLAG_PRESSABLE or FLAG_DISABLED
    expect(5, 40f, 20f, "the label of a switch that is off limits")
    switch.flags = FLAG_PRESSABLE or FLAG_AX_HIDDEN
    ax.stale = true
    expect(View.NO_ID, 40f, 20f, "the label of a hidden switch")

    val logo = add(8, 2, KIND_IMAGE, 0f, 0f, 30f, 0)
    logo.role = ROLE_IMAGE
    logo.label = "Visa"
    label.children = intArrayOf(3, 4, 5, 8)
    switch.flags = FLAG_PRESSABLE
    label.testId = "label"
    ax.stale = true
    expect(8, 20f, 20f, "an image with a name in the label")
    expect(5, 40f, 20f, "the words of a label with a test id")

    scene.trackNativeViews = true
    label.children += add(9, 2, KIND_NATIVE_VIEW, 30f, 0f, 20f, FLAG_DISABLED).id
    ax.stale = true
    view.context.getAccessibilityManagerForTest().run {
        setEnabledForTest(true)
        setTouchExplorationEnabledForTest(true)
    }
    val density = view.resources.displayMetrics.density
    val enter = MotionEvent.obtain(10L, 10L, MotionEvent.ACTION_HOVER_ENTER, 40f * density, 20f * density, 0)
    enter.setSource(InputDevice.SOURCE_TOUCHSCREEN)
    check(!ax.dispatchHoverEvent(enter) && ax.lastHoverWasNativePassthrough) { "a disabled native view in the label" }
}

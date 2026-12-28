package exact.android

import android.app.Activity
import android.os.Looper
import android.os.SystemClock
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityManager
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.InputMethodManager
import exact.android.images.ImageStore
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotSame
import org.junit.Assert.assertNull
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

/** What a `details` leaves to the host when its section closes: the focus, the keyboard and the editors. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class DisclosureTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val sent = mutableListOf<String>()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, id, _ -> sent.add("press $id") }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val controls = mountControls(page, scene, canvas) { _, _, _ -> error("The canvas sends the press") }

    // A list whose third row is a disclosure with a field and a button in it.
    private val list = node(1, 0) { flags = FLAG_SCROLLS; height = 200f; contentHeight = 900f; scrollY = 20f }
    private val details = node(2, 1) { y = 40f; height = 148f }
    private val summary = node(3, 2) { kind = KIND_PRESSABLE; role = ROLE_BUTTON; label = "Add note"; height = 48f }
    private val content = node(4, 2) { y = 48f; height = 100f }
    private val field = node(5, 4) { kind = KIND_FIELD; height = 40f }
    private val clear = node(6, 4) {
        kind = KIND_PRESSABLE; role = ROLE_BUTTON; label = "Clear"; flags = FLAG_PRESSABLE; y = 48f; height = 48f
    }
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas,
        onDispatchText = { _, _, gen, text, _, settled ->
            sent.add("edit $text")
            field.text = text
            settled(gen, true, false)
        },
        onDispatchEnd = { _, _, gen, end, _, settled ->
            if (end.change) sent.add("change ${end.value}")
            settled(gen, true, false)
        },
        onDispatchFocus = { _, _, _, _ -> },
    )
    private val input = activity.getSystemService(InputMethodManager::class.java)
    private val keyboard = shadowOf(input)

    init {
        list.children = intArrayOf(details.id)
        details.children = intArrayOf(summary.id, content.id)
        content.children = intArrayOf(field.id, clear.id)
        scene.roots = intArrayOf(list.id)
        scene.editableIds.add(field.id)
        page.addView(canvas)
        activity.setContentView(controls)
        controller.windowFocusChanged(true)
        show(open = true)
    }

    @After fun finish() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun node(id: Int, parent: Int, change: SceneNode.() -> Unit) = SceneNode(id).apply {
        parentId = parent
        width = 320f
        change()
        scene.nodes[id] = this
    }

    private fun show(open: Boolean) {
        summary.flags = FLAG_PRESSABLE or if (open) FLAG_AX_EXPANDED else FLAG_AX_COLLAPSED
        content.flags = if (open) 0 else FLAG_COVERED
        field.flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or FLAG_FIELD_CHANGE
        update()
    }

    private fun update() {
        scene.revision++
        scene.axTopologyChanged = true
        // The order of `publishAppliedScene`, before the canvas draws.
        fields.sync(darkMode = false)
        canvas.onSceneUpdated()
        canvas.buttons!!.sync()
        shadowOf(Looper.getMainLooper()).idle()
    }

    private val edit get() = fields.bindings.getValue(field.id).view

    private fun <T> window(method: String, value: Boolean): T = ReflectionHelpers.callInstanceMethod(
        ReflectionHelpers.callInstanceMethod<Any>(canvas.rootView, "getViewRootImpl"),
        method, ReflectionHelpers.ClassParameter.from(Boolean::class.javaPrimitiveType, value),
    )

    /** The window enters touch mode with a finger and leaves it with a key. */
    private fun touch(on: Boolean) {
        window<Boolean>("ensureTouchModeLocally", on)
        assertEquals(on, canvas.isInTouchMode)
    }

    /** A press waits until the window's focus events have arrived. */
    private fun settle() {
        val done = CountDownLatch(1)
        checkNotNull(scene.focus.events).post { done.countDown() }
        assertTrue(done.await(3, TimeUnit.SECONDS))
        repeat(3) { shadowOf(Looper.getMainLooper()).idle() }
    }

    @Test fun aClosedEditorKeepsItsTextSelectionAndUndo() {
        val note = edit
        assertTrue(note.requestFocus())
        note.append("Milk")
        note.setSelection(1, 3)
        // The toolbar of a selection drops the selection when the focus leaves.
        val editor = ReflectionHelpers.getField<Any>(note, "mEditor")
        val selecting = ReflectionHelpers.ClassParameter.from(Int::class.javaPrimitiveType, 0)
        assertTrue(ReflectionHelpers.callInstanceMethod(editor, "startActionModeInternal", selecting))
        input.showSoftInput(note, 0)
        sent.clear()

        show(open = false)
        assertFalse("The keyboard stays over a field that is gone", keyboard.isSoftInputVisible)
        assertFalse(note.isFocused)
        assertFalse(note.isShown)
        assertEquals("Closing ends the edit once", listOf("change Milk"), sent)
        assertFalse("The keyboard reaches a closed field", note in page.getFocusables(View.FOCUS_FORWARD))
        update()

        show(open = true)
        assertSame("A new editor has no undo", note, edit)
        assertTrue(note.isShown)
        assertEquals("Milk", note.text.toString())
        assertEquals(listOf(1, 3), listOf(note.selectionStart, note.selectionEnd))
        assertFalse("The field takes the focus when its section opens", note.isFocused)
        assertFalse(keyboard.isSoftInputVisible)
        assertEquals("The summary moves", 20f, list.scrollY)
        assertTrue(note.requestFocus())
        assertEquals(listOf(1, 3), listOf(note.selectionStart, note.selectionEnd))
        note.onTextContextMenuItem(android.R.id.undo)
        assertEquals("", note.text.toString())
    }

    @Test fun theStateCanChangeAClosedField() {
        val note = edit
        show(open = false)
        field.text = "Bread"
        update()
        show(open = true)
        assertSame(note, edit)
        assertEquals("Bread", note.text.toString())
    }

    @Test fun aSectionThatClosesOverTheFocusGivesItToItsSummary() {
        touch(false)
        val summaryView = canvas.findViewWithTag<View>(summary.id)
        for (inside in listOf(field.id, clear.id)) {
            assertTrue(page.findViewWithTag<View>(inside).requestFocus())
            show(open = false)
            assertSame(summaryView, controls!!.findFocus())
            show(open = true)
            assertSame("Opening moves the focus", summaryView, controls.findFocus())
        }
        // A finger leaves no highlight, so the canvas holds the focus.
        touch(true)
        assertTrue(edit.requestFocus())
        show(open = false)
        assertSame(canvas, controls!!.findFocus())
    }

    @Test fun theCanvasTakesTheFocusForASummaryOutOfSight() {
        touch(false)
        // A view of the app stands below the canvas. The platform gives a lost focus to the first view.
        page.addView(View(activity).apply { isFocusable = true }, 0, ViewGroup.LayoutParams(100, 100))
        list.scrollY = 90f
        update()
        assertNull(canvas.findViewWithTag<View>(summary.id))
        assertTrue(canvas.findViewWithTag<View>(clear.id).requestFocus())
        show(open = false)
        assertSame(canvas, controls!!.findFocus())
    }

    @Test fun theFocusElsewhereStays() {
        touch(false)
        val other = node(7, 1) { kind = KIND_FIELD; flags = FLAG_EDITABLE; y = 190f; height = 20f }
        list.children = intArrayOf(details.id, other.id)
        scene.editableIds.add(other.id)
        update()
        val search = fields.bindings.getValue(other.id).view
        assertTrue(search.requestFocus())
        show(open = false)
        assertTrue(search.isFocused)
    }

    private fun talkBack() {
        shadowOf(activity.getSystemService(AccessibilityManager::class.java)).apply {
            setEnabled(true)
            setTouchExplorationEnabled(true)
        }
        // While the window is hidden, the screen reader's focus waits.
        window<Unit>("handleAppVisibility", true)
        update()
        assertEquals(View.VISIBLE, canvas.windowVisibility)
    }

    @Test fun talkBackReadsTheStateAndFollowsAClosingSection() {
        talkBack()
        val nodes = canvas.accessibilityNodeProvider
        fun actions() = nodes.createAccessibilityNodeInfo(summary.id)!!.actionList.map { it.id }
        assertTrue(AccessibilityNodeInfo.ACTION_COLLAPSE in actions())
        assertTrue(nodes.performAction(clear.id, AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS, null))
        show(open = false)
        assertTrue(AccessibilityNodeInfo.ACTION_EXPAND in actions())
        assertFalse(AccessibilityNodeInfo.ACTION_COLLAPSE in actions())
        assertTrue(nodes.createAccessibilityNodeInfo(summary.id)!!.isAccessibilityFocused)
        assertNull(nodes.createAccessibilityNodeInfo(clear.id))
        show(open = true)
        assertTrue("Opening moves it", nodes.createAccessibilityNodeInfo(summary.id)!!.isAccessibilityFocused)

        val note = edit
        assertTrue(note.performAccessibilityAction(AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS, null))
        // A view that leaves clears the focus of the screen reader, so it leaves first.
        val moved = mutableListOf<Boolean>()
        page.accessibilityDelegate = object : View.AccessibilityDelegate() {
            override fun onRequestSendAccessibilityEvent(host: ViewGroup, child: View, event: AccessibilityEvent): Boolean {
                if (child === canvas && event.eventType == AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED) {
                    moved.add(note.isShown)
                }
                return super.onRequestSendAccessibilityEvent(host, child, event)
            }
        }
        show(open = false)
        assertEquals("The summary takes the focus once, after the field has left", listOf(false), moved)
        assertTrue(nodes.createAccessibilityNodeInfo(summary.id)!!.isAccessibilityFocused)
        // An action that was read before the section closed runs nothing.
        sent.clear()
        assertFalse(nodes.performAction(summary.id, AccessibilityNodeInfo.ACTION_COLLAPSE, null))
        assertTrue(nodes.performAction(summary.id, AccessibilityNodeInfo.ACTION_EXPAND, null))
        assertEquals(listOf("press ${summary.id}"), sent)
    }

    @Test fun talkBackFollowsAClosingSectionInASheet() {
        canvas.renderRootOverride = list.id
        talkBack()
        val nodes = canvas.accessibilityNodeProvider
        assertTrue(nodes.performAction(clear.id, AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS, null))
        show(open = false)
        assertTrue(nodes.createAccessibilityNodeInfo(summary.id)!!.isAccessibilityFocused)
    }

    @Test fun aHeldKeyPressesTheSummaryOnce() {
        touch(false)
        assertTrue(canvas.findViewWithTag<View>(summary.id).requestFocus())
        sent.clear()
        val down = SystemClock.uptimeMillis()
        fun key(action: Int, repeat: Int) =
            controls!!.dispatchKeyEvent(KeyEvent(down, SystemClock.uptimeMillis(), action, KeyEvent.KEYCODE_ENTER, repeat))
        for (repeat in 0..3) key(KeyEvent.ACTION_DOWN, repeat)
        settle()
        assertEquals(emptyList<String>(), sent)
        key(KeyEvent.ACTION_UP, 0)
        settle()
        assertEquals(listOf("press ${summary.id}"), sent)
    }

    @Test fun onlyTheOutermostClosedSectionTakesTheFocus() {
        touch(false)
        // The field stands in a second disclosure inside the first.
        val inner = node(8, 4) { kind = KIND_PRESSABLE; role = ROLE_BUTTON; label = "More"; height = 20f }
        val rest = node(9, 4) { y = 20f; height = 40f; children = intArrayOf(field.id) }
        field.parentId = rest.id
        content.children = intArrayOf(inner.id, rest.id)
        inner.flags = FLAG_PRESSABLE or FLAG_AX_EXPANDED
        update()
        assertTrue(edit.requestFocus())
        inner.flags = FLAG_PRESSABLE or FLAG_AX_COLLAPSED
        rest.flags = FLAG_COVERED
        show(open = false)
        assertSame(summary, scene.openerOf(field.id))
        assertEquals(summary.id, controls!!.findFocus().tag)
    }

    @Test fun aPageThatComesBackLeavesTheFieldOfAClosedSectionAlone() {
        val note = edit
        assertTrue(note.requestFocus())
        list.flags = list.flags or FLAG_COVERED
        update()
        show(open = false)
        list.flags = FLAG_SCROLLS
        update()
        show(open = true)
        assertFalse(edit.isFocused)
    }

    @Test fun aPasswordOrARemovedFieldLeavesNoEditor() {
        val note = edit
        show(open = false)
        content.children = intArrayOf(clear.id)
        scene.nodes.remove(field.id)
        scene.editableIds.clear()
        update()
        assertNull("The editor outlives its field", note.parent)

        scene.nodes[field.id] = field
        scene.editableIds.add(field.id)
        content.children = intArrayOf(field.id, clear.id)
        show(open = true)
        val pin = edit
        assertNotSame(note, pin)
        fields.bindings.getValue(field.id).isSecure = true
        assertTrue(pin.requestFocus())
        show(open = false)
        assertNull(pin.parent)
        assertEquals("", pin.text.toString())
        show(open = true)
        assertFalse(edit.isFocused)
    }

    @Test fun aClosedFieldThatTurnsIntoAPasswordLeavesNoEditor() {
        for (whileItCloses in listOf(false, true)) {
            field.fieldHints = null
            show(open = true)
            val note = edit
            note.append("Milk")
            if (!whileItCloses) show(open = false)
            field.fieldHints = FieldHints(SECURE_BIT, 0)
            show(open = false)
            assertNull("The password keeps what was typed before", note.parent)
            show(open = true)
            assertNotSame(note, edit)
        }
    }

    @Test fun aClosedFieldThatTurnsIntoSomethingElseLeavesNoEditor() {
        val note = edit
        show(open = false)
        field.kind = 0
        field.flags = 0
        scene.editableIds.clear()
        update()
        assertNull(note.parent)
    }

    @Test fun aHostThatEndsDropsItsClosedEditors() {
        val note = edit
        show(open = false)
        fields.destroy()
        assertNull(note.parent)
    }
}

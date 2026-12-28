package exact.android

import android.app.Activity
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityManager
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction.ACTION_CLICK
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction.ACTION_FOCUS
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** A screen reader meets a field where the page has it. The field is a view beside the canvas. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "w400dp-h800dp-mdpi")
class ReadingOrderTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}

    /** The layout of a page or a sheet, with its canvas and its fields. */
    private inner class Surface(root: Int) {
        val page = FieldScrollLayout(activity)
        val canvas = ExactCanvasView(
            activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
            { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
        ).apply { renderRootOverride = root }
        val fields = ExactFieldHost(
            activity, activity.packageName, page, scene, canvas, onDispatchText = { _, _, _, _, _, _ -> },
            onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
        )

        fun show() {
            page.addView(canvas)
            activity.setContentView(page)
            controller.windowFocusChanged(true)
        }
    }

    private val main = Surface(0)
    private val page = node(1, 0) { height = 700f }

    init {
        scene.roots = intArrayOf(page.id)
        main.show()
    }

    @After fun finish() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun node(id: Int, parent: Int, change: SceneNode.() -> Unit = {}) = SceneNode(id).apply {
        parentId = parent
        width = 400f
        height = 40f
        change()
        scene.nodes[id] = this
    }

    private fun text(id: Int, parent: Int, at: Float, words: String) = node(id, parent) { kind = KIND_TEXT; text = words; y = at }

    private fun button(id: Int, at: Float, name: String) =
        node(id, page.id) { kind = KIND_BUTTON; label = name; flags = FLAG_PRESSABLE; y = at }

    private fun field(id: Int, parent: Int, at: Float, name: String) =
        node(id, parent) { kind = KIND_FIELD; label = name; y = at }.also { scene.editableIds.add(id) }

    private fun update(surface: Surface = main, beforeFields: () -> Unit = {}) {
        scene.revision++
        scene.axTopologyChanged = true
        surface.canvas.onSceneUpdated()
        beforeFields()
        surface.fields.sync(darkMode = false)
        shadowOf(activity.mainLooper).idle()
    }

    private val childId = AccessibilityNodeInfo::class.java.getMethod("getChildId", Int::class.java)
    private val parentId = AccessibilityNodeInfo::class.java.getMethod("getParentNodeId")
    private val sourceId = AccessibilityNodeInfo::class.java.getMethod("getSourceNodeId")
    private val viewId = View::class.java.getMethod("getAccessibilityViewId")

    /** The names in the order a screen reader finds them. Each node of the canvas has the parent that lists it. */
    private fun read(surface: Surface = main): List<String> {
        val views = HashMap<Int, View>()
        fun index(view: View) {
            views[viewId.invoke(view) as Int] = view
            if (view is ViewGroup) for (i in 0 until view.childCount) index(view.getChildAt(i))
        }
        index(surface.page)
        val names = mutableListOf<String>()
        fun visit(info: AccessibilityNodeInfo, listedBy: AccessibilityNodeInfo?) {
            if (listedBy != null) assertEquals("The parent of $info", sourceId.invoke(listedBy), parentId.invoke(info))
            (info.contentDescription ?: info.text)?.let { names += it.toString() }
            for (i in 0 until info.childCount) {
                val id = childId.invoke(info, i) as Long
                val view = views.getValue(id.toInt())
                val child = view.accessibilityNodeProvider?.createAccessibilityNodeInfo((id shr 32).toInt())
                visit(child ?: view.createAccessibilityNodeInfo(), info)
            }
        }
        // Robolectric gives a layout's node no children.
        val listed = ArrayList<View>().also(surface.page::addChildrenForAccessibility)
        for (view in listed) {
            val canvas = view.accessibilityNodeProvider?.createAccessibilityNodeInfo(-1)
            // TalkBack passes a plain text by if a node around it takes a press or the focus.
            assertFalse("The canvas is a control", canvas != null && canvas.actionList.any { it == ACTION_FOCUS || it == ACTION_CLICK })
            visit(canvas ?: view.createAccessibilityNodeInfo(), null)
        }
        return names
    }

    /** Whether the view's parent for a screen reader is a node of the canvas. */
    private fun namesCanvas(view: View) =
        (parentId.invoke(view.createAccessibilityNodeInfo()) as Long).toInt() == viewId.invoke(main.canvas)

    @Test fun aFieldIsReadBetweenItsNeighbours() {
        button(2, 0f, "Done")
        val title = field(3, page.id, 50f, "Title")
        field(4, page.id, 100f, "Notes")
        button(5, 150f, "Clear")
        val list = node(6, page.id) { flags = FLAG_SCROLLS; y = 200f; height = 100f; contentWidth = 400f; contentHeight = 160f }
        text(7, list.id, 0f, "First")
        field(8, list.id, 50f, "Comment")
        text(9, list.id, 80f, "Last")
        field(10, list.id, 120f, "Below the list's edge")
        page.children = intArrayOf(2, 3, 4, 5, 6)
        list.children = intArrayOf(7, 8, 9, 10)
        update()
        assertEquals(listOf("Done", "Title", "Notes", "Clear", "First", "Comment", "Last"), read())

        // Rows come and go above a field that stays.
        text(11, page.id, 0f, "New")
        page.children = intArrayOf(11, 3, 5, 6)
        scene.editableIds.remove(4)
        scene.nodes.remove(4)
        update()
        assertEquals(listOf("New", "Title", "Clear", "First", "Comment", "Last"), read())

        // A row takes the number of one that went, and its field mounts after a reader has asked.
        field(4, page.id, 180f, "Again").generation = 2
        page.children = intArrayOf(11, 3, 5, 4, 6)
        update { assertEquals(listOf("New", "Title", "Clear", "First", "Comment", "Last"), read()) }
        assertEquals(listOf("New", "Title", "Clear", "Again", "First", "Comment", "Last"), read())

        title.flags = title.flags or FLAG_AX_HIDDEN
        update()
        assertEquals(listOf("New", "Clear", "Again", "First", "Comment", "Last"), read())
    }

    /** A field without a place in the canvas is not among its nodes, and no node names it. */
    @Test fun aFieldThatDoesNotShowHasNoPlace() {
        text(2, page.id, 0f, "Before")
        val section = node(3, page.id) { y = 50f }
        field(4, section.id, 0f, "Note")
        section.children = intArrayOf(4)
        val cover = node(5, page.id) { y = 50f }
        text(6, page.id, 100f, "After")
        page.children = intArrayOf(2, 3, 5, 6)
        update()
        assertEquals(listOf("Before", "Note", "After"), read())
        cover.bgColor = -1
        // The canvas knows it before the field's host hides the view.
        update { assertEquals(setOf(2, 6), main.canvas.nodeViews.with(main.canvas.exposedAccessibilityIds())) }
        assertEquals(listOf("Before", "After"), read())
        cover.bgColor = 0
        section.flags = FLAG_COVERED
        update()
        assertEquals(listOf("Before", "After"), read())
        section.flags = 0
        update()
        assertEquals(listOf("Before", "Note", "After"), read())
    }

    /** The canvas has no nodes then, so the layout has its field back. */
    @Test fun thePageBehindASheetListsNothingInItsCanvas() {
        field(2, page.id, 0f, "Title")
        page.children = intArrayOf(2)
        update()
        val edit = main.fields.bindings.getValue(2).view
        for (front in listOf(true, false, true)) {
            main.canvas.isAnnouncementSurfaceActive = { front }
            assertEquals(front, namesCanvas(edit))
            assertEquals(!front, edit in ArrayList<View>().also(main.page::addChildrenForAccessibility))
        }
    }

    @Test fun aSheetStartsAtItsField() {
        text(2, page.id, 0f, "Behind")
        val sheet = node(3, page.id) { flags = FLAG_DIALOG_ROOT; height = 400f }
        field(4, sheet.id, 0f, "Name")
        text(5, sheet.id, 50f, "Shown to your friends")
        sheet.children = intArrayOf(4, 5)
        page.children = intArrayOf(2, 3)
        val over = Surface(sheet.id)
        over.show()
        shadowOf(activity.getSystemService(AccessibilityManager::class.java)).apply {
            setEnabled(true)
            setTouchExplorationEnabled(true)
        }
        update(over)
        assertEquals(listOf("Name", "Shown to your friends"), read(over))
        // Robolectric keeps its windows hidden.
        val window = View::class.java.getDeclaredField("mAttachInfo").apply { isAccessible = true }.get(over.canvas)!!
        window.javaClass.getDeclaredField("mWindowVisibility").apply { isAccessible = true }.setInt(window, View.VISIBLE)
        val edit = over.fields.bindings.getValue(4).view
        edit.visibility = View.GONE
        over.canvas.focusSheetStart()
        assertFalse(edit.isAccessibilityFocused)
        assertNotEquals(0L, over.canvas.ax.focusedTarget())
        over.canvas.accessibilityNodeProvider.performAction(5, AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS, null)
        edit.visibility = View.VISIBLE
        over.canvas.focusSheetStart()
        assertTrue(edit.isAccessibilityFocused)
    }

    @Test fun aWebFrameIsReadWhereThePageHasIt() {
        val frames = ExactFrameHost(main.page, scene, main.canvas) { _, _, _, _, _ -> }
        text(2, page.id, 0f, "Before")
        node(3, page.id) { kind = KIND_FRAME; y = 50f }
        text(4, page.id, 100f, "After")
        page.children = intArrayOf(2, 3, 4)
        val source = "data:text/html,Terms".toByteArray()
        val record = ByteBuffer.allocate(13 + source.size).order(ByteOrder.LITTLE_ENDIAN)
        record.putInt(0x46575845).putInt(3).put(0).putInt(source.size).put(source).flip()
        frames(record)
        update()
        frames.sync()
        val frame = (0 until main.page.childCount).map(main.page::getChildAt).single { it !== main.canvas }
        frame.contentDescription = "Terms"
        for (name in listOf("", "terms")) {
            // An element of the page with a name for tests has a node of its own around the frame.
            scene.nodes.getValue(3).testId = name
            update()
            assertEquals(listOf("Before", "Terms", "After"), read())
        }

        // The canvas lists a frame while it shows, and the frame names the canvas just as long.
        frame.visibility = View.INVISIBLE
        assertFalse(namesCanvas(frame))
        frame.visibility = View.VISIBLE
        assertTrue(namesCanvas(frame))

        // The number of the frame goes to a field, which mounts before the frame goes.
        field(3, page.id, 50f, "Title").generation = 2
        update()
        assertFalse(namesCanvas(frame))
        frames.sync()
        assertEquals(listOf("Before", "Title", "After"), read())
    }
}

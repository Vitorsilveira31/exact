package exact.android

import android.app.Activity
import android.os.Looper
import android.view.View
import exact.android.images.ImageStore
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** Two fields in one column, then a field, a button's face and a box that takes keys. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "mdpi")
class FocusPairsTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val heard = mutableListOf<String>()
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> },
        { _, id, gen, kind, other ->
            heard += "${if (kind == ExactActivity.NATIVE_EVENT_FOCUS) "+" else "-"}$id.$gen:$other"
        }, {},
    )
    private val pairs = focusPairs(page, scene, canvas)
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas,
        onDispatchText = { _, _, _, _, _, _ -> }, onDispatchEnd = { _, _, _, _, _, _ -> },
        onDispatchFocus = { id, _, gen, focused ->
            pairs.pair(id, gen, focused) { other -> heard += "${if (focused) "+" else "-"}$id.$gen:$other" }
        },
    )
    private val controls = ExactControls(page, scene, NativePress(scene, { true }, { it() }) { _, _, _ -> })
    private val face = View(activity).apply { tag = 6; isFocusable = true; isFocusableInTouchMode = true }

    init {
        node(1, 0f, parent = 0).apply { height = 400f; children = intArrayOf(2, 5, 6, 7) }
        node(2, 0f).apply { height = 160f; children = intArrayOf(3, 4) }
        for (id in 3..4) node(id, id * 80f - 240f, parent = 2, kind = KIND_FIELD)
        node(5, 160f, kind = KIND_FIELD)
        node(6, 240f, kind = KIND_PRESSABLE)
        node(7, 320f, flags = FLAG_FOCUSABLE or (1 shl 14))
        scene.editableIds.addAll(3..5)
        scene.roots = intArrayOf(1)
        page.addView(canvas)
        page.addView(face, 400, 80)
        activity.setContentView(controls)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        controls.measure(size, size)
        controls.layout(0, 0, 400, 400)
        face.requestFocus()
        idle()
        heard.clear()
    }

    private fun node(id: Int, top: Float, parent: Int = 1, flags: Int = 0, kind: Int = KIND_BOX) = SceneNode(id).also {
        it.parentId = parent
        it.generation = 10 + id
        it.kind = kind
        it.flags = flags
        it.y = top
        it.width = 400f
        it.height = 80f
        scene.nodes[id] = it
    }

    private fun idle() = shadowOf(Looper.getMainLooper()).idle()

    private fun field(id: Int) = fields.bindings.getValue(id).view

    /** What the app hears of [move] before the call returns. */
    private fun expect(vararg events: String, move: () -> Unit) {
        move()
        assertEquals(events.toList(), heard)
        idle()
        assertEquals("nothing follows", events.toList(), heard)
        heard.clear()
    }

    @After fun close() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    @Test fun eachEventOfAMoveNamesTheOtherElementAndTheLossComesFirst() {
        expect("+3.13:6 16") { field(3).requestFocus() }
        expect("-3.13:4 14", "+4.14:3 13") { field(4).requestFocus() }
        expect("-4.14:5 15", "+5.15:4 14") { field(5).requestFocus() }
        expect("-5.15:6 16") { face.requestFocus() }
        expect("+4.14:6 16") { field(4).requestFocus() }
    }

    @Test fun aBoxThatTakesTheKeysIsTheOtherElement() {
        field(3).requestFocus()
        heard.clear()
        expect("-3.13:7 17") { canvas.focusKeys(7) }
        expect("+3.13:7 17") { field(3).requestFocus() }
    }

    /** The canvas has Android's focus from the launch on, also while no element of it takes the keys. */
    @Test fun aBoxThatHearsItsFocusPairsWithTheFieldsAndWithAnotherBox() {
        node(8, 340f, flags = FLAG_FOCUSABLE or (1 shl 14) or FLAG_FIELD_FOCUS or FLAG_FIELD_BLUR)
        scene.nodes.getValue(1).children += 8
        scene.nodes.getValue(7).run { flags = flags or FLAG_FIELD_FOCUS or FLAG_FIELD_BLUR }
        canvas.pairKeys({ true }) { id, gen, focused, send -> pairs.pair(id, gen, focused, send) }
        canvas.requestFocus()
        heard.clear()
        expect("+7.17:") { canvas.focusKeys(7) }
        expect("-7.17:8 18", "+8.18:7 17") { canvas.focusKeys(8) }
        expect("-8.18:3 13", "+3.13:8 18") { field(3).requestFocus() }
        canvas.isFocusable = false
        expect { assertFalse(canvas.focusKeys(7)) }
        canvas.isFocusable = true
        expect("-3.13:7 17", "+7.17:3 13") { canvas.focusKeys(7) }
        // The app has no handler left for a box that is gone.
        scene.nodes.getValue(1).children = intArrayOf(2, 5, 6, 8)
        scene.nodes.remove(7)
        expect { canvas.onSceneUpdated() }
        expect("+8.18:") { canvas.focusKeys(8) }
        expect("-8.18:3 13", "+3.13:8 18") { field(3).requestFocus() }
    }

    /** Two tabs in a bar that Material draws. */
    private fun tabs(vararg ids: Int) {
        node(8, 320f).run { role = ROLE_TABLIST; children = ids }
        ids.forEachIndexed { index, id ->
            node(id, 0f, parent = 8, flags = FLAG_PRESSABLE or if (index == 0) FLAG_AX_SELECTED else 0).run {
                role = ROLE_TAB
                label = "Tab $id"
                x = 200f * index
                width = 200f
                children = intArrayOf(id + 1)
            }
            node(id + 1, 0f, parent = id, kind = KIND_IMAGE).imageUrl = "exact-vec:0,0,10,10,1:M0,0;L8,0;L8,8;Z;"
        }
        scene.tabBar = 8
        controls.sync()
        idle()
    }

    private fun tab(id: Int) = controls.getChildAt(1).findViewById<View>(id)

    @Test fun aMaterialTabIsTheOtherElement() {
        tabs(20, 30)
        field(3).requestFocus()
        heard.clear()
        expect("-3.13:30 40") { tab(30).requestFocusFromTouch() }
        expect("+3.13:30 40") { field(3).requestFocus() }
    }

    @Test fun aRebuiltTabBarNamesOnlyTheTabsThatItShows() {
        tabs(20, 30)
        field(3).requestFocus()
        tab(30).requestFocusFromTouch()
        heard.clear()
        val old = tab(30)
        // The tab that had the focus is gone, and another node has its id.
        tabs(20, 30, 40)
        scene.nodes.getValue(30).generation = 99
        controls.sync()
        idle()
        assertTrue(old !== tab(30) && !old.isAttachedToWindow)
        assertEquals("a detached tab", emptyList<String>(), heard.filter { it.endsWith(":30 40") })
        field(3).requestFocus()
        heard.clear()
        expect("-3.13:30 99") { tab(30).requestFocusFromTouch() }
        expect("+3.13:30 99") { field(3).requestFocus() }
    }

    @Test fun aLossToNothingNamesNoElement() {
        // Without another view to choose, Android leaves the window without a focus.
        for (view in listOf(face, canvas)) view.isFocusable = false
        for (id in 4..5) field(id).isFocusable = false
        field(3).requestFocus()
        heard.clear()
        page.isFocusable = false
        expect("-3.13:") { field(3).isEnabled = false; field(3).clearFocus() }
        field(3).isEnabled = true
        expect("+3.13:") { field(3).requestFocus() }
    }

    @Test fun aFieldKeepsTheFocusWhileItsWindowIsInTheBackground() {
        field(3).requestFocus()
        heard.clear()
        expect { controller.windowFocusChanged(false) }
        expect { controller.windowFocusChanged(true) }
    }

    @Test fun aFieldThatLeavesThePageLosesItsFocus() {
        field(4).requestFocus()
        heard.clear()
        page.removeView(field(4))
        idle()
        assertEquals("-4.14", heard.first().substringBefore(':'))
    }
}

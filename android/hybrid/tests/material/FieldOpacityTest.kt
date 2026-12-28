package exact.android

import android.app.Activity
import android.view.MotionEvent
import exact.android.images.ImageStore
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** `opacity` fades a field and what it holds. The field keeps the keyboard, as in CSS. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldOpacityTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas, onDispatchText = { _, _, _, _, _, _ -> },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )

    private fun node(id: Int, parent: Int, what: Int) = SceneNode(id).apply {
        parentId = parent
        kind = what
        width = 200f
        height = 40f
        scene.nodes[id] = this
    }

    /** Fields are over the canvas, and so over an old page that goes away over the new one. */
    @Test fun aFieldComesIntoViewAsTheOldPageGoes() {
        val here = node(1, 0, KIND_BOX)
        val beside = node(3, 0, KIND_BOX).apply { y = 100f }
        val name = node(2, here.id, KIND_FIELD).apply { opacity = 0.5f }
        val search = node(4, beside.id, KIND_FIELD)
        here.children = intArrayOf(name.id)
        beside.children = intArrayOf(search.id)
        scene.roots = intArrayOf(here.id, beside.id)
        scene.editableIds.addAll(listOf(name.id, search.id))
        page.addView(canvas)
        activity.setContentView(page)
        fun shown() = listOf(name, search).map { fields.bindings.getValue(it.id).view.alpha }
        fun goes(part: Float) = fields.applyPredictiveBackTransform(
            ExactPredictiveBack.StackFrame(
                outgoingTxPx = 20f * part, outgoingTyPx = 0f, outgoingScale = 1f, pivotXPx = 0f, pivotYPx = 0f,
                cornerRadiusPx = 0f, scrimAlpha = 0f, borderAlpha = 0f, incomingTxPx = 0f, incomingScale = 1f,
                outgoingAlpha = 1f - part, incomingAlpha = part, slides = true, over = true,
            ),
            here.id, 0f, 0f,
        )
        fields.sync(darkMode = false)
        assertEquals(listOf(0.5f, 1f), shown())
        goes(0f)
        assertEquals(listOf(0f, 1f), shown())
        goes(0.5f)
        fields.sync(darkMode = false)
        assertEquals("A change on the way", listOf(0.25f, 1f), shown())
        assertEquals("The field is in its place", 0f, fields.bindings.getValue(name.id).view.translationX, 0f)
        // A page that keeps its opacity as it goes down by its own keyframes. It is as large as the one beneath.
        fun sinks(byPx: Float) = fields.applyPredictiveBackTransform(
            ExactPredictiveBack.StackFrame(
                outgoingTxPx = 0f, outgoingTyPx = byPx, outgoingScale = 1f, pivotXPx = 100f, pivotYPx = 20f,
                cornerRadiusPx = 0f, scrimAlpha = 0f, borderAlpha = 0f, incomingTxPx = 0f, incomingScale = 1f,
                outgoingAlpha = 1f, incomingAlpha = 0f, slides = true, over = true,
            ).also { it.scaleY = 1f },
            here.id, 0f, 0f,
        )
        name.height = 20f
        sinks(19f)
        assertEquals("The page still covers a part of the field", listOf(0f, 1f), shown())
        sinks(20f)
        assertEquals("The page has left the field", listOf(0.5f, 1f), shown())
        fields.clearPredictiveBackTransform()
        assertEquals(listOf(0.5f, 1f), shown())
    }

    @Test fun aFieldThatOpacityHidesKeepsTheKeyboard() {
        val box = node(1, 0, KIND_BOX)
        val name = node(2, box.id, KIND_FIELD)
        box.children = intArrayOf(name.id)
        scene.roots = intArrayOf(box.id)
        scene.editableIds.add(name.id)
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fun sync() = fields.sync(darkMode = false).let { fields.bindings.getValue(name.id) }

        name.opacity = 0f
        val binding = sync()
        assertEquals(0f, binding.view.alpha, 0f)
        assertTrue(binding.view.requestFocus())
        val tap = MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, 20f, 20f, 0)
        assertFalse("A tap reaches a field nobody can see", binding.acceptDown(tap))

        // The boxes around a field fade it too.
        name.opacity = 0.5f
        box.opacity = 0.5f
        assertSame(binding, sync())
        assertEquals(0.25f, binding.view.alpha, 0f)
        assertTrue(binding.view.isFocused)
        assertTrue(binding.acceptDown(tap))

        box.opacity = 0f
        assertEquals(0f, sync().view.alpha, 0f)
        assertTrue(binding.view.isFocused)
        images.shutdown()
        controller.pause().stop().destroy()
    }
}

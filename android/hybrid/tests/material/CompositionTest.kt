package exact.android

import android.app.Activity
import android.view.View
import android.view.inputmethod.EditorInfo
import exact.android.images.ImageStore
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** What a field with `compositionstart` and `compositionend` tells its app. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class CompositionTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val sent = ArrayList<String>()
    private var began: (() -> Unit)? = null
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas,
        onDispatchText = { _, _, _, value, _, _ -> sent += "input $value" },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )

    private val field get() = fields.bindings.getValue(2).view

    private fun mount(readers: Int = 3) {
        val box = SceneNode(1)
        box.kind = KIND_BOX
        box.width = 200f
        box.height = 200f
        box.children = intArrayOf(2)
        scene.nodes[1] = box
        scene.roots = intArrayOf(1)
        scene.nodes[2] = SceneNode(2).apply {
            parentId = 1
            kind = KIND_FIELD
            width = 200f
            height = 40f
            fieldHints = FieldHints(readers shl 22, 0)
        }
        scene.editableIds.add(2)
        fields.onCompletion = FieldDispatch { _, _, gen, completion, _, settled ->
            sent += if (completion.marked) {
                "marked ${completion.end.value}"
            } else {
                "${if (completion.start) "start" else "end"} ${completion.end.value}|${completion.data}"
            }
            if (completion.start) began?.invoke()
            settled(gen, true, false)
        }
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(size, size)
        page.layout(0, 0, 400, 400)
        assertTrue(field.requestFocus())
    }

    private fun keyboard() = field.onCreateInputConnection(EditorInfo())!!

    private fun heard(vararg expected: String) {
        assertEquals(expected.toList(), sent)
        sent.clear()
    }

    @After fun close() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    @Test fun eachCompositionStartsOnceBeforeItsInput() {
        mount()
        val keyboard = keyboard()
        keyboard.setComposingText("か", 1)
        heard("start |", "marked か")
        keyboard.setComposingText("かな", 1)
        heard("marked かな")
        keyboard.commitText("仮名", 1)
        heard("input 仮名", "end 仮名|仮名")
        keyboard.beginBatchEdit()
        keyboard.setComposingText("x", 1)
        keyboard.finishComposingText()
        keyboard.endBatchEdit()
        heard("start 仮名|", "input 仮名x", "end 仮名x|x")
    }

    @Test fun theStartNamesTheTextThatItReplaces() {
        mount()
        val keyboard = keyboard()
        keyboard.commitText("one two", 1)
        heard("input one two")
        keyboard.setSelection(4, 7)
        keyboard.setComposingText("t", 1)
        heard("start one two|two", "marked one t")
        // The keyboard takes the whole composition back.
        keyboard.setComposingText("", 1)
        heard("input one ", "end one |")
        keyboard.setComposingRegion(0, 3)
        heard("start one |")
        keyboard.finishComposingText()
        heard("end one |one")
    }

    @Test fun aFieldThatTheStartDisablesStillHearsTheEnd() {
        mount()
        began = {
            scene.nodes.getValue(2).flags = FLAG_DISABLED
            fields.sync(darkMode = false)
        }
        val keyboard = keyboard()
        keyboard.setComposingText("か", 1)
        keyboard.finishComposingText()
        heard("start |", "end か|か")
    }

    @Test fun aLockedFieldEndsItsCompositionWithoutTheKeyboard() {
        mount()
        val node = scene.nodes.getValue(2)
        for (lock in intArrayOf(FLAG_DISABLED, FLAG_FIELD_READONLY)) {
            node.flags = 0
            fields.sync(darkMode = false)
            field.text!!.clear()
            sent.clear()
            keyboard().setComposingText("か", 1)
            heard("start |", "marked か")
            node.flags = lock
            fields.sync(darkMode = false)
            heard("end か|か")
        }
    }

    @Test fun eachReaderHearsOnlyItsEvent() {
        mount(readers = 2)
        keyboard().setComposingText("か", 1)
        keyboard().finishComposingText()
        heard("start |", "marked か")
        fields.bindings.getValue(2).fieldHints = 1 shl 22
        keyboard().setComposingText("な", 1)
        keyboard().finishComposingText()
        heard("marked かな", "end かな|な")
    }
}

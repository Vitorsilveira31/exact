package exact.android

import android.view.MotionEvent
import android.view.TextureView
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import dev.exact.shell.ExactAppSurface
import dev.exact.shell.ExactWorldSurface
import java.nio.ByteBuffer

/** A finger on a GPU surface in a real canvas: a pressable page that scrolls, over another page. */
object SurfaceTouchTest {
    private const val PAGE = 3
    private const val TERMINAL = 30

    private class ExactActivity : android.app.Activity()

    private enum class Focus { STOP, COMMAND, SLIDER, BLUR }

    private class Trial(pans: Int = 1) {
        private val pages = SlidingPagesTest::class.java.getDeclaredConstructor().apply { isAccessible = true }.newInstance()
        val canvas = field("canvas") as ExactCanvasView
        private val pressed = field("pressed") as List<*>
        private val heard = field("heard") as List<*>
        private val scene = canvas.scene
        private val page: SceneNode
        val surface: ExactAppSurface

        private fun field(name: String) =
            SlidingPagesTest::class.java.getDeclaredField(name).apply { isAccessible = true }.get(pages)

        private fun call(name: String) {
            SlidingPagesTest::class.java.getDeclaredMethod(name).apply { isAccessible = true }.invoke(pages)
        }

        init {
            call("open")
            canvas.cancelPredictiveBackImmediate(clearGestureFence = true)
            page = scene.nodes.getValue(PAGE)
            page.flags = FLAG_SCROLLS or FLAG_PRESSABLE
            page.contentHeight = 2000f
            page.hearsPointer = true
            val listener = object : ExactWorldSurface.Listener {
                override fun onReady() {}
                override fun onFailure(message: String) = error(message)
                override fun onRecord(json: String) {}
            }
            val row = ShownSurface(TERMINAL, scene.nodes.getValue(TERMINAL).generation, "terminal", byteArrayOf(), pans)
            surface = ExactAppSurface(ExactActivity(), "terminal", listener, {}, Unit)
            val view = CanvasSurface(row, TextureView(canvas.context), canvas, listener)
            view.input = SurfaceInput(canvas, row, surface)
            canvas.changeSurface(view, true)
            scene.shownSurfaces = listOf(row)
        }

        /** Around the page and the surface. */
        fun surround(policy: Int) {
            scene.nodes.getValue(1).motion = CanvasMotion(0, 0, policy, 0f, 0f, 1f, null)
        }

        fun touch(action: Int, y: Int, x: Int = 40) {
            val event = MotionEvent.obtain(1L, 1L, action, x.toFloat(), y.toFloat(), 0)
            if (!canvas.surfaces.single().input.touch(event)) canvas.onTouchEvent(event)
            event.recycle()
        }

        fun moveFocus(to: Focus) {
            val ime = InputMethodManager()
            canvas.context.services[InputMethodManager::class.java] = ime
            scene.nodes.getValue(TERMINAL).flags = 1 shl 8
            touch(MotionEvent.ACTION_DOWN, 40)
            touch(MotionEvent.ACTION_UP, 40)
            val old = checkNotNull(canvas.onCreateInputConnection(EditorInfo()))
            check(ime.openForTest && old.setComposingText("e", 1))
            page.flags = FLAG_FOCUSABLE or (1 shl 14) or (1 shl 8)
            if (to == Focus.COMMAND) {
                canvas.commandKeys(PAGE, blur = false)
            } else if (to == Focus.BLUR) {
                canvas.commandKeys(0, blur = true)
            } else {
                if (to == Focus.SLIDER) {
                    page.kind = KIND_RANGE
                    page.flags = FLAG_PRESSABLE
                    scene.readSlider(page, ByteBuffer.allocate(17).apply {
                        putFloat(5f).putFloat(0f).putFloat(10f).putFloat(1f).put(0)
                        flip()
                    })
                }
                val stops = ArrayList<View>()
                canvas.addFocusables(stops, View.FOCUS_FORWARD, View.FOCUSABLES_ALL)
                check(stops.single { it.tag == PAGE }.requestFocus(View.FOCUS_FORWARD, null))
            }
            check(canvas.isFocused)
            check(surface.edits == listOf("[0,1]e", "")) { "draft on focus transfer: ${surface.edits}" }
            check(!old.commitText("late", 1))
            val info = EditorInfo()
            val next = canvas.onCreateInputConnection(info)
            if (to == Focus.BLUR || to == Focus.SLIDER) {
                check(!ime.openForTest && next == null)
            } else {
                check(ime.openForTest && next != null && info.inputType == android.text.InputType.TYPE_NULL)
                check(next.commitText("x", 1) && heard.isNotEmpty())
            }
        }

        fun covers() {
            page.flags = page.flags or FLAG_COVERED
            canvas.onSceneUpdated()
            page.flags = page.flags and FLAG_COVERED.inv()
        }

        fun groupIsOneStop(): Boolean {
            page.flags = 0
            page.role = ROLE_GROUP
            page.label = "Shell"
            return CanvasAccessibility.exposes(scene, page)
        }

        fun holdsPress() = canvas.pressedId != 0 || canvas.ripple.targetId != 0

        fun expect(name: String, scrolled: Boolean, vararg events: String) {
            check(surface.events == events.asList()) { "$name: ${surface.events}" }
            check(pressed.isEmpty() && heard.isEmpty()) { "$name: the page heard $pressed $heard" }
            check(!holdsPress()) { "$name: the page holds a press" }
            check(page.scrollY > 0f == scrolled) { "$name: the page is at ${page.scrollY}" }
            check(!canvas.draggingScroll) { "$name: the page still drags" }
        }
    }

    private const val DOWN = "0/0 40.0,40.0"
    private const val CANCEL = "3/0 40.0,40.0"

    private fun interrupted(name: String, by: ExactCanvasView.(Trial) -> Unit) {
        for (pans in 0..1) Trial(pans).run {
            touch(MotionEvent.ACTION_DOWN, 40)
            canvas.by(this)
            touch(MotionEvent.ACTION_MOVE, 0)
            touch(MotionEvent.ACTION_UP, 0)
            expect(name, false, DOWN, CANCEL)
        }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        Trial().run {
            touch(MotionEvent.ACTION_DOWN, 40)
            check(!holdsPress()) { "the page took a press" }
            touch(MotionEvent.ACTION_MOVE, 41)
            touch(MotionEvent.ACTION_UP, 41)
            expect("a tap", false, DOWN, "2/0 40.0,41.0", "1/0 40.0,41.0")
        }
        Trial().run {
            touch(MotionEvent.ACTION_DOWN, 40)
            for (y in listOf(10, 5, 0)) touch(MotionEvent.ACTION_MOVE, y)
            check(canvas.draggingScroll) { "the scroller lost the finger" }
            touch(MotionEvent.ACTION_UP, 0)
            expect("a scroll", true, DOWN, CANCEL)
        }
        // `touch-action="pan-left pan-y"` closes the way to the left also for the page inside it.
        Trial(pans = 3).run {
            surround(259)
            touch(MotionEvent.ACTION_DOWN, 100, x = 200)
            touch(MotionEvent.ACTION_MOVE, 98, x = 150)
            touch(MotionEvent.ACTION_MOVE, 10, x = 150)
            touch(MotionEvent.ACTION_UP, 10, x = 150)
            expect("a closed way", false, "0/0 200.0,100.0", "2/0 150.0,98.0", "2/0 150.0,10.0", "1/0 150.0,10.0")
        }
        interrupted("a back gesture") { onPredictiveBackStarted(0, 0f, false) }
        interrupted("the Back button") { onPredictiveBackInvoked() }
        interrupted("a dialog") { onSurfaceActivityChanged(false) }
        interrupted("a hidden window") {
            ExactCanvasView::class.java.getDeclaredMethod("onWindowVisibilityChanged", Int::class.java)
                .apply { isAccessible = true }.invoke(this, View.GONE)
        }
        interrupted("another page") { it.covers() }
        Trial().run {
            canvas.onPredictiveBackStarted(0, 0f, false)
            check(canvas.predictiveBack?.isActive == true) { "the page does not follow the finger" }
            touch(MotionEvent.ACTION_DOWN, 40)
            touch(MotionEvent.ACTION_MOVE, 0)
            canvas.cancelPredictiveBackImmediate(clearGestureFence = true)
            touch(MotionEvent.ACTION_UP, 0)
            expect("a touch during the back gesture", false)
            touch(MotionEvent.ACTION_DOWN, 40)
            touch(MotionEvent.ACTION_CANCEL, 40)
            expect("the next touch", false, DOWN, CANCEL)
        }
        for (to in Focus.entries) Trial().moveFocus(to)
        check(!Trial().groupIsOneStop()) { "a named group hides the surface in it" }
        println("SurfaceTouchTest passed")
    }
}

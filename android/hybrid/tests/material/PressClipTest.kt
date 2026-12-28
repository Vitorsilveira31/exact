package exact.android

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import exact.android.images.ImageStore
import java.time.Duration
import kotlin.math.hypot
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowSystemClock

/** The highlight of a press stays in the boxes that cut the pressed element, and text in a box that cuts it. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class PressClipTest {
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val measurer = TextMeasurer(1f)
    private val vectors = ExactVectorRenderer(activity.assets)
    private val page = ExactCanvasView(
        activity, scene, measurer, images, vectors, ExactThemeState(), { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val image = Bitmap.createBitmap(200, 200, Bitmap.Config.ARGB_8888)

    init {
        fill()
        scene.roots = intArrayOf(1)
        activity.setContentView(page)
        layout(page)
    }

    private fun fill() {
        node(1, 0, 0f, 0f, 200f, 200f).children = intArrayOf(2, 4)
        // A card with round corners, and a list that shows a part of its row.
        node(2, 1, 10f, 10f, 100f, 100f).run {
            children = intArrayOf(3)
            clipEnabled = true
            clipW = 100f
            clipH = 100f
            radiusTL = 20f
            radiusTR = 20f
        }
        node(3, 2, 0f, 0f, 100f, 40f).flags = FLAG_PRESSABLE
        node(4, 1, 10f, 120f, 100f, 50f).run {
            children = intArrayOf(5)
            flags = FLAG_SCROLLS
            contentWidth = 100f
            contentHeight = 200f
        }
        node(5, 4, 0f, 30f, 100f, 40f).flags = FLAG_PRESSABLE
    }

    @After fun finish() = images.shutdown()

    private fun node(id: Int, parent: Int, x: Float, y: Float, width: Float, height: Float) = SceneNode(id).also {
        it.parentId = parent
        it.x = x
        it.y = y
        it.width = width
        it.height = height
        scene.nodes[id] = it
    }

    private fun layout(view: View) {
        val size = View.MeasureSpec.makeMeasureSpec(200, View.MeasureSpec.EXACTLY)
        view.measure(size, size)
        view.layout(0, 0, 200, 200)
    }

    private fun expect(view: View, vararg points: Triple<Int, Int, Boolean>) {
        // The wave waits in a list until the press is no scroll, and then spreads.
        repeat(2) {
            image.eraseColor(Color.TRANSPARENT)
            view.draw(Canvas(image))
            shadowOf(activity.mainLooper).idleFor(Duration.ofSeconds(1))
        }
        lit(*points)
    }

    private fun lit(vararg points: Triple<Int, Int, Boolean>) {
        for ((x, y, lit) in points) assertEquals("($x, $y)", lit, image.getPixel(x, y) != Color.TRANSPARENT)
    }

    private fun press(x: Float, y: Float) {
        page.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, x, y, 0))
        shadowOf(activity.mainLooper).idleFor(Duration.ofSeconds(1))
    }

    /** Release the press and draw the middle of its fade. */
    private fun fade(x: Float, y: Float, vararg points: Triple<Int, Int, Boolean>) {
        page.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_UP, x, y, 0))
        ShadowSystemClock.advanceBy(Duration.ofMillis(60))
        image.eraseColor(Color.TRANSPARENT)
        page.draw(Canvas(image))
        lit(*points)
    }

    @Test fun aCardCutsTheCircleOfASwitchThatItsLabelPresses() {
        // The label fills the card, and its switch stands in the round corner.
        scene.nodes.getValue(2).children = intArrayOf(6)
        node(6, 2, 0f, 0f, 100f, 40f).run {
            flags = FLAG_TOGGLE_LABEL
            children = intArrayOf(7)
        }
        val switch = node(7, 6, 0f, 0f, 52f, 32f)
        switch.kind = KIND_SWITCH
        switch.flags = FLAG_PRESSABLE
        scene.trackToggle(switch)
        // The circle of the thumb has its middle at (26, 26). The switch itself reaches from (10, 10) to (62, 42).
        val points = arrayOf(
            Triple(40, 14, true), Triple(26, 44, true), Triple(12, 34, true),
            Triple(12, 12, false), Triple(14, 14, false), Triple(8, 26, false), Triple(26, 8, false),
        )
        for (x in listOf(90f, 40f)) {
            assertEquals(7, hitTestScene(scene, 0, { null }, x, 30f).pressableId)
            press(x, 30f)
            // Only the wave shows, not the switch under it.
            scene.toggles.clear()
            expect(page, *points)
            fade(x, 30f, *points)
            scene.trackToggle(switch)
            shadowOf(activity.mainLooper).idleFor(Duration.ofSeconds(1))
            page.draw(Canvas(image))
        }
    }

    @Test fun aColumnCutsTheHighlightOfARowThatReachesPastIt() {
        // Two columns of 90 stand side by side, and a row of the first one is as wide as both.
        scene.nodes.getValue(2).clipEnabled = false
        scene.nodes.getValue(3).width = 180f
        node(6, 0, 0f, 0f, 90f, 200f)
        for ((id, x) in listOf(1 to 0f, 6 to 90f)) scene.entryByNode[id] = SceneEntry(
            visit = id.toLong(), nodeId = id, outlet = 1, colX = x, colW = 90f, order = 0, modalGroup = 0,
            column = if (id == 1) 0 else 1, presentation = 0, selected = true, backGuarded = false, isPlaceholder = false,
        )
        scene.roots = intArrayOf(1, 6)
        val points = arrayOf(Triple(12, 30, true), Triple(88, 30, true), Triple(92, 30, false), Triple(180, 30, false))
        press(60f, 30f)
        expect(page, *points)
        fade(60f, 30f, *points)
    }

    @Test fun aCardCutsTheHighlightOfItsRow() {
        press(60f, 30f)
        expect(page, Triple(60, 12, true), Triple(12, 45, true), Triple(12, 12, false), Triple(107, 12, false))
    }

    @Test fun aListCutsTheHighlightOfARowThatItShowsInPart() {
        press(60f, 160f)
        expect(page, Triple(60, 152, true), Triple(60, 168, true), Triple(60, 175, false))
    }

    /** As a drawer does: the tap makes the page inert, and the page moves aside or the drawer covers it. */
    private fun tapThenMove(x: Float = 60f, y: Float = 30f, change: () -> Unit) {
        press(x, y)
        page.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_UP, x, y, 0))
        for (node in scene.nodes.values) node.inert = true
        change()
        page.onSceneUpdated()
        image.eraseColor(Color.TRANSPARENT)
        page.draw(Canvas(image))
    }

    @Test fun theHighlightMovesWithAPageThatItsTapMadeInert() {
        tapThenMove { scene.nodes.getValue(1).x = 80f }
        lit(Triple(60, 30, false), Triple(140, 30, true))
    }

    @Test fun aBoxThatCoversTheButtonCoversTheHighlight() {
        tapThenMove {
            node(6, 0, 0f, 0f, 200f, 200f).bgColor = Color.WHITE
            scene.roots = intArrayOf(1, 6)
        }
        assertEquals(Color.WHITE, image.getPixel(60, 30))
    }

    @Test fun aCoverEndsTheHighlightOfARowThatItsListCuts() {
        // The row reaches past the end of the cover, but its list does not show it there.
        scene.nodes.getValue(5).height = 80f
        tapThenMove(60f, 160f) {
            node(6, 0, 0f, 0f, 200f, 200f).bgColor = Color.WHITE
            scene.roots = intArrayOf(1, 6)
        }
        assertEquals(Color.WHITE, image.getPixel(60, 160))
    }

    @Test fun aListThatStandsStillCutsTheHighlightWhereItsRowIsNow() {
        tapThenMove(60f, 160f) { scene.nodes.getValue(5).y = -5f }
        lit(Triple(60, 117, false), Triple(60, 123, true), Triple(60, 152, true), Triple(60, 157, false))
    }

    @Test fun theCornersOfACardStayBehindWhenItsButtonLeavesThem() {
        tapThenMove { scene.nodes.getValue(3).y = 40f }
        lit(Triple(60, 45, false), Triple(12, 52, true), Triple(107, 52, true), Triple(60, 88, true))
    }

    @Test fun aPageThatBeginsToCutItsButtonCutsTheHighlight() {
        tapThenMove {
            scene.nodes.getValue(1).run {
                clipEnabled = true
                clipW = 80f
                clipH = 200f
            }
        }
        lit(Triple(75, 30, true), Triple(85, 30, false))
    }

    /** Draw a box as the engine's sample of it says. */
    private fun sample(id: Int, change: GestureController.TransformState.() -> Unit) {
        fun map(name: String) = GestureController::class.java.getDeclaredField(name).run {
            isAccessible = true
            @Suppress("UNCHECKED_CAST")
            get(page.gestures) as MutableMap<Int, Any>
        }
        map("photos")[id] = id
        map("transforms")[id] = GestureController.TransformState().apply(change)
    }

    /** Draw the page at [factor] of its size about its middle. */
    private fun scalePage(factor: Float) = sample(1) {
        scale = factor
        scaleY = factor
    }

    @Test fun theHighlightShrinksWithItsPage() {
        tapThenMove { scalePage(0.5f) }
        lit(Triple(53, 60, false), Triple(57, 70, true), Triple(80, 57, true), Triple(103, 70, true), Triple(107, 60, false), Triple(80, 77, false))
    }

    @Test fun theHighlightGrowsWithAPageThatWasSmallAtThePress() {
        scalePage(0.5f)
        press(80f, 65f)
        expect(page, Triple(53, 60, false), Triple(57, 70, true), Triple(103, 70, true), Triple(80, 77, false))
        page.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_CANCEL, 80f, 65f, 0))
        // The card cuts its button, so let the button show whole.
        scene.nodes.getValue(2).clipEnabled = false
        tapThenMove(80f, 65f) { scalePage(1f) }
        lit(Triple(8, 30, false), Triple(12, 30, true), Triple(107, 30, true), Triple(112, 30, false), Triple(60, 52, false))
    }

    private fun showAsDialog() {
        scene.nodes.getValue(1).flags = FLAG_DIALOG_ROOT or FLAG_PRESSABLE
        page.renderRootOverride = 1
    }

    @Test fun theHighlightStaysOnAButtonOfADialogThatIsDrawnSmaller() {
        showAsDialog()
        scalePage(0.5f)
        press(80f, 65f)
        expect(page, Triple(53, 60, false), Triple(57, 70, true), Triple(103, 70, true), Triple(80, 77, false))
    }

    @Test fun theHighlightOfADialogMovesWithIt() {
        showAsDialog()
        sample(1) { tx = 40f }
        press(180f, 100f)
        expect(page, Triple(35, 100, false), Triple(45, 100, true), Triple(195, 100, true))
    }

    @Test fun aCoverOfAListThatAGestureMadeShorterEndsTheHighlight() {
        scene.nodes.getValue(5).y = 0f
        sample(4) { heightOverride = 20f }
        tapThenMove(60f, 130f) {
            node(6, 0, 0f, 0f, 200f, 145f).bgColor = Color.WHITE
            scene.roots = intArrayOf(1, 6)
        }
        assertEquals(Color.WHITE, image.getPixel(60, 130))
    }

    @Test fun aCoverOfWhatARoundListShowsInsideItsBorderEndsTheHighlight() {
        scene.nodes.getValue(5).y = 0f
        scene.nodes.getValue(4).run {
            clipEnabled = true
            clipX = 10f
            clipY = 10f
            clipW = 80f
            clipH = 30f
            radiusTL = 12f
        }
        tapThenMove(60f, 145f) {
            node(6, 0, 20f, 130f, 80f, 30f).bgColor = Color.WHITE
            scene.roots = intArrayOf(1, 6)
        }
        assertEquals(Color.WHITE, image.getPixel(60, 145))
    }

    @Test fun theCircleOfAToggleStaysOnItWhenItsPageShrinks() {
        scene.nodes.getValue(1).children = intArrayOf(6)
        node(6, 1, 30f, 30f, 20f, 20f).run {
            kind = KIND_CHECKBOX
            flags = FLAG_PRESSABLE
        }
        tapThenMove(40f, 40f) { scalePage(0.5f) }
        // The circle of 40 is now one of 20 about (70, 70).
        lit(Triple(62, 70, true), Triple(78, 70, true), Triple(70, 62, true), Triple(70, 78, true), Triple(57, 70, false), Triple(83, 70, false))
    }

    @Test fun theHighlightOfALinkStaysOnItWhenItsPageShrinks() {
        scene.nodes.getValue(1).children = intArrayOf(6)
        val paragraph = node(6, 1, 20f, 20f, 160f, 40f)
        paragraph.children = intArrayOf(7, 8)
        // Spaces leave no ink, and these do not break.
        for ((id, length) in listOf(7 to 4, 8 to 12)) node(id, 6, 0f, 0f, 0f, 0f).text = "\u00a0".repeat(length)
        for (id in 6..8) scene.nodes.getValue(id).run {
            kind = KIND_TEXT
            fontSize = 20f
        }
        scene.nodes.getValue(8).flags = FLAG_PRESSABLE
        page.draw(Canvas(image))
        val hit = hitTestScene(scene, 0, { null }, 60f, 30f)
        tapThenMove { scalePage(0.5f) }
        assertEquals(8, hit.pressableId)
        val left = (50f + hit.pressableX / 2f).toInt()
        val right = (50f + (hit.pressableX + hit.pressableW) / 2f).toInt()
        val y = (50f + (hit.pressableY + hit.pressableH / 2f) / 2f).toInt()
        lit(Triple(left - 3, y, false), Triple(left + 3, y, true), Triple(right - 3, y, true), Triple(right + 3, y, false))
    }

    @Test fun aWholeNewSceneKeepsTheHighlight() {
        press(60f, 30f)
        val old = scene.nodes.getValue(2)
        fill()
        // The scene uses the old nodes again for others.
        old.clipW = 0f
        old.clipH = 0f
        expect(page, Triple(60, 12, true), Triple(12, 12, false))
    }

    @Test fun aParagraphCutsItsTextAndTheButtonInIt() {
        // Four lines of text in a box for two, under a button that starts in a corner of the box.
        val text = node(6, 0, 40f, 40f, 100f, 40f).apply {
            kind = KIND_TEXT
            fontSize = 16f
            children = intArrayOf(7)
            clipW = 100f
            clipH = 40f
        }
        node(7, 6, 0f, 0f, 0f, 0f).run {
            kind = KIND_TEXT
            role = ROLE_BUTTON
            flags = FLAG_PRESSABLE
            this.text = "MMMMMMM MMMMMMM MMMMMMM MMMMMMM"
            fontSize = 16f
        }
        scene.roots = intArrayOf(6)
        fun inkOutside(radius: Int): Int {
            image.eraseColor(Color.TRANSPARENT)
            page.onSceneUpdated()
            page.draw(Canvas(image))
            val box = RectF(40f, 40f, 140f, 80f)
            // The pixels on the edge of a corner are cut in part.
            fun inside(x: Int, y: Int): Boolean {
                val dx = maxOf(box.left + radius - (x + 0.5f), x + 0.5f - (box.right - radius), 0f)
                val dy = maxOf(box.top + radius - (y + 0.5f), y + 0.5f - (box.bottom - radius), 0f)
                return box.contains(x + 0.5f, y + 0.5f) && (radius == 0 || hypot(dx, dy) < radius + 1f)
            }
            var out = 0
            for (y in 0 until 200) for (x in 0 until 200) if (image.getPixel(x, y) != Color.TRANSPARENT && !inside(x, y)) out++
            return out
        }
        fun reached(x: Float, y: Float) = listOf(
            hitTestScene(scene, 0, { null }, x, y).pressableId,
            (page.accessibilityNodeProvider as CanvasAccessibility).getVirtualViewAt(x, y),
        ).map { it == 7 }

        assertTrue("text that shows its overflow", inkOutside(0) > 100)
        text.clipEnabled = true
        assertEquals("ink outside a square box", 0, inkOutside(0))
        assertEquals(listOf(true, true), reached(43f, 43f))
        with(text) { radiusTL = 20f; radiusTR = 20f; radiusBR = 20f; radiusBL = 20f }
        assertEquals("ink outside a round box", 0, inkOutside(20))
        assertEquals("a finger and TalkBack in a cut corner", listOf(false, false), reached(43f, 43f))
        assertEquals(listOf(true, true), reached(80f, 50f))
    }

    @Test fun theCardStandsStillWhileItsButtonTurns() {
        val primitives = CanvasPrimitives(1f, measurer, vectors, ExactThemeState())
        lateinit var ripple: PressRipple
        val layer = object : View(activity) {
            override fun onDraw(canvas: Canvas) { ripple.drawForTarget(canvas, scene, primitives = primitives) }
        }
        ripple = PressRipple(layer, 1f)
        val frame = FrameLayout(activity).apply {
            addView(layer)
            layout(this)
        }
        val turned = GestureController.TransformState().apply {
            rotateDeg = 90f
            scale = 2f
            scaleY = 2f
        }
        ripple.pressNode(scene, scene.nodes.getValue(3), hitTestScene(scene, 0, { null }, 60f, 30f), Color.RED, turned)
        ripple.follow(scene, 0, 200f) { id -> turned.takeIf { id == 3 } }
        // The button stands on its end now, from y = -70 to 130, and the card ends at 110.
        expect(frame, Triple(60, 100, true), Triple(60, 5, false), Triple(60, 115, false), Triple(25, 60, true), Triple(105, 60, false))
    }
}

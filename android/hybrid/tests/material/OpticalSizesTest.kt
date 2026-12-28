package exact.android

import android.app.Activity
import android.graphics.Color
import android.graphics.Paint
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** `font-optical-sizing: auto`. Inter has drawings from 14 px, with wide letters, to 32 px, with narrow ones. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "xhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class OpticalSizesTest {
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    private val fonts = ExactFontRegistry(activity.assets)
    private val measurer = PlanTextMeasurer(2f, fonts, null)
    private val word = "Hamburgefonstiv"

    /** The word's width in ems, as measured, drawn, shaped and typed. */
    private fun widths(family: Int, size: Float): List<Float> {
        val out = FloatArray(3)
        measurer.measure(word, size, 400, family, false, 0f, 0f, false, Float.POSITIVE_INFINITY, 0, out)
        val scene = SceneState()
        val field = SceneNode(1).apply {
            kind = KIND_FIELD
            text = word
            fontSize = size
            fontFamily = family
            width = 400f
            height = 60f
        }
        scene.nodes[1] = field
        scene.roots = intArrayOf(1)
        scene.editableIds.add(1)
        val fields = ExactFieldHost(
            activity, activity.packageName, FieldScrollLayout(activity), scene, null, fonts = fonts,
            onDispatchText = { _, _, _, _, _, _ -> }, onDispatchEnd = { _, _, _, _, _, _ -> },
            onDispatchFocus = { _, _, _, _ -> },
        )
        fields.sync(darkMode = false)
        val stack = if (family == 8) "stack:Brand" else "stack:InterVariable"
        fun ems(paint: Paint) = paint.measureText(word) / paint.textSize
        return listOf(
            out[0] / size,
            ems(measurer.drawPaintFor(field, Color.BLACK)),
            ems(Tier2Shaper(fonts, 2f).makePaint(stack, size, 400, "")),
            ems(fields.bindings.getValue(1).view.paint),
        )
    }

    @Test
    fun aTextHasTheDrawingForItsSize() {
        // The second family has no declared weights.
        for (family in listOf(8, 9)) {
            for ((size, width) in listOf(12f to 8.13f, 14f to 8.13f, 20f to 7.92f, 32f to 7.50f, 48f to 7.50f)) {
                for (measured in widths(family, size)) assertEquals("$family at $size px", width, measured, 0.05f)
            }
        }
    }

    @Test
    fun aFileWithoutDeclaredWeightsStillGetsTheRequestedOne() {
        assertEquals(700, fonts.resolveTypeface(9, 700, false, 32).weight)
    }
}

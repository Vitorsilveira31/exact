package exact.android

import android.graphics.Paint
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** A ligature gives its first letter the advance of the whole cluster. */
internal fun Paint.officeAdvances(): Int {
    val text = "office".toCharArray()
    val advances = FloatArray(text.size)
    getTextRunAdvances(text, 0, text.size, 0, text.size, false, advances, 0)
    return advances.count { it > 0f }
}

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class SpacedLettersTest {
    private fun shaped(text: String, spaced: Boolean, rtl: Boolean = false): Int {
        val run = ByteBuffer.wrap(Tier2Shaper().shapeRun(text, 0, text.length, "sans-serif", 16f, 400, rtl, "", spaced))
            .order(ByteOrder.LITTLE_ENDIAN)
        run.float
        repeat(run.int) { run.get(ByteArray(run.short.toInt())) }
        return (0 until run.int).count {
            val advance = run.getFloat(run.position() + 6)
            run.position(run.position() + 22)
            advance > 0f
        }
    }

    @Test
    fun spacedLettersFormNoOptionalLigature() {
        assertEquals(4, shaped("office", spaced = false))
        assertEquals(6, shaped("office", spaced = true))
        val measurer = TextMeasurer(1f)
        fun painted(spacing: Float) = measurer.paintFor(16f, 400, 0, false, false, spacing).officeAdvances()
        assertEquals(4, painted(0f))
        // Android itself keeps the ligature at this spacing.
        assertEquals(6, painted(0.25f))
        assertEquals(6, painted(3f))
        for (spaced in listOf(false, true)) assertEquals(3, shaped("سلام", spaced, rtl = true))
    }
}

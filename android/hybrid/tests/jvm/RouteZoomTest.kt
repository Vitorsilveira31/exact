package exact.android

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** A pushed page grows out of its source, on changes that the engine sent. */
object RouteZoomTest {
    private const val DENSITY = 2f
    private const val WIDTH = 390f * DENSITY
    private const val HEIGHT = 844f * DENSITY

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private fun near(expected: Float, actual: Float, label: String) {
        if (kotlin.math.abs(expected - actual) > 0.01f) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val buf = ByteBuffer.wrap(File(args.single()).readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        fun field() = ByteArray(buf.int).also { buf.get(it) }
        val scene = SceneState()
        val back = PredictiveBackController()
        val calm = PredictiveBackController()
        var now = 1000L
        var grown = 0
        while (buf.hasRemaining()) {
            val step = field().decodeToString()
            val photo = field().singleOrNull()
            scene.applyDelta(field())
            now += 100
            back.onSceneUpdated(scene, false, now)
            // The step before may still be growing. A new page ends it.
            same(false, back.zooming, "$step leaves the last page growing")
            back.onPagesChanged(scene, false, DENSITY, WIDTH, HEIGHT, now)
            same(photo != null, back.zooming, "$step grows")
            same(false, calm.onPagesChanged(scene, true, DENSITY, WIDTH, HEIGHT, now), "$step moves with less motion")
            if (photo == null) continue
            grown++
            fun frame() = back.currentFrame(WIDTH, HEIGHT, DENSITY)!!
            // The photo is 100 by 80, and the page is wider than it is for its height.
            val start = frame()
            val scale = 100f * DENSITY / WIDTH
            near(scale, start.outgoingScale, "$step scale")
            near(0f, start.outgoingTxPx, "$step left")
            near(photo * 80f * DENSITY, start.outgoingTyPx, "$step top")
            near(100f * DENSITY, start.outgoingWidthPx * scale, "$step width")
            near(80f * DENSITY, start.outgoingHeightPx * scale, "$step height")
            near(10f * DENSITY, start.cornerRadiusPx * scale, "$step corners")
            near(0f, start.outgoingAlpha, "$step fades in")
            fun beneath(label: String) = same(true, back.isIncomingNode(scene.entries.first().nodeId), "$step $label")
            beneath("page beneath")
            same(true, back.stepAnimation(now + ROUTE_ZOOM_MS / 2), "$step half way")
            val middle = frame()
            same(true, middle.outgoingScale > scale && middle.outgoingScale < 1f, "$step scale half way")
            // A change that leaves the page in place does not disturb it.
            back.onSceneUpdated(scene, false, now + ROUTE_ZOOM_MS / 2)
            beneath("page beneath half way")
            if (grown == 1) continue
            if (grown == 3) {
                same(true, back.onStarted(scene, ExactPredictiveBack.EDGE_LEFT, 0f, false, false), "$step swiped back")
                back.onProgressed(0.5f, ExactPredictiveBack.EDGE_LEFT, 0f)
                same(Float.MAX_VALUE, frame().outgoingWidthPx, "$step moves with the finger")
                continue
            }
            same(false, back.stepAnimation(now + ROUTE_ZOOM_MS), "$step at its end")
            same(false, back.isActive, "$step is in place")
        }
        same(3, grown, "pages that grew")
        println("RouteZoomTest passed")
    }
}

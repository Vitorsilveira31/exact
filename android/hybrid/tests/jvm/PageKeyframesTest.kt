package exact.android

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Pages that play their own keyframes, on changes that the engine sent. */
object PageKeyframesTest {
    private const val DENSITY = 2f
    private const val WIDTH = 390f * DENSITY
    private const val HEIGHT = 844f * DENSITY

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private val changes = HashMap<String, ArrayList<ByteArray>>()

    /** An app that shows its first page. */
    private class Host {
        val scene = SceneState()
        val back = PredictiveBackController()

        init {
            scene.beforeRemovals = { back.leavingPage(scene, it, DENSITY) }
            change("open")
        }

        /** The change that opens `page`, or the one that closes it again. */
        fun change(page: String, closes: Boolean = false, still: Boolean = false): Boolean {
            scene.applyDelta(changes.getValue(page)[if (closes) 1 else 0])
            back.onSceneUpdated(scene, false, 1000L)
            return back.onPagesChanged(scene, still, DENSITY, WIDTH, HEIGHT, 1000L)
        }

        fun rest() {
            back.stepAnimation(100_000L)
            same(false, back.isActive, "at rest")
        }

        fun press(page: String) {
            back.onStarted(scene, ExactPredictiveBack.EDGE_LEFT, 300f, false, false)
            back.onProgressed(0.5f, ExactPredictiveBack.EDGE_LEFT, 300f)
            same(true, back.phase == ExactPredictiveBack.Phase.SCRUBBING, "$page follows the finger")
        }

        fun at(ms: Long): String {
            same(true, back.stepAnimation(1000L + ms), "still moves after $ms ms")
            return look()
        }

        /** The upper page and the opacity of the lower one, which must not move. */
        fun look(): String {
            val f = back.currentFrame(WIDTH, HEIGHT, DENSITY)!!
            same(listOf(0f, 1f, 0f, 0f, 0f), listOf(f.incomingTxPx, f.incomingScale, f.scrimAlpha, f.cornerRadiusPx, f.borderAlpha), "the page beneath")
            val scaleY = if (f.scaleY.isNaN()) f.outgoingScale else f.scaleY
            return "${f.outgoingTxPx} ${f.outgoingTyPx} ${f.outgoingScale} $scaleY ${f.degrees} ${f.outgoingAlpha} ${f.incomingAlpha}"
        }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        // The class that stands in for the sampler is ahead of the app's own at run time only.
        @Suppress("UNCHECKED_CAST")
        val sampled = PageKeyframesNative::class.java.getField("LOOKS").get(null) as HashMap<String, Array<DoubleArray>>
        val buf = ByteBuffer.wrap(File(args.single()).readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        fun field() = ByteArray(buf.int).also { buf.get(it) }
        var opened = ""
        while (buf.hasRemaining()) {
            val name = field().decodeToString()
            val kind = field().decodeToString()
            val bytes = field()
            if (kind == "look") {
                val looks = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN).asDoubleBuffer()
                sampled[name] = Array(looks.remaining() / 8) { DoubleArray(8) { looks.get() } }
                continue
            }
            if (name != "back") opened = name
            changes.getOrPut(opened) { ArrayList() }.add(bytes)
        }
        pushAndPop()
        backGesture()
        atOnce()
        oneSide()
        platform()
        fields()
        println("PageKeyframesTest passed")
    }

    private fun pushAndPop() {
        for (page in listOf("fade", "camera")) {
            val host = Host()
            same(true, host.change(page), "$page opens")
            same(false, host.back.slidesOver, "$page is drawn over the page beneath")
            same("0.0 0.0 1.0 1.0 0.0 0.0 1.0", host.at(0), "$page at the start of a push")
            same("0.0 0.0 1.0 1.0 0.0 0.5 1.0", host.at(100), "$page in the middle of a push")
            same("0.0 0.0 1.0 1.0 0.0 0.95 1.0", host.at(190), "$page at the end of a push")
            same(false, host.back.stepAnimation(1200L), "$page is in place after 200 ms")
            same(true, host.change(page, closes = true), "$page closes")
            same(true, host.back.slidesOver, "$page goes as a picture")
            same("0.0 0.0 1.0 1.0 0.0 1.0 0.0", host.at(0), "$page at the start of a pop")
            same("0.0 0.0 1.0 1.0 0.0 0.5 0.5", host.at(50), "$page in the middle of a pop")
            same(false, host.back.stepAnimation(1100L), "$page is gone after 100 ms")
        }
        val host = Host()
        host.change("rise")
        // 8 px and half of the height, 90 degrees, half as wide and twice as high.
        same("${8 * DENSITY} ${HEIGHT / 2} 0.5 2.0 90.0 0.5 1.0", host.at(0), "a page that grows, at the start")
        same("${4 * DENSITY} ${HEIGHT / 4} 0.75 1.5 45.0 0.75 1.0", host.at(200), "in the middle")
        same(false, host.back.stepAnimation(1400L), "at the end")
        host.change("rise", closes = true)
        same("0.0 0.0 1.0 1.0 0.0 1.0 0.0", host.at(0), "a page that sinks, at the start")
        same("0.0 ${HEIGHT / 2} 1.0 1.0 0.0 1.0 0.0", host.at(100), "in the middle")
        same(false, host.back.stepAnimation(1200L), "at the end")
    }

    private fun backGesture() {
        for (cancels in listOf(true, false)) {
            val host = Host()
            host.change("rise")
            host.rest()
            host.press("rise")
            val half = "0.0 ${HEIGHT / 2} 1.0 1.0 0.0 1.0 1.0"
            same(half, host.look(), "held at half")
            if (cancels) {
                same(true, host.back.onCancelled(1000L), "the page returns")
                same(half, host.at(0), "from where the finger left it")
                same(true, host.at(40).split(" ")[1].toFloat() in 1f..HEIGHT / 2 - 1f, "on its way back")
                same(false, host.back.stepAnimation(1000L + ExactPredictiveBack.CANCEL_SETTLE_MS), "in place")
                continue
            }
            same(true, host.back.onInvoked() > 0L, "Back is certain")
            same(half, host.look(), "until the change arrives")
            same(false, host.change("rise", closes = true), "the gesture has the page already")
            same(half, host.look(), "the page goes on from there")
            same("0.0 ${HEIGHT * 3 / 4} 1.0 1.0 0.0 1.0 1.0", host.at(50), "and on")
            same(false, host.back.stepAnimation(1100L), "for the half that is left")
        }
    }

    private fun atOnce() {
        val host = Host()
        same(false, host.change("cut"), "`none` opens at once")
        host.back.onStarted(host.scene, ExactPredictiveBack.EDGE_LEFT, 300f, false, false)
        same(false, host.back.isActive, "`none` has no preview")
        same(true, host.back.onInvoked() > 0L, "and Back still goes back")
        same(false, host.change("cut", closes = true), "`none` closes at once")
        for (page in listOf("fade", "rise")) {
            val calm = Host()
            same(false, calm.change(page, still = true), "$page opens at once with less motion")
            same(false, calm.change(page, closes = true, still = true), "$page closes at once with less motion")
        }
    }

    /** A page with one block plays it, and changes at once the other way. */
    private fun oneSide() {
        val enters = Host()
        enters.change("enter")
        same("0.0 0.0 1.0 1.0 0.0 0.5 1.0", enters.at(100), "it comes in")
        enters.rest()
        enters.back.onStarted(enters.scene, ExactPredictiveBack.EDGE_LEFT, 300f, false, false)
        same(false, enters.back.isActive, "nothing follows the finger")
        enters.back.resetImmediate(clearGestureFence = true)
        same(false, enters.change("enter", closes = true), "it goes at once")
        val leaves = Host()
        same(false, leaves.change("leave"), "a fullscreen page is there at once")
        leaves.press("leave")
        same("0.0 0.0 1.0 1.0 0.0 0.5 1.0", leaves.look(), "it goes with the finger")
        leaves.back.resetImmediate(clearGestureFence = true)
        same(true, leaves.change("leave", closes = true), "it goes away")
        same("0.0 0.0 1.0 1.0 0.0 0.5 0.5", leaves.at(50), "as its block says")
    }

    /** A page without blocks moves as the platform moves it. */
    private fun platform() {
        val host = Host()
        for (closes in listOf(false, true)) {
            host.change("plain", closes)
            val frame = host.back.currentFrame(WIDTH, HEIGHT, DENSITY)!!
            same(true, frame.slides && !frame.over, "a page without blocks slides, closes=$closes")
            host.rest()
        }
    }

    /** A field is a view of its own, so the page with it stays in place and only fades. */
    private fun fields() {
        val host = Host()
        host.change("note")
        same(true, host.back.slidesOver, "the old page goes over the field")
        same("0.0 0.0 1.0 1.0 0.0 1.0 0.0", host.at(0), "the old page covers the new one")
        same("0.0 0.0 1.0 1.0 0.0 0.75 0.25", host.at(50), "and fades as the new one would come in")
        host.rest()
        host.press("note")
        same(true, host.back.currentFrame(WIDTH, HEIGHT, DENSITY)!!.outgoingScale < 1f, "the platform's preview moves the field too")
        host.back.resetImmediate(clearGestureFence = true)
        host.change("note", closes = true)
        same("0.0 0.0 1.0 1.0 0.0 0.5 0.5", host.at(50), "the picture of the page fades")
    }
}

package exact.android

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Pages slide when they open and close without a finger, on changes that the engine sent. */
object PageSlideTest {
    private const val DENSITY = 2f
    private const val WIDTH = 390f * DENSITY
    private const val HEIGHT = 796f * DENSITY
    private const val WAY = 30f * DENSITY

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    /** `alter` makes each scene differ from what the engine sent. */
    private class Host(val alter: (SceneState) -> Unit = {}) {
        val scene = SceneState()
        val back = PredictiveBackController()
        var left: SceneNode? = null

        init {
            scene.beforeRemovals = { left = back.leavingPage(scene, it, DENSITY)?.also { page -> same(true, page.children.isNotEmpty(), "still whole") } }
        }

        fun change(delta: ByteArray, now: Long, still: Boolean = false): Boolean {
            left = null
            scene.applyDelta(delta)
            alter(scene)
            back.onSceneUpdated(scene, false, now)
            return back.onPagesChanged(scene, still, DENSITY, WIDTH, HEIGHT, now)
        }

        val moves get() = if (!back.sliding) "cut" else if (back.slidesOver) "over" else if (back.outgoingNodeId == 0) "close" else "open"
        fun frame() = back.currentFrame(WIDTH, HEIGHT, DENSITY)!!
        fun top() = scene.entries.single { it.selected && scene.nodes[it.nodeId]?.isCovered == false }.nodeId
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val buf = ByteBuffer.wrap(File(args.single()).readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        fun field() = ByteArray(buf.int).also { buf.get(it) }
        val steps = ArrayList<Triple<String, String, ByteArray>>()
        while (buf.hasRemaining()) steps.add(Triple(field().decodeToString(), field().decodeToString(), field()))

        // Every step ends the motion of the one before, and plays its own from the start.
        val quick = Host()
        val calm = Host()
        for ((i, step) in steps.withIndex()) {
            val (name, sent, delta) = step
            val now = 1000L + i * 50
            // The page is in place when it refuses Back.
            if (sent == "refused") quick.back.stepAnimation(now + PAGE_SLIDE_MS)
            val moves = if (sent == "refused") "cut" else sent
            // An earlier tap on Back has no swipe behind it, and its change arrives before it settles.
            if (name == "back" && i % 2 == 1) quick.back.onInvoked()
            same(moves != "cut", quick.change(delta, now), "$i $name moves")
            same(moves, quick.moves, "$i $name")
            same(false, calm.change(delta, now, still = true), "$i $name moves with less motion")
            if (moves == "cut") continue
            same(moves == "close" || name == "back", quick.left != null, "$i $name keeps the page that leaves")
            if (moves == "over") checkOver(quick, now, closing = name == "back") else check(quick, now, closing = moves == "close")
            if (moves != "over") quick.back.stepAnimation(now + 40)
        }

        // A page that left while nothing could move does not slide later.
        val late = Host()
        steps.take(3).forEach { late.change(it.third, 1000L) }
        late.change(steps[3].third, 2000L, still = true)
        same(false, late.back.onPagesChanged(late.scene, false, DENSITY, WIDTH, HEIGHT, 2010L), "a late slide")

        // A page that is already under a finger, and one that waits for a key to come up, stay as they are.
        for (edge in listOf(ExactPredictiveBack.EDGE_LEFT, android.window.BackEvent.EDGE_NONE)) {
            val held = Host()
            steps.take(3).forEach { held.change(it.third, 1000L) }
            held.back.onStarted(held.scene, edge, 0f, false, false)
            same(false, held.back.sliding, "a slide under the finger")
            held.back.onProgressed(0.5f, edge, 0f)
            same(true, held.back.onInvoked() > 0L, "Back commits")
            val swiped = edge == ExactPredictiveBack.EDGE_LEFT
            same(!swiped, held.change(steps[3].third, 2000L), "the page slides after a key")
            same(!swiped, held.left != null, "the picture after a key")
        }

        // In a page that reads from right to left everything goes the other way.
        val leftward = Host { scene -> scene.nodes.values.forEach { it.flags = it.flags or FLAG_LAYOUT_RTL } }
        for ((i, way) in listOf(0f, -WAY, -WAY, WAY).withIndex()) {
            leftward.change(steps[i].third, 1000L * i)
            if (i == 0) continue
            val frame = leftward.frame()
            same(way, if (i == 3) frame.incomingTxPx else frame.outgoingTxPx, "${steps[i].first} from right to left")
        }

        /** The page on top, or the one beneath it. */
        fun page(scene: SceneState, upper: Boolean) =
            scene.entries.filter { it.selected }.sortedByDescending { it.order }.getOrNull(if (upper) 0 else 1)

        // Neither a sheet, a modal or a column nor the page beneath one slides.
        val presented = listOf<(SceneEntry) -> SceneEntry>(
            { it.copy(presentation = 1) }, { it.copy(modalGroup = 1) }, { it.copy(colW = 200f) },
        )
        for ((i, present) in presented.withIndex()) for (upper in listOf(true, false)) {
            val host = Host { scene ->
                page(scene, upper)?.let { page ->
                    scene.entries[scene.entries.indexOf(page)] = present(page)
                    scene.entryByNode[page.nodeId] = present(page)
                }
            }
            for ((name, _, delta) in steps.take(4)) {
                host.change(delta, 1000L)
                same("cut", host.moves, "$name with presentation $i on the ${if (upper) "upper" else "lower"} page")
            }
        }

        // The picture of the old page has no surface, so it cannot go over a page that gets its first view in the same change.
        var views = false
        val gains = Host { scene -> if (views) scene.nodes[scene.nodes[page(scene, upper = true)!!.nodeId]!!.children.first()]!!.kind = KIND_FIELD }
        steps.take(3).forEach { gains.change(it.third, 1000L) }
        views = true
        gains.change(steps[3].third, 1000L)
        same("cut", gains.moves, "closes onto a page that gets a field")

        // With a view of its own on either page only the old one moves. A view that comes on the way ends the slide.
        for (kind in listOf(KIND_FIELD, KIND_VIDEO, KIND_FRAME, KIND_NATIVE_VIEW)) for (upper in listOf(true, false)) {
            val put = { scene: SceneState ->
                // The page is alone at the start.
                if (page(scene, upper = false) != null) scene.nodes[scene.nodes[page(scene, upper)!!.nodeId]!!.children.first()]!!.kind = kind
            }
            val where = "kind $kind on the ${if (upper) "upper" else "lower"} page"
            val first = Host(put)
            steps.take(2).forEach { first.change(it.third, 1000L) }
            same("over", first.moves, where)
            steps.slice(2..3).forEach { first.change(it.third, 1000L) }
            same("over", first.moves, "back from $where")

            val late = Host()
            steps.take(2).forEach { late.change(it.third, 1000L) }
            same("open", late.moves, "before $where")
            put(late.scene)
            late.back.onSceneUpdated(late.scene, false, 1010L)
            same(false, late.back.isActive, "opens on after $where")
            if (!upper) continue
            val closing = Host()
            steps.take(4).forEach { closing.change(it.third, 1000L) }
            same("close", closing.moves, "before $where")
            put(closing.scene)
            closing.back.onSceneUpdated(closing.scene, false, 1010L)
            same(false, closing.back.isActive, "closes on after $where")
        }
        println("PageSlideTest passed")
    }

    /** The new page is in its place, and the old one goes over it as it goes before any other page. */
    private fun checkOver(host: Host, start: Long, closing: Boolean) {
        same(host.top(), host.back.incomingNodeId, "the page in place")
        same(if (closing) 0 else beneath(host), host.back.coveredNodeId, "the page to take a picture of")
        val way = if (closing) WAY else -WAY
        var last = host.frame()
        same(listOf(0f, 1f, 0f), listOf(last.outgoingTxPx + 0f, last.outgoingAlpha, last.incomingAlpha), "start")
        for (ms in 20..100 step 20) {
            same(true, host.back.stepAnimation(start + ms), "$ms ms")
            // The views of the page in place change as they like.
            host.back.onSceneUpdated(host.scene, false, start + ms) { true }
            val now = host.frame()
            same(true, now.outgoingTxPx / way > last.outgoingTxPx / way && now.outgoingAlpha < last.outgoingAlpha, "$ms ms: the old page goes")
            same(listOf(0f, 1f - now.outgoingAlpha), listOf(now.incomingTxPx + 0f, now.incomingAlpha), "$ms ms: the new page rests")
            last = now
        }
        same(false, host.back.stepAnimation(start + 105), "the slide ends with the old page")
        same(false, host.back.isActive, "at rest")
    }

    /** From one page to the other: the old one fades before the new one shows, and both go the same way. */
    private fun check(host: Host, start: Long, closing: Boolean) {
        fun ExactPredictiveBack.StackFrame.pages(): List<Float> {
            val upper = listOf(outgoingTxPx, outgoingAlpha)
            val lower = listOf(incomingTxPx, incomingAlpha)
            return if (closing) upper + lower else lower + upper
        }
        val way = if (closing) -WAY else WAY
        same(true, host.back.isIncomingNode(host.scene.entries.single { it.nodeId == if (closing) host.top() else beneath(host) }.nodeId), "page beneath")
        same(listOf(0f, 1f, way, 0f), host.frame().pages().map { it + 0f }, "start")
        var last = host.frame().pages()
        for (ms in 20..280 step 20) {
            same(true, host.back.stepAnimation(start + ms), "$ms ms")
            // A change that leaves the pages in place does not disturb them.
            host.back.onSceneUpdated(host.scene, false, start + ms)
            val now = host.frame().pages()
            val (old, oldAlpha, new, newAlpha) = now
            same(true, old / way < last[0] / way && new / way < last[2] / way && new / way > 0f, "$ms ms: both pages move on")
            same(true, oldAlpha == 0f || newAlpha == 0f, "$ms ms: one page shows")
            same(true, oldAlpha <= last[1] && newAlpha >= last[3], "$ms ms: fades")
            last = now
        }
        same(true, last[3] > 0.8f, "the new page shows")
        // Go back, so that the next change interrupts the motion half way.
        same(true, host.back.stepAnimation(start), "back to the start for the next step")
    }

    private fun beneath(host: Host): Int {
        val top = host.scene.entries.single { it.nodeId == host.top() }
        return host.scene.entries.filter { it.selected && it.order < top.order }.maxBy { it.order }.nodeId
    }
}

package exact.android

import android.content.Context
import android.view.View
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** One update of `motion(transition="none")` lands what it changes. The tests' doubles play the motion library. */
object StillUpdateTest {
    private val timing = CanvasTiming(0, 1f, 0f, 0f, 0f, 0f, 0f)
    private fun double(type: String, field: String) = Class.forName(type).getField(field)
    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    /** The tail that the scene after an update carries. */
    private fun SceneState.update(still: Boolean) {
        val tail = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(0x45584D54)
        tail.flip()
        if (!still) tail.position(4)
        readStill(tail)
        same(0, tail.remaining(), "the tail is read")
    }

    private fun boxes() {
        val part = double("exact.android.LayoutNative", "part")
        val scene = SceneState()
        val (moved, beside) = List(2) { i ->
            SceneNode(i + 1).apply { width = 100f }.also {
                scene.nodes[it.id] = it
                val row = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN).putInt(0).putFloat(1f).putFloat(0f)
                    .putFloat(0f).putFloat(0f).putFloat(0f)
                row.flip()
                scene.layoutMotion.read(it, row, true)
            }
        }
        fun widen(node: SceneNode, width: Float, still: Boolean) {
            val old = node.width
            node.width = width
            scene.layoutMotion.geometry(node, node.generation, node.parentId, node.x, node.y, old, node.height)
            scene.update(still)
            scene.layoutMotion.commit(false)
        }
        part.set(null, 0.5)
        scene.layoutMotion.commit(false)
        widen(beside, 200f, still = false)
        same(150f, beside.shownWidth, "half way")
        widen(moved, 300f, still = true)
        same(300f to false, moved.shownWidth to moved.animatingLayout, "the box of the still update has landed")
        same(150f, beside.shownWidth, "the box of an earlier update moves on")
        widen(moved, 100f, still = false)
        same(200f, moved.shownWidth, "the next update plays")
        widen(moved, 400f, still = true)
        same(400f to false, moved.shownWidth to moved.animatingLayout, "a box on its way lands")
        part.set(null, 0.0)
    }

    private fun styles() {
        @Suppress("UNCHECKED_CAST")
        val calls = double("exact.android.Native", "styles").get(null) as MutableList<String>
        val scene = SceneState()
        // The compiler sees the SDK, where only a subclass has a constructor.
        val context = Class.forName("android.content.Context").getDeclaredConstructor().newInstance() as Context
        val controller = GestureController(View(context), scene, 1f, 4f, { _, _, _ -> }, { _, _ -> }, {})
        val styled = SceneNode(1)
        val held = SceneNode(2).apply {
            gestureSpec = "drag()"
            gestureStyleMask = 1 or 2
        }
        for (node in listOf(styled, held)) scene.nodes[node.id] = node
        scene.motionIds.add(1)
        scene.gestureNodeIds.add(2)
        fun update(still: Boolean, scale: Float, turn: Float, opacity: Float, tx: Float): List<String> {
            styled.motion = CanvasMotion(0, 0, 0, 0f, 0f, scale, timing, opacityTiming = timing, rotateTiming = timing, rotate = turn)
            styled.opacity = opacity
            held.gestureAuthoredTx = tx
            scene.update(still)
            calls.clear()
            controller.syncFromScene()
            return calls.toList()
        }
        val style = (1L shl 32) + 1
        update(still = false, 1f, 0f, 1f, 0f)
        // A null timing (-1) lands a value. The ordinary pass then finds each value at its target.
        val ordinary = listOf("$style 1 0 2.0", "$style 3 0 0.5", "$style 2 0 0.0")
        same(listOf("2 0 -2 40.0", "$style 1 -1 2.0", "$style 3 -1 0.5") + ordinary,
            update(still = true, 2f, 0f, 0.5f, 40f), "what the update changes lands, and the angle keeps its transition")
        same(listOf("$style 1 0 1.0", "$style 3 0 0.5", "$style 2 0 0.0"),
            update(still = false, 1f, 0f, 0.5f, 0f), "the next update plays")
        same(emptyList<String>(), update(still = true, 1f, 0f, 0.5f, 0f), "an update that changes nothing")

        // A value that has landed needs no frame.
        val frames = Class.forName("android.view.Choreographer")
        fun waiting() = frames.getMethod("hasPending").invoke(null) as Boolean
        while (waiting()) frames.getMethod("tick").invoke(null)
        update(still = true, 1f, 0f, 0.5f, 20f)
        same(false, waiting(), "a frame after a still update of an element with a gesture")
        update(still = false, 1f, 0f, 0.5f, 0f)
        same(true, waiting(), "a frame after the next update")

        // An element that was there without a transition gets one, and new values, in the still update.
        val late = SceneNode(3).apply { mountedAt = 1 }
        scene.nodes[3] = late
        scene.motionIds.add(3)
        late.motion = CanvasMotion(0, 0, 0, 0f, 0f, 2f, timing, opacityTiming = timing, rotateTiming = timing, rotate = 90f)
        late.opacity = 0.5f
        val lateStyle = (1L shl 32) + 3
        val values = listOf("1" to "2.0", "3" to "0.5", "2" to "90.0")
        same(listOf("$lateStyle 1 -1 1.0") + listOf(-1, 0).flatMap { curve -> values.map { (p, x) -> "$lateStyle $p $curve $x" } },
            update(still = true, 1f, 0f, 0.5f, 0f), "an element that gets its first transition")
    }

    private fun drawings() {
        val scene = SceneState()
        val heard = ArrayList<Boolean>()
        scene.landed = { heard += scene.still }
        for (still in listOf(true, false)) scene.update(still)
        same(listOf(true, false), heard, "a drawing hears of each update when it lands")
    }

    @JvmStatic
    fun main(args: Array<String>) {
        boxes()
        styles()
        drawings()
        println("StillUpdateTest passed")
    }
}

package exact.android.power

import android.content.ContextWrapper
import android.view.Frames
import android.view.View
import android.view.WindowManager.LayoutParams
import android.view.inspector.WindowInspector
import exact.android.AuthFenceWaker
import exact.android.Measurer
import exact.android.Native
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The engine's answers, the scenes and the frames in the order a session gives them. */
object WindowRequestsTest {
    private const val NONE = 0
    private const val COVERED = 2
    private const val SHOWN = 3

    private class Host {
        val activity = WindowRequestActivity()
        val posts = ArrayDeque<Runnable>()
        var moving = false
        val secure get() = activity.window.decorView.secure

        init {
            WindowInspector.roots.clear()
            Frames.animations.clear()
            activity.bindWindowRequests { moving }
            activity.window.attributes.token = "app"
            WindowInspector.roots += activity.window.decorView
        }

        /** Read a scene and return what applies it, as the owner posts it. */
        fun read(next: Int): Runnable {
            val after = activity.takeCapture(next, delta = true, ahead = true, posts::add)
            return Runnable { activity.applyCapture(after) }.also(posts::add)
        }

        fun idle(next: Int, ahead: Boolean = false) {
            activity.takeCapture(next, delta = false, ahead, posts::add)
        }

        fun ui() {
            while (posts.isNotEmpty()) posts.removeFirst().run()
        }

        fun scene(next: Int) {
            read(next)
            ui()
        }

        fun opens(token: Any?, flags: Int = 0): View =
            View(LayoutParams(token, flags), windowToken = Any()).also(WindowInspector.roots::add)
    }

    private fun aRequestComesBeforeItsSceneAndEndsAfterAFrame() = with(Host()) {
        scene(NONE)
        check(!secure)
        read(SHOWN)
        check(posts.size == 2) { "the request and its scene" }
        posts.removeFirst().run()
        check(secure) { "the scene could draw before the window was secure" }
        ui()
        Frames.run()
        check(secure)
        read(NONE)
        check(posts.size == 1) { "a request ended ahead of the scene that drops the element" }
        ui()
        check(secure) { "the last frame still shows the element" }
        Frames.run()
        check(!secure)
        idle(NONE)
        check(posts.isEmpty()) { "an idle read reached the UI thread" }
    }

    private fun aChangeWithoutASceneCountsOnceNoSceneIsOnItsWay() = with(Host()) {
        scene(SHOWN)
        idle(NONE, ahead = true)
        ui()
        Frames.run()
        check(secure) { "the window still shows the scene before" }
        idle(NONE)
        ui()
        Frames.run()
        check(!secure)
        idle(SHOWN, ahead = true)
        ui()
        check(secure)
    }

    private fun aPageThatStillMovesStaysPrivate() = with(Host()) {
        scene(SHOWN)
        scene(COVERED)
        moving = true
        repeat(3) { Frames.run() }
        check(secure) { "the page that slides away" }
        moving = false
        Frames.run()
        check(!secure)
        // A finger brings the page back into view and lets go.
        moving = true
        activity.revealCapture()
        check(secure) { "a back gesture shows the page under this one" }
        Frames.run()
        moving = false
        Frames.run()
        check(!secure)
        scene(NONE)
        activity.revealCapture()
        check(!secure) { "no page asks" }
    }

    private fun aNewRequestOutlivesTheEndOfTheOneBefore() = with(Host()) {
        scene(SHOWN)
        scene(NONE)
        Frames.run(draws = false)
        check(secure) { "the window has yet to draw without the element" }
        scene(SHOWN)
        repeat(2) { Frames.run() }
        check(secure)
        scene(NONE)
        Frames.run(draws = false)
        moving = true
        activity.applyCapture(COVERED)
        activity.revealCapture()
        Frames.run()
        check(secure) { "a back gesture that began before that frame" }
        moving = false
        Frames.run()
        check(!secure)
    }

    private fun dialogsAndMenusFollowTheirActivity() = with(Host()) {
        val dialog = opens("app")
        val menu = opens(dialog.windowToken)
        val other = opens("another activity")
        val kept = opens("app", LayoutParams.FLAG_SECURE)
        scene(SHOWN)
        check(dialog.secure && menu.secure && !other.secure)
        val late = opens("app")
        ContextWrapper(ContextWrapper(activity)).secureNewWindow()
        check(late.secure) { "a dialog that opens over a private element" }
        val closed = opens("app")
        ContextWrapper(activity).secureNewWindow()
        WindowInspector.roots -= closed
        scene(NONE)
        Frames.run()
        check(!secure && !dialog.secure && !menu.secure && !late.secure)
        check(kept.secure) { "a flag that a native view set" }
        check(closed.secure) { "a closed dialog can still fade out" }
        val plain = opens("app")
        ContextWrapper(activity).secureNewWindow()
        check(!plain.secure)
        scene(SHOWN)
        scene(NONE)
        Frames.run(draws = false)
        val next = opens("app")
        ContextWrapper(activity).secureNewWindow()
        check(secure && !next.secure) { "only the page's window still has a private frame" }
        ContextWrapper(android.content.Context()).secureNewWindow()
    }

    private fun aWindowCanCloseBeforeItsFlagGoes() = with(Host()) {
        val dialog = opens("app")
        scene(SHOWN)
        scene(NONE)
        Frames.posts += { WindowInspector.roots -= dialog }
        Frames.run()
        check(!secure)
        check(dialog.secure) { "a closed window was updated" }
    }

    private fun aRequestSetsTheWindowsOwnBrightness() {
        for (own in listOf(LayoutParams.BRIGHTNESS_OVERRIDE_NONE, 0.4f)) with(Host()) {
            activity.window.attributes.screenBrightness = own
            for (level in listOf(-1f, 0f, 0f, 1f, -1f, -1f, 0.5f)) {
                activity.takeBrightness(level, posts::add)
                ui()
            }
            check(activity.window.levels == listOf(0f, 1f, own, 0.5f)) { "${activity.window.levels}" }
        }
    }

    /** Press the buttons of a compiled app and read the engine's answers, as the drain does. */
    private fun theEngineAnswersThroughJni(plan: ByteArray, nodes: Map<String, Pair<Int, Int>>) = with(Host()) {
        val waker = object : AuthFenceWaker {
            override fun onAuthFenceWake() {}
        }
        val app = Native.appCreate(plan)
        val session = Native.createInApp(
            app, 1, true, false, "/", null, null, 390f, 844f, 16f, 0f, 0f, 0f, 0f, true, Measurer, waker,
        )
        var revision = 0L
        fun drain(applies: Boolean = true) {
            val delta = Native.takeDelta(session)
            val after = activity.takeWindowRequests(session, delta != null, posts::add)
            if (delta != null && applies) posts += Runnable { activity.applyCapture(after) }
            ui()
            val header = ByteBuffer.wrap(delta ?: return).order(ByteOrder.LITTLE_ENDIAN)
            val (seen, generation) = header.long to header.int
            val flight = Native.inFlightSeq(session)
            if (applies) {
                check(Native.acknowledgeDelta(session, flight, seen, generation))
                revision = seen
            } else {
                check(Native.refuseDelta(session, flight, seen, generation))
            }
        }
        fun press(name: String, applies: Boolean = true) {
            val (id, generation) = nodes.getValue(name)
            check(Native.press(session, revision, id, generation, 10)) { name }
            drain(applies)
        }
        fun expect(capture: Int, brightness: Float, secure: Boolean, why: String) {
            Frames.run()
            val found = listOf(WindowNative.capture(session), WindowNative.brightness(session), this.secure)
            check(found == listOf(capture, brightness, secure)) { "$why: $found" }
            check(activity.window.attributes.screenBrightness == brightness) { why }
        }
        drain()
        expect(NONE, -1f, false, "no element")
        press("flip")
        expect(SHOWN, 0.25f, true, "a displayed element")
        press("fold")
        expect(COVERED, -1f, false, "a hidden element")
        press("fold")
        press("flip", applies = false)
        expect(NONE, -1f, true, "the refused scene leaves the element on the screen")
        drain()
        expect(NONE, -1f, false, "the scene after a refused end")
        press("flip", applies = false)
        expect(SHOWN, 0.25f, true, "the request precedes its scene")
        press("flip")
        expect(NONE, -1f, false, "a request that ended before its scene was applied")
        Native.destroy(session)
        Native.appDestroy(app)
    }

    @JvmStatic fun main(args: Array<String>) {
        aRequestSetsTheWindowsOwnBrightness()
        aRequestComesBeforeItsSceneAndEndsAfterAFrame()
        aChangeWithoutASceneCountsOnceNoSceneIsOnItsWay()
        aPageThatStillMovesStaysPrivate()
        aNewRequestOutlivesTheEndOfTheOneBefore()
        dialogsAndMenusFollowTheirActivity()
        aWindowCanCloseBeforeItsFlagGoes()
        System.load(args[0])
        val nodes = args.drop(2).associate { node ->
            val (name, id, generation) = node.split(":")
            name to (id.toInt() to generation.toInt())
        }
        theEngineAnswersThroughJni(File(args[1]).readBytes(), nodes)
    }
}

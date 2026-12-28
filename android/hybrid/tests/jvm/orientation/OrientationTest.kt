package exact.android

import android.app.Activity
import android.content.pm.ActivityInfo.*
import android.os.Build
import android.os.Bundle
import android.view.Display
import exact.android.orientation.OrientationActivity
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The words, the pages and the display drive the packaged activity through the engine. */
object OrientationTest {
    private lateinit var plan: ByteArray
    private lateinit var nodes: Map<String, Pair<Int, Int>>

    private class Host : OrientationActivity() {
        public override fun onCreate(savedInstanceState: Bundle?) = super.onCreate(savedInstanceState)
        public override fun onStart() = super.onStart()
        public override fun onStop() = super.onStop()
    }

    private class Window(declared: Int, val screen: Display, retained: Int = declared, url: String = "/") {
        private val waker = object : AuthFenceWaker {
            override fun onAuthFenceWake() {}
        }
        private val app = Native.appCreate(plan)
        private val session = Native.createInApp(
            app, 1, true, false, url, null, null, 390f, 844f, 16f, 0f, 0f, 0f, 0f, true, Measurer, waker,
        )
        private var revision = 0L
        val host = Host()

        init {
            host.screen = screen
            host.packageManager = Activity.Packages(Activity.Launch(declared))
            host.requestedOrientation = retained
            host.written.clear()
            host.onCreate(null)
            host.bindOrientation(::drain)
            host.onStart()
            drain()
        }

        fun drain() {
            Native.takeDelta(session)?.let {
                val delta = ByteBuffer.wrap(it).order(ByteOrder.LITTLE_ENDIAN)
                revision = delta.long
                check(Native.acknowledgeDelta(session, Native.inFlightSeq(session), revision, delta.int))
            }
            host.exchangeOrientation(session)
        }

        fun press(name: String) {
            val (id, generation) = nodes.getValue(name)
            check(Native.press(session, revision, id, generation, 10)) { name }
            drain()
        }

        fun turn(rotation: Int) {
            screen.rotation = rotation
            host.displayManager.listeners.toList().forEach { it.onDisplayChanged(0) }
        }

        fun expect(request: Int, why: String) =
            check(host.requestedOrientation == request) { "$why: ${host.requestedOrientation}, not $request" }

        fun close() {
            Native.destroy(session)
            Native.appDestroy(app)
        }
    }

    private fun phone() = Display(1080, 2400)
    private fun tablet() = Display(2560, 1600)

    private fun with(window: Window, body: Window.() -> Unit) = try {
        window.body()
    } finally {
        window.close()
    }

    private fun words() {
        val requests = mapOf(
            "portrait" to SCREEN_ORIENTATION_SENSOR_PORTRAIT,
            "landscape" to SCREEN_ORIENTATION_SENSOR_LANDSCAPE,
            "portrait-primary" to SCREEN_ORIENTATION_PORTRAIT,
            "portrait-secondary" to SCREEN_ORIENTATION_REVERSE_PORTRAIT,
            "landscape-primary" to SCREEN_ORIENTATION_LANDSCAPE,
            "landscape-secondary" to SCREEN_ORIENTATION_REVERSE_LANDSCAPE,
        )
        for (declared in listOf(SCREEN_ORIENTATION_UNSPECIFIED, SCREEN_ORIENTATION_FULL_USER)) {
            with(Window(declared, phone())) {
                check(host.written.isEmpty()) { "a window with no request wrote ${host.written}" }
                for ((word, request) in requests + mapOf("natural" to SCREEN_ORIENTATION_PORTRAIT)) {
                    press(word)
                    expect(request, word)
                    val posts = host.posts
                    drain()
                    check(host.posts == posts) { "an idle read reached the UI thread for $word" }
                    press(if (word.startsWith("portrait")) "any" else "none")
                    expect(declared, "after $word")
                }
            }
        }
        with(Window(SCREEN_ORIENTATION_UNSPECIFIED, tablet())) {
            press("natural")
            expect(SCREEN_ORIENTATION_LANDSCAPE, "natural on a tablet")
        }
    }

    private fun current() {
        val held = mapOf(
            phone() to listOf(
                SCREEN_ORIENTATION_PORTRAIT, SCREEN_ORIENTATION_LANDSCAPE,
                SCREEN_ORIENTATION_REVERSE_PORTRAIT, SCREEN_ORIENTATION_REVERSE_LANDSCAPE,
            ),
            tablet() to listOf(
                SCREEN_ORIENTATION_LANDSCAPE, SCREEN_ORIENTATION_REVERSE_PORTRAIT,
                SCREEN_ORIENTATION_REVERSE_LANDSCAPE, SCREEN_ORIENTATION_PORTRAIT,
            ),
        )
        for ((screen, requests) in held) {
            with(Window(SCREEN_ORIENTATION_UNSPECIFIED, screen)) {
                requests.forEachIndexed { rotation, request ->
                    turn(rotation)
                    press("current")
                    expect(request, "current at $rotation")
                    turn((rotation + 2) % 4)
                    expect(request, "current after a half turn")
                    press("none")
                }
            }
        }
        // The display still shows the last app's direction. Hold the first allowed one.
        with(Window(SCREEN_ORIENTATION_SENSOR_LANDSCAPE, phone())) {
            press("current")
            check(host.written.isEmpty())
            turn(3)
            expect(SCREEN_ORIENTATION_REVERSE_LANDSCAPE, "current after the launch turn")
        }
    }

    private fun bounds() {
        with(Window(SCREEN_ORIENTATION_SENSOR_LANDSCAPE, phone())) {
            press("portrait")
            check(host.written.isEmpty()) { "a request outside the manifest wrote ${host.written}" }
            press("landscape-secondary")
            expect(SCREEN_ORIENTATION_REVERSE_LANDSCAPE, "one of the manifest's two directions")
            press("none")
            expect(SCREEN_ORIENTATION_SENSOR_LANDSCAPE, "the manifest's request")
        }
        with(Window(SCREEN_ORIENTATION_NOSENSOR, tablet())) {
            expect(SCREEN_ORIENTATION_LANDSCAPE, "a natural manifest")
            press("portrait")
            expect(SCREEN_ORIENTATION_LANDSCAPE, "a natural manifest allows one direction")
            screen.mode = Display.Mode(1080, 2400)
            turn(0)
            expect(SCREEN_ORIENTATION_PORTRAIT, "a natural manifest on a fold's other display")
        }
    }

    private fun lifecycle() {
        // Android keeps the last request across a relaunch. The page that made it does not write it again.
        with(Window(SCREEN_ORIENTATION_UNSPECIFIED, phone(), SCREEN_ORIENTATION_SENSOR_LANDSCAPE)) {
            expect(SCREEN_ORIENTATION_UNSPECIFIED, "a relaunch without a request")
        }
        val film = Window(SCREEN_ORIENTATION_UNSPECIFIED, phone(), SCREEN_ORIENTATION_SENSOR_LANDSCAPE, "/film")
        with(film) {
            expect(SCREEN_ORIENTATION_SENSOR_LANDSCAPE, "a relaunch with the same request")
            check(host.written.isEmpty())
            press("back")
            expect(SCREEN_ORIENTATION_UNSPECIFIED, "leaving the page")
        }
        with(Window(SCREEN_ORIENTATION_UNSPECIFIED, phone())) {
            host.onStop()
            check(host.displayManager.listeners.isEmpty())
            screen.rotation = 1
            host.onStart()
            check(host.displayManager.listeners.size == 1)
            press("current")
            expect(SCREEN_ORIENTATION_LANDSCAPE, "a turn while the window was stopped")
        }
    }

    @JvmStatic fun main(args: Array<String>) {
        System.load(args[0])
        plan = File(args[1]).readBytes()
        nodes = args.drop(2).associate { arg ->
            val (name, id, generation) = arg.split(':')
            name to (id.toInt() to generation.toInt())
        }
        for (sdk in listOf(29, 36)) {
            Build.VERSION.SDK_INT = sdk
            words()
            current()
            bounds()
            lifecycle()
        }
    }
}

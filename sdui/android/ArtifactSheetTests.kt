package dev.exact.sdui

import android.app.Activity
import android.app.Instrumentation
import android.content.Intent
import android.os.Bundle
import android.os.SystemClock
import android.util.Log
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.EditorInfo
import android.webkit.WebView
import com.google.android.material.bottomsheet.BottomSheetDialog
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.ServerSocket
import java.net.SocketException
import java.util.Collections
import java.util.concurrent.CompletableFuture
import java.util.concurrent.FutureTask
import kotlin.concurrent.thread

private val ROADS = listOf(
    "the document's call", "a child's call", "a refused child's call", "a call inside a child",
    "a call inside a srcdoc", "a call by the older name", "fetch", "beacon", "image",
)

/** One port for each road, for datagrams and connections. */
private class Server {
    private val reached = Collections.synchronizedSortedSet(java.util.TreeSet<Int>())
    val ports = ROADS.indices.map(::listen)

    /** The roads on which something has arrived. */
    val arrived get() = synchronized(reached) { reached.map(ROADS::get) }

    private fun listen(road: Int): Int {
        val loopback = InetAddress.getByName("127.0.0.1")
        while (true) {
            val stream = ServerSocket(0, 8, loopback)
            // Another process can hold the same port for datagrams.
            val datagram = try {
                DatagramSocket(stream.localPort, loopback)
            } catch (taken: SocketException) {
                stream.close()
                continue
            }
            thread { stream.accept(); reached += road }
            thread { datagram.receive(DatagramPacket(ByteArray(64), 64)); reached += road }
            return stream.localPort
        }
    }
}

/** `emit` posts an event with this name. */
private const val SENDER = """
  const say = text => self.exactArtifactBridge?.postMessage(text);
  const emit = action => say(JSON.stringify({ action, payload: {} }));
"""

private fun json(action: String) = """{"action":"$action","payload":{}}"""

private fun document(ports: List<Int>) = """
  <meta http-equiv="Content-Security-Policy" content="frame-src 'none'">
  <body style="height: 100vh; margin: 0"><script>
    $SENDER
    const ports = $ports;
    function call(port, view) {
      const server = { urls: "stun:127.0.0.1:" + port };
      const peer = new view.RTCPeerConnection({ iceServers: [server] });
      (self.peers ??= []).push(peer);
      peer.createDataChannel("x");
      peer.setLocalDescription();
    }
    const child = attributes => {
      const frame = document.createElement("iframe");
      // A tap must reach the document.
      Object.assign(frame, { hidden: true }, attributes);
      document.body.append(frame);
      return frame.contentWindow;
    };
    const url = road => "http://127.0.0.1:" + ports[road] + "/";
    [
      () => call(ports[0], window),
      () => call(ports[1], child({})),
      () => call(ports[2], child({ src: "data:,Refused" })),
      () => child({ src: "javascript:(" + call + ")(" + ports[3] + ", self)" }),
      () => child({ srcdoc: `<script>$SENDER setInterval(emit, 20, "child"); (` +
        call + ")(" + ports[4] + ", self)<\/script>" }),
      () => call(ports[5], { RTCPeerConnection: webkitRTCPeerConnection }),
      () => fetch(url(6)).catch(() => 0),
      () => navigator.sendBeacon(url(7), "x"),
      () => { new Image().src = url(8); },
    ].forEach(road => { try { road() } catch {} });
    const form = document.createElement("form");
    form.innerHTML = "<button>ran</button>";
    form.setAttribute("onsubmit", "event.preventDefault(); for (const _ of 'ab') sendRan()");
    self.sendRan = () => emit(form.textContent);
    document.body.append(form);
    const taps = [
      () => {
        say(new ArrayBuffer(1));
        ["ran", '{"action":"ran"', '["ran",{}]', '{"action":"ran"}'].forEach(say);
        emit("unregistered");
        form.firstChild.click();
      },
      () => {
        for (let i = 0; i < 200; i += 1) say("burst");
        emit("late");
      },
      () => {
        setTimeout(emit, 5500, "old");
        return 5600;
      },
      () => emit("end"),
    ];
    // Each tap waits until the count of the one before it has ended, or as long as that one says.
    const ready = () => { document.title = "ready for " + taps.length; };
    addEventListener("click", click => {
      if (!click.isTrusted) return;
      setTimeout(ready, taps.shift()?.() ?? 1100);
    });
    emit("early");
    setTimeout(ready, 1100);
  </script>
"""

/**
 * Opens a document in the artifact sheet. It asks a server on this device in every way that it
 * knows. The same document in a plain web view reaches the server in each of them. The app hears
 * one event for each tap.
 */
class ArtifactSheetTests : Activity() {
    val instrumentation = CompletableFuture<Instrumentation>()
    private val heard = Collections.synchronizedList(ArrayList<String>())

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        ExactSduiBridge.loadLibrary()
        val closed = Server()
        val open = Server()
        val bridge = bridge("early", "child", "ran", "late", "old", "end")
        bridge.openArtifactSheet(this, "network", document(closed.ports)) { heard += it }
        thread {
            val sheet = BottomSheetDialog.opened.last()
            val ranInSheet = (4 downTo 1).all { left ->
                val ready = wait { onUi { sheet.web.title } == "ready for $left" }
                if (ready) onUi { sheet.web.tap() }
                ready
            } && wait { json("end") in heard } && json("ran") in heard
            // The same document, later and without the sheet, reaches every port.
            runOnUiThread { openPlain(document(open.ports)) }
            val reachedAll = wait { open.arrived == ROADS }
            val failure = when {
                heard.any { it != json("ran") && it != json("end") } || heard.size > 2 ->
                    "heard by the app: $heard"
                !ranInSheet -> "the document did not run"
                !reachedAll -> "only ${open.arrived}"
                closed.arrived.isNotEmpty() -> "reached by ${closed.arrived}"
                else -> null
            }
            val result = (failure ?: withoutTouch() ?: closing())
                ?.let { "ARTIFACT_SHEET_FAILED $it" } ?: "ARTIFACT_SHEET_PASSED"
            Log.i("ExactArtifactSheet", result)
            instrumentation.get().finish(RESULT_OK, Bundle())
        }
    }

    private fun bridge(vararg actions: String) =
        ExactSduiBridge(1, 1, 800f).also { actions.forEach(it::registerAction) }

    private fun <T> onUi(read: () -> T): T = FutureTask(read).also(::runOnUiThread).get()

    private fun WebView.tap() {
        val down = SystemClock.uptimeMillis()
        for ((action, time) in listOf(MotionEvent.ACTION_DOWN to down, MotionEvent.ACTION_UP to down + 50)) {
            val event = MotionEvent.obtain(down, time, action, width / 2f, height / 2f, 0)
            dispatchTouchEvent(event)
            event.recycle()
        }
    }

    /** Enter, the space bar, the on-screen keyboard and a screen reader each press a button. */
    private fun withoutTouch(): String? {
        val texts = Collections.synchronizedList(ArrayList<String>())
        val html = "<form onsubmit='event.preventDefault()'><input>" +
            "<button onclick='emit(`key`)'>Send</button></form>" +
            "<script>$SENDER document.querySelector('button').focus(); document.title = 'ready'</script>"
        onUi { bridge("key").openArtifactSheet(this, "keyboard", html) { texts += it } }
        val sheet = BottomSheetDialog.opened.last()
        if (!wait { onUi { sheet.web.title } == "ready" }) return "the button is not ready"
        val presses = listOf(
            "Enter" to { sheet.web.press(KeyEvent.KEYCODE_ENTER) },
            "Space" to { sheet.web.press(KeyEvent.KEYCODE_SPACE) },
            "The on-screen keyboard" to { sheet.web.go() },
            "A screen reader" to { sheet.web.click() },
        )
        val silent = presses.firstOrNull { (_, press) ->
            texts.clear()
            !press() || !wait { texts.isNotEmpty() }
        }
        onUi { sheet.dismiss() }
        return silent?.let { (name, _) -> "$name does not count" }
    }

    private fun WebView.press(key: Int): Boolean = onUi {
        requestFocus()
        for (action in listOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
            dispatchKeyEvent(KeyEvent(action, key))
        }
        true
    }

    /** The keyboard's Go key sends the form of the focused field. */
    private fun WebView.go(): Boolean {
        onUi { evaluateJavascript("document.querySelector('input').focus()", null) }
        return wait {
            onUi { onCreateInputConnection(EditorInfo()) }
                ?.performEditorAction(EditorInfo.IME_ACTION_GO) == true
        }
    }

    /**
     * The system hands the click to the sheet's view as it does for an accessibility service.
     * WebView drops the click unless such a service is on, so here the document sends by itself.
     */
    private fun WebView.click(): Boolean {
        onUi { evaluateJavascript("setInterval(emit, 50, 'key')", null) }
        val screenReader = instrumentation.get().uiAutomation
        return wait {
            screenReader.rootInActiveWindow?.button()
                ?.performAction(AccessibilityNodeInfo.ACTION_CLICK) == true
        }
    }

    /** WebView does not answer `findAccessibilityNodeInfosByText`. */
    private fun AccessibilityNodeInfo.button(): AccessibilityNodeInfo? =
        if (className == "android.widget.Button") this
        else (0 until childCount).firstNotNullOfOrNull { getChild(it)?.button() }

    /** One sheet opens over another, and then the app closes it. */
    private fun closing(): String? {
        val bridge = bridge("tap")
        val texts = Collections.synchronizedList(ArrayList<String>())
        // WebView drops a tap on a document that it has not painted.
        val html = """<body style="height: 100vh">Tap<script>
            $SENDER
            let taps = 0;
            addEventListener("click", () => {
              document.title = "tap " + ++taps;
              setTimeout(emit, 2000, "tap");
            });
            new PerformanceObserver(() => { document.title = "ready"; }).observe({ type: "paint" });
          </script>"""
        onUi {
            bridge.openArtifactSheet(this, "older", html) {}
            bridge.openArtifactSheet(this, "next", html) { texts += it }
        }
        val next = BottomSheetDialog.opened.last()
        if (!wait { onUi { next.web.title } == "ready" }) return "a sheet over another is empty"
        onUi { next.web.tap() }
        if (!wait { texts.isNotEmpty() }) return "a sheet over another is silent"
        onUi { next.web.tap() }
        if (!wait { onUi { next.web.title } == "tap 2" }) return "a second tap is lost"
        onUi {
            // The second event arrives in this time, but nothing can handle it before the sheet closes.
            Thread.sleep(3000)
            bridge.dismissArtifactSheet()
        }
        if (onUi { next.isShowing }) return "a closed sheet stays open"
        if (!wait { onUi { next.web.url } == null }) return "a closed sheet keeps its document"
        return if (texts.size == 1) null else "a closed sheet still speaks"
    }

    private fun openPlain(html: String) {
        val plain = WebView(this)
        plain.settings.javaScriptEnabled = true
        setContentView(plain)
        plain.loadDataWithBaseURL("https://plain.invalid/", html, "text/html", "utf-8", null)
    }

    private fun wait(done: () -> Boolean): Boolean {
        repeat(3000) { if (done()) return true else Thread.sleep(10) }
        return done()
    }
}

/** Starts the tests, which use it to click as a screen reader does. */
class SheetInstrumentation : Instrumentation() {
    override fun onCreate(arguments: Bundle?) = start()

    override fun onStart() {
        val open = Intent(targetContext, ArtifactSheetTests::class.java)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        (startActivitySync(open) as ArtifactSheetTests).instrumentation.complete(this)
    }
}

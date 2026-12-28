package dev.exact.sdui

import android.app.Activity
import android.os.Bundle
import android.util.Log
import android.webkit.WebView
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.ServerSocket
import java.net.SocketException
import java.util.Collections
import java.util.concurrent.atomic.AtomicInteger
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

private fun document(ports: List<Int>) = """
  <meta http-equiv="Content-Security-Policy" content="frame-src 'none'">
  <body><script>
    const ports = $ports;
    function call(port, view) {
      const server = { urls: "stun:127.0.0.1:" + port };
      const peer = new view.RTCPeerConnection({ iceServers: [server] });
      (self.peers ??= []).push(peer);
      peer.createDataChannel("x");
      peer.setLocalDescription();
    }
    const child = attributes => {
      const frame = Object.assign(document.createElement("iframe"), attributes);
      document.body.append(frame);
      return frame.contentWindow;
    };
    const url = road => "http://127.0.0.1:" + ports[road] + "/";
    [
      () => call(ports[0], window),
      () => call(ports[1], child({})),
      () => call(ports[2], child({ src: "data:,Refused" })),
      () => child({ src: "javascript:(" + call + ")(" + ports[3] + ", self)" }),
      () => child({ srcdoc: "<script>self.exactArtifactBridge?.postMessage('child'); (" +
        call + ")(" + ports[4] + ", self)<\/script>" }),
      () => call(ports[5], { RTCPeerConnection: webkitRTCPeerConnection }),
      () => fetch(url(6)).catch(() => 0),
      () => navigator.sendBeacon(url(7), "x"),
      () => { new Image().src = url(8); },
    ].forEach(road => { try { road() } catch {} });
    const form = document.createElement("form");
    form.innerHTML = "<button>ran</button>";
    const answer =
      "event.preventDefault(); self.exactArtifactBridge?.postMessage(this.textContent)";
    form.setAttribute("onsubmit", answer);
    document.body.append(form);
    form.firstChild.click();
    self.exactArtifactBridge?.postMessage(new ArrayBuffer(1));
    setTimeout(() => {
      for (let i = 0; i < 200; i += 1) self.exactArtifactBridge?.postMessage("burst");
      setTimeout(() => self.exactArtifactBridge?.postMessage("end"), 1100);
    }, 1100);
  </script>
"""

/**
 * Opens a document in the artifact sheet. It asks a server on this device in every way that it
 * knows. The same document in a plain web view reaches the server in each of them.
 */
class ArtifactSheetTests : Activity() {
    private val heard = Collections.synchronizedList(ArrayList<String>())

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        ExactSduiBridge.loadLibrary()
        val closed = Server()
        val open = Server()
        ExactSduiBridge(1, 1, 800f)
            .openArtifactSheet(this, "network", document(closed.ports)) { heard += it }
        thread {
            val ranInSheet = wait { "end" in heard } && "ran" in heard
            // The same document, later and without the sheet, reaches every port.
            runOnUiThread { openPlain(document(open.ports)) }
            val reachedAll = wait { open.arrived == ROADS }
            val failure = when {
                !ranInSheet -> "the document did not run"
                !reachedAll -> "only ${open.arrived}"
                heard.distinct() != listOf("ran", "burst", "end") ->
                    "heard by the app: ${heard.distinct()}"
                // A slow machine can spread the 200 texts over two seconds, or hear "ran" in theirs.
                heard.count { it == "burst" } !in 63..128 -> "heard ${heard.size} texts"
                closed.arrived.isNotEmpty() -> "reached by ${closed.arrived}"
                else -> null
            }
            val result = (failure ?: closing())?.let { "ARTIFACT_SHEET_FAILED $it" } ?: "ARTIFACT_SHEET_PASSED"
            Log.i("ExactArtifactSheet", result)
        }
    }

    /** One sheet opens over another, and then the app closes it. */
    private fun closing(): String? {
        val bridge = ExactSduiBridge(1, 1, 800f)
        val texts = AtomicInteger()
        val html = "<script>setInterval(() => exactArtifactBridge.postMessage('x'), 50)</script>"
        runOnUiThread {
            bridge.openArtifactSheet(this, "older", html) {}
            bridge.openArtifactSheet(this, "next", html) { texts.incrementAndGet() }
        }
        if (!wait { texts.get() > 20 }) return "a sheet over another is silent"
        runOnUiThread(bridge::dismissArtifactSheet)
        val silent = (1..10).any {
            val before = texts.get()
            Thread.sleep(2000)
            texts.get() == before
        }
        return if (silent) null else "a closed sheet still speaks"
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

package exact.android

import androidx.webkit.JavaScriptReplyProxy
import androidx.webkit.ProfileStore
import androidx.webkit.WebMessageCompat
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature

/** An `iframe` with storage of its own and messages from the web. */
internal object FrameTabsTest {
    private const val PAGE = "https://example.com/"
    private const val PAY = "https://pay.example.com"

    @JvmStatic
    @Suppress("UNCHECKED_CAST")
    fun mount(canvas: ExactCanvasView) {
        val scene = canvas.scene
        val root = android.widget.FrameLayout(canvas.context)
        root.addView(canvas)
        val reports = mutableListOf<Pair<Int, String>>()
        val host = ExactFrameHost(root, scene, canvas) { _, _, _, kind, value -> reports.add(kind to value) }
        fun taken() = reports.toList().also { reports.clear() }
        val node = scene.nodes.getValue(3)
        node.kind = KIND_FRAME

        fun records(write: java.nio.ByteBuffer.() -> Unit) {
            val buf = java.nio.ByteBuffer.allocate(200_000).order(java.nio.ByteOrder.LITTLE_ENDIAN)
            buf.write()
            buf.flip()
            host(buf)
            host.sync()
        }
        fun java.nio.ByteBuffer.text(value: String) { value.toByteArray().let { putInt(it.size).put(it) } }
        fun command(kind: Int, delta: Int = 0, text: String = "") = records {
            putInt(0x52575845).putInt(3).put(kind.toByte()).putInt(delta).text(text)
        }
        // Reports failures, runs scripts and has settings of a tab.
        fun show(partition: String, origins: String, opens: Boolean = false): android.webkit.WebView? {
            records {
                putInt(0x46575845).putInt(3).put((1 or 32 or 64).toByte()).text(PAGE)
                text(partition)
                text(origins)
                put(if (opens) 1 else 0)
            }
            return (root.getChildAt(0) as? android.widget.FrameLayout)?.getChildAt(0) as? android.webkit.WebView
        }

        val work = show("work", "")!!
        check(WebViewCompat.profile == "exact.work" && ProfileStore.profiles.keys == setOf("exact.work"))
        check(work.url == PAGE && WebViewCompat.listener == null)
        check(work.settings.domStorageEnabled && !work.settings.supportMultipleWindows())
        val cookies = android.webkit.CookieManager.getInstance()
        check(!cookies.hasCookies())
        host.pause(true)
        check(cookies.hasCookies())
        // Another name is another page. The page that leaves writes its cookies too.
        val home = show("home", "")!!
        check(cookies.hasCookies())
        check(home !== work && work.url == null && WebViewCompat.profile == "exact.home")

        // Only the storage of this partition goes, and the page loads again once it has gone.
        val storage = android.webkit.WebStorage.getInstance()
        // The compiler knows the classes of the platform, not these fields of the doubles.
        fun Any.field(name: String): Any? = javaClass.getField(name).get(this)
        fun Any.count(name: String) = field(name) as Int
        fun gone() = (cookies.field("removedForTest") as android.webkit.ValueCallback<Boolean>).onReceiveValue(true)
        androidx.webkit.Profile.asked = null
        command(5)
        check(androidx.webkit.Profile.asked == "exact.home" && storage.count("deletedForTest") == 1 && home.count("reloadsForTest") == 0)
        gone()
        check(cookies.hasCookies() && home.count("reloadsForTest") == 1)
        // A page that left before that does not load.
        command(5)
        val away = show("away", "")!!
        gone()
        check(home.count("reloadsForTest") == 1 && away.count("reloadsForTest") == 0)
        // A name that is none loads nothing and has no storage.
        taken()
        val nameless = show("?", "")!!
        command(5)
        check(nameless.url == null && storage.count("deletedForTest") == 2 && "exact.?" !in ProfileStore.profiles)
        check(taken().count { "\nNotSupportedError\n" in it.second && "persist:" in it.second } == 2)
        show("home", "")

        // The app opens a window of the tab, which stays where it is.
        val tab = show("home", "", opens = true)!!
        tab.loadUrl("https://example.com/inbox")
        check(tab.settings.supportMultipleWindows())
        fun ask(dialog: Boolean = false, gesture: Boolean = true): android.webkit.WebView? {
            val asked = android.os.Message().apply { obj = tab.WebViewTransport() }
            WebViewCompat.profile = null
            val opened = tab.webChromeClient!!.onCreateWindow(tab, dialog, gesture, asked)
            val window = (asked.obj as android.webkit.WebView.WebViewTransport).webView
            check(opened == (window != null))
            return window
        }
        fun go(window: android.webkit.WebView, url: String) =
            check(window.webViewClient.shouldOverrideUrlLoading(window, request(url)))
        taken()
        for ((dialog, disposition) in listOf(false to "foreground-tab", true to "new-window")) {
            val window = ask(dialog)!!
            check(WebViewCompat.profile == "exact.home" && window.settings.blockNetworkLoads)
            repeat(2) { go(window, "https://example.com/letter") }
            val lines = taken().single().second.split("\n")
            check(lines[0] == "5" && lines[2] == "https://example.com/inbox") { lines }
            check(lines[3] == "https://example.com/letter" && lines[6] == disposition && lines[7] == PAGE) { lines }
            check(window.field("destroyedForTest") == true)
        }
        check(tab.url == "https://example.com/inbox" && tab.canGoBack())
        // Neither a script without a press nor another scheme opens anything.
        check(ask(gesture = false) == null)
        val mail = ask()!!
        go(mail, "mailto:a@example.com")
        check(taken().isEmpty() && mail.field("destroyedForTest") == true)
        // A page can open an empty window and give it the address later.
        val later = ask()!!
        go(later, "about:blank")
        check(later.field("destroyedForTest") == false)
        go(later, "https://example.com/later")
        check("https://example.com/later" in taken().single().second)
        // A window that never goes anywhere leaves when the page asks for another, or with its tab.
        val idle = ask()!!
        val next = ask()!!
        check(idle.field("destroyedForTest") == true && next.field("destroyedForTest") == false)
        show("home", "")
        check(next.field("destroyedForTest") == true)

        // A WebView without a feature loads nothing, now or on command, and says why for each page asked for.
        for ((feature, partition, origins) in listOf(
            Triple(WebViewFeature.MULTI_PROFILE, "other", ""),
            Triple(WebViewFeature.WEB_MESSAGE_LISTENER, "", PAY),
            Triple(WebViewFeature.DOCUMENT_START_SCRIPT, "", PAY),
        )) {
            WebViewFeature.missing = feature
            WebViewCompat.profile = null
            val refused = show(partition, origins)!!
            command(1, text = PAGE)
            command(2)
            // Nothing is loading and no message waits.
            command(3)
            command(4, 1, "late")
            check(refused.url == null && WebViewCompat.profile == null && "exact.other" !in ProfileStore.profiles)
            val said = taken()
            check(said.size == 3 && said.all { "\nNotSupportedError\n" in it.second && feature in it.second }) { "$feature: $said" }
            WebViewFeature.missing = ""
            show("home", "")
        }

        val web = show("", "$PAY  https://b.example.com")!!
        check(WebViewCompat.profile == "exact.home" && !web.settings.domStorageEnabled)
        check(web.settings.supportMultipleWindows())
        command(5)
        check(storage.count("deletedForTest") == 2 && "needs an iframe with a partition" in taken().single().second)
        check(WebViewCompat.origins == setOf(PAY, "https://b.example.com"))
        check(WebViewCompat.scripted == WebViewCompat.origins)
        val answers = mutableListOf<String>()
        fun post(text: String?, main: Boolean = true, name: String = "page", to: WebViewCompat.WebMessageListener = WebViewCompat.listener) {
            val reply = object : JavaScriptReplyProxy() {
                override fun postMessage(text: String) { answers.add("$name $text") }
            }
            to.onPostMessage(web, WebMessageCompat(text), android.net.Uri.parse(PAY), main, reply)
        }
        // The number of the message in its id.
        fun heard(text: String): Int {
            val (kind, value) = taken().single()
            val (id, origin, source, data) = value.split("\n", limit = 4)
            check(kind == 22 && origin == PAY && source == PAGE && data == text && id.startsWith("3."))
            return id.substringAfter('.').toInt()
        }
        post("a frame in the page", main = false)
        post(null)
        post("x".repeat(MESSAGE_LENGTH + 1))
        check(taken().isEmpty())
        post("approve\n1")
        val first = heard("approve\n1")
        post("approve 2", name = "next")
        val second = heard("approve 2")
        command(4, second, "yes")
        command(4, first, "no")
        command(4, second + 1, "nobody")
        check(answers == listOf("next yes", "page no"))
        repeat(64) { post("more") }
        taken()
        command(4, first, "late")
        check(answers.size == 2)

        // A tab that left hears nothing and answers nobody, and its number is not used again.
        val old = WebViewCompat.listener
        scene.nodes.remove(node.id)
        host.sync()
        post("gone", to = old)
        scene.nodes[node.id] = node
        show("", PAY)
        command(4, second, "yes")
        check(taken().isEmpty() && answers.size == 2)
        scene.nodes.remove(node.id)
        host.sync()
    }

    private fun request(url: String) = object : android.webkit.WebResourceRequest {
        override fun getUrl() = android.net.Uri.parse(url)
        override fun isForMainFrame() = true
        override fun isRedirect() = false
        override fun hasGesture() = true
        override fun getMethod() = "GET"
        override fun getRequestHeaders() = emptyMap<String, String>()
    }
}

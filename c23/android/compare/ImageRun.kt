package exact.android

import android.os.SystemClock
import capture.PhotoData
import capture.SurfaceCapture.*
import exact.android.images.ImageStore
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean

// Only the network boundary supplies test data. The Android image store
// handles the asset, decoding, size buckets, events and cancellation.
internal class ImageRun : HttpBackend {
    private val small = PhotoData.png(40, 20)
    private val large = PhotoData.png(320, 160)
    private val owner = OwnerGate("ImageOwner")
    private val settlements = ConcurrentLinkedQueue<() -> Unit>()
    private val slow = AtomicBoolean()
    private val cancelled = AtomicBoolean()
    private val batch = AtomicBoolean()

    override fun execute(
        method: String, url: String, headers: List<Pair<String, String>>, body: ByteArray,
        maxBytes: Int, priority: Int, onDone: (HttpReply) -> Unit,
    ): HttpCallHandle {
        check(method == "GET" && url.startsWith("http://127.0.0.1:1/"))
        val route = url.substringAfterLast('/')
        when (route) {
            "slow" -> slow.set(true)
            "fail" -> onDone(HttpReply(503, emptyList(), ByteArray(0)))
            "image", "fast" -> onDone(HttpReply(200, emptyList(), if (route == "fast") small else large))
            else -> error("Unexpected request: $url")
        }
        return object : HttpCallHandle {
            override fun cancel() {
                if (route == "slow") cancelled.set(true)
            }
        }
    }

    fun ready() { batch.set(true) }

    fun bind(images: ImageStore, scene: SceneState, handle: Long) {
        val drain: (() -> Unit) -> Unit = { settled -> settlements.add(settled) }
        images.bindImageSizes(scene, owner, { handle }, drain)
        images.bindImageEvents(scene, owner, { handle }, SystemClock::uptimeMillis, drain)
    }

    fun exercise(
        handle: Long, scene: SceneState, canvas: ExactCanvasView, images: ImageStore,
        sync: (String, Boolean?) -> Unit, press: (String) -> Unit, capture: (String) -> Unit,
    ) {
        val urls = ArrayList<String>()
        fun awaitImages(phase: String) {
            val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(30)
            do {
                if (batch.getAndSet(false)) scene.takeReadyImages(images, urls)
                // Apply and acknowledge every owner revision before settling the
                // matching requests on the UI thread. Settlement can post again.
                check(owner.submitSync { true } == true)
                if (settlements.isNotEmpty()) {
                    val count = settlements.size
                    sync(phase, null)
                    repeat(count) { settlements.remove().invoke() }
                    continue
                }
                val nodes = scene.nodes.values
                val natural = nodes.single { it.testId == "intrinsic" }
                val photos = nodes.filter { it.testId.startsWith("photo-") }
                val replacing = phase == "repointed"
                fun loaded(n: SceneNode) = canvas.imageBitmap(n, n.width, n.height) != null
                if (slow.get() && cancelled.get() == replacing && photos.size == 12 &&
                    natural.width == 40f && natural.height == 20f && loaded(natural) &&
                    nodes.any { it.text == "Bundled image loaded" } &&
                    nodes.any { it.text == "Remote image: error" } &&
                    photos.all { loaded(it) == (replacing || it.testId != "photo-11") }) return
                Thread.sleep(5)
            } while (System.nanoTime() < deadline)
            error("Image timeout at $phase: " + scene.nodes.values.joinToString {
                "${it.testId} ${it.width}x${it.height} ${it.text}"
            })
        }
        sync("initial", true)
        val req = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle))).single()
        check(req.url == "http://127.0.0.1:1/rows" && req.method == "GET")
        val headers = HttpTransport.encodeHeadersFrame(listOf("content-type" to "application/json"))
        check(Native.completeHttp(handle, req.id, 200, headers, PhotoData.rows(), SystemClock.uptimeMillis()))
        sync("loaded", true)
        awaitImages("loaded")
        capture("loaded")
        press("cache")
        sync("tinted", true)
        capture("tinted")
        press("repoint")
        sync("repointed", true)
        awaitImages("repointed")
        capture("repointed")
        press("retire")
        sync("retired", true)
        check(scene.nodes.values.none { it.testId.startsWith("photo-") })
        capture("retired")
    }

    fun close(handle: Long) = owner.close { Native.destroy(handle) }
}

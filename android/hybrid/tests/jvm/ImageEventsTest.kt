package exact.android

import android.content.ContextWrapper
import android.graphics.Bitmap
import exact.android.images.IMAGE_ERROR
import exact.android.images.IMAGE_LOAD
import exact.android.images.ImageCacheKey
import exact.android.images.ImageRequest
import exact.android.images.ImageResults
import exact.android.images.ImageStore
import exact.android.images.imageDataBytes
import exact.android.images.imageDataHeader
import exact.android.images.loadSize
import java.awt.image.BufferedImage
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files
import java.util.Base64
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.Semaphore
import java.util.concurrent.TimeUnit
import javax.imageio.ImageIO

internal object ImageEventsTest {
    private fun retryDelays() {
        val failures = ImageStore.FailureHistory()
        val small = ImageCacheKey("https://example.invalid/photo", 32, 32, FIT_FILL)
        val large = small.copy(bucketH = 64)
        failures.decoded(small, loaded = false, asset = false, now = 0)
        failures.decoded(large, loaded = true, asset = false, now = 0)
        check(!failures.suppressed(large, 1))
        check(failures.suppressed(small, 4999) && !failures.suppressed(small, 5000))
        failures.decoded(small, loaded = false, asset = false, now = 5000)
        check(failures.suppressed(small, 14999) && !failures.suppressed(small, 15000))
        failures.decoded(small, loaded = true, asset = false, now = 15000)
        failures.decoded(small, loaded = false, asset = false, now = 15001)
        check(!failures.suppressed(small, 20001)) { "Recovery must reset the delay" }

        failures.transport(small.url, 503, 20001)
        check(failures.suppressed(large, 25000) && !failures.suppressed(small, 25001))
        failures.decoded(large, loaded = false, asset = false, now = 25001)
        failures.transport(small.url, 422, 25002)
        check(!failures.suppressed(large, 30002)) { "A successful fetch resets transport backoff" }
        failures.transport(small.url, 404, 30002)
        val inline = small.copy(url = "data:image/png;base64,%%%%")
        failures.decoded(inline, loaded = false, asset = true, now = 0)
        failures.pruneInline(setOf(inline.url))
        check(failures.suppressed(inline, 1_000_000))
        failures.pruneInline(emptySet())
        check(!failures.suppressed(inline, 1_000_000))
        check(failures.suppressed(large, 1_000_000))
    }

    private fun evictOldFailures() {
        val failures = ImageStore.FailureHistory()
        fun asset(i: Int) = ImageCacheKey("assets/$i.png", 32, 32, FIT_COVER)
        fun remote(i: Int) = asset(i).copy(url = "https://example.invalid/$i")
        fun fail(i: Int) {
            failures.decoded(asset(i), loaded = false, asset = true, now = 0)
            failures.transport(remote(i).url, 404, 0)
        }
        fun expect(i: Int, suppressed: Boolean) {
            check(failures.suppressed(asset(i), 1_000_000) == suppressed) { "asset $i" }
            check(failures.suppressed(remote(i), 1_000_000) == suppressed) { "source $i" }
        }
        repeat(1024, ::fail)
        expect(0, true)
        fail(1024)
        expect(1024, true)
        expect(0, true)
        expect(1, false)
        failures.clear()
        expect(1024, false)
    }

    fun run() {
        retryDelays()
        evictOldFailures()
        val root = Files.createTempDirectory("image-events").toFile()
        val context = object : ContextWrapper(null) {
            override fun getCacheDir(): File = root
            override fun getFilesDir(): File = File(root, "files")
        }
        val assets = File(root, "app_assets").apply { mkdir() }
        File(assets, "broken.png").writeText("broken")
        val color = 0xff25834c.toInt()
        val image = BufferedImage(2, 1, BufferedImage.TYPE_INT_ARGB)
        image.setRGB(0, 0, color)
        ImageIO.write(image, "png", File(assets, "good.png"))
        val replies = LinkedBlockingQueue<(HttpReply) -> Unit>()
        val transport = HttpTransport(object : HttpBackend {
            override fun execute(
                method: String,
                url: String,
                headers: List<Pair<String, String>>,
                body: ByteArray,
                maxBytes: Int,
                priority: Int,
                onDone: (HttpReply) -> Unit,
            ): HttpCallHandle {
                if (url.endsWith("offline.png")) throw java.io.IOException("offline")
                replies.add { reply ->
                    check(priority == HTTP_PRIORITY_HIGH) { "viewport image priority $priority for $url" }
                    onDone(reply)
                }
                return object : HttpCallHandle {
                    override fun cancel() {}
                }
            }
        }, false)
        val ready = LinkedBlockingQueue<Unit>()
        val store = ImageStore(context, context.assets, transport, { it }) { ready.add(Unit) }
        try {
            val scene = SceneState()
            val delivered = ArrayList<String>()
            val pending = ArrayDeque<(Boolean) -> Unit>()
            lateinit var queued: ImageRequest
            store.results = ImageResults(scene) { rev, request, settle ->
                queued = request
                val mount = request.mount
                delivered.add("$rev/${mount.id}/${mount.generation}/${request.kind.get()}")
                pending.addLast(settle)
            }
            store.observeSizes(scene) { _, _, settle -> settle(false) }
            fun show(
                vararg nodes: Pair<Int, String>,
                generation: Int = 1,
                transparentParent: Boolean = false,
                renewed: Int? = null,
                width: Float = 32f,
                height: Float = 32f,
                fit: Int = FIT_FILL,
                blurs: Map<Int, Float> = emptyMap(),
            ) {
                val buf = ByteBuffer.allocate(512 + nodes.sumOf { it.second.length }).order(ByteOrder.LITTLE_ENDIAN)
                buf.putLong(scene.revision + 1).putInt(1).put(1)
                buf.putInt(nodes.size)
                for ((id, _) in nodes) buf.putInt(id)
                buf.putInt(0) // removals
                if (renewed == null) buf.putInt(0) else buf.putInt(1).putInt(renewed)
                buf.putInt(nodes.size)
                for ((id, url) in nodes) {
                    buf.putInt(id).put((MASK_GEOM or MASK_META_STR).toByte())
                    buf.putInt(generation).put(KIND_IMAGE.toByte()).put(0).putInt(0).putInt(0)
                    buf.putFloat(0f).putFloat(0f).putFloat(width).putFloat(height).put(0)
                    val source = url.toByteArray()
                    buf.putInt(0).putInt(0).putInt(source.size).put(source).putInt(0)
                    blurs[id]?.let { buf.put(0x22).putFloat(it) }
                    buf.put(0)
                }
                repeat(4) { buf.putInt(0) } // gesture and reorder tables
                scene.applyDelta(buf.array().copyOf(buf.position()))
                for ((id, _) in nodes) scene.nodes.getValue(id).objectFit = fit
                if (transparentParent) {
                    scene.nodes[4] = SceneNode(4).apply { opacity = 0f }
                    scene.nodes.getValue(1).parentId = 4
                }
                syncSceneImageDemands(scene, store, 1f, 100f, 100f)
            }
            fun batch(): List<String> {
                check(ready.poll(5, TimeUnit.SECONDS) != null) { "no terminal image result at revision ${scene.revision}" }
                return ArrayList<String>().also(store::drainReadyUrls)
            }
            // Settling one result can post the next before its own signal, whose batch then posts nothing.
            fun drain(): List<String> {
                val urls = ArrayList<String>()
                do urls += batch() while (delivered.isEmpty())
                return urls
            }
            fun expect(expected: String, retry: Boolean = false) {
                check(delivered.singleOrNull() == expected) { "expected $expected, got $delivered" }
                delivered.clear()
                pending.removeFirst()(retry)
            }

            val missing = 1 to "assets/missing.png"
            val broken = 1 to "assets/broken.png"
            val good = 1 to "assets/good.png"
            show(missing)
            drain()
            expect("1/1/1/$IMAGE_ERROR")
            show(missing)
            store.drainReadyUrls(ArrayList())
            check(delivered.isEmpty())
            show(broken)
            drain()
            expect("3/1/1/$IMAGE_ERROR")
            show(good)
            drain()
            expect("4/1/1/$IMAGE_LOAD")
            show(1 to "https://example.invalid/offline.png")
            drain()
            expect("5/1/1/$IMAGE_ERROR")

            // Cached outcomes for the same node are queued before the next frame.
            show(missing)
            show(good)
            drain()
            expect("7/1/1/$IMAGE_LOAD")
            show(missing)
            show()
            batch()
            check(delivered.isEmpty())
            show(broken)
            show(broken, generation = 2)
            drain()
            expect("11/1/2/$IMAGE_ERROR")

            // The first handler can retire the second target before the owner settles.
            show(missing, 2 to missing.second)
            drain()
            show(missing, 2 to good.second)
            expect("12/1/1/$IMAGE_ERROR")
            drain()
            expect("13/2/1/$IMAGE_LOAD", retry = true)
            expect("13/2/1/$IMAGE_LOAD")

            // The second node keeps the shared HTTP flight alive after the first changes source.
            val remote = "https://example.invalid/shared.png"
            show(1 to remote, 2 to remote)
            val reply = checkNotNull(replies.poll(5, TimeUnit.SECONDS))
            show(good, 2 to remote)
            reply(HttpReply(404, emptyList(), null))
            drain()
            expect("15/1/1/$IMAGE_LOAD")
            expect("15/2/1/$IMAGE_ERROR")

            show(1 to "symbol:unavailable")
            drain()
            expect("16/1/1/$IMAGE_ERROR")
            show(1 to "exact-vec:0,0,24,24,1:M0,0;L1,1;Z;")
            drain()
            expect("17/1/1/$IMAGE_LOAD")

            // A covered route cannot accept the cached failure. Its sibling can still load.
            fun cover(covered: Boolean) {
                scene.revision++
                scene.nodes[3] = SceneNode(3).apply { flags = if (covered) FLAG_COVERED else 0 }
                scene.nodes.getValue(1).parentId = 3
                syncSceneImageDemands(scene, store, 1f, 100f, 100f)
            }
            show(missing, 2 to good.second)
            cover(true)
            drain()
            expect("19/2/1/$IMAGE_LOAD")
            check(delivered.isEmpty()) { "covered image posted $delivered" }
            cover(false)
            drain()
            expect("20/1/1/$IMAGE_ERROR")
            cover(true)
            cover(false)
            store.drainReadyUrls(ArrayList())
            check(delivered.isEmpty()) { "an accepted result was replayed" }

            // Both listeners share a response while the first is temporarily inert.
            val shared = "https://example.invalid/inert.png"
            show(1 to shared, 2 to shared)
            val finish = checkNotNull(replies.poll(5, TimeUnit.SECONDS))
            scene.nodes.getValue(1).inert = true
            finish(HttpReply(404, emptyList(), null))
            drain()
            expect("23/2/1/$IMAGE_ERROR")
            check(delivered.isEmpty())
            scene.nodes.getValue(1).inert = false
            scene.revision++
            syncSceneImageDemands(scene, store, 1f, 100f, 100f)
            drain()
            expect("24/1/1/$IMAGE_ERROR")

            // A publication can disable the target before the owner retries its result.
            show(good)
            drain()
            scene.nodes.getValue(1).flags = FLAG_DISABLED
            scene.revision++
            syncSceneImageDemands(scene, store, 1f, 100f, 100f)
            expect("25/1/1/$IMAGE_LOAD", retry = true)
            check(delivered.isEmpty()) { "disabled image retried $delivered" }
            show(good)
            drain()
            expect("27/1/1/$IMAGE_LOAD")

            show(missing)
            cover(true)
            batch()
            check(delivered.isEmpty())
            show(good)
            drain()
            expect("30/1/1/$IMAGE_LOAD")

            val data = File(context.filesDir, "data").apply { mkdirs() }
            val png = File(assets, "good.png")
            png.copyTo(File(data, "held.png"))
            val held = "app:/data/held.png"
            show(1 to held)
            drain()
            expect("31/1/1/$IMAGE_LOAD")
            show(1 to held, 2 to held)
            drain()
            expect("32/2/1/$IMAGE_LOAD")

            val late = 1 to "app:/data/late.png"
            show(late)
            drain()
            expect("33/1/1/$IMAGE_ERROR")
            png.copyTo(File(data, "late.png"))
            show(late, generation = 2)
            drain()
            expect("34/1/2/$IMAGE_LOAD")
            File(root, "cache").mkdirs()
            File(root, "cache/held.png").writeText("broken")
            show(1 to "app:/cache/held.png")
            drain()
            expect("35/1/1/$IMAGE_ERROR")

            // The handler can be what makes a transparent parent visible.
            png.copyTo(File(assets, "faded.png"))
            fun reveal() {
                scene.nodes.getValue(4).opacity = 1f
                scene.revision++
                syncSceneImageDemands(scene, store, 1f, 100f, 100f)
                store.drainReadyUrls(ArrayList())
                check(delivered.isEmpty()) { "revealed image re-posted $delivered" }
            }
            show(1 to "assets/faded.png", transparentParent = true)
            drain()
            expect("36/1/1/$IMAGE_LOAD")
            reveal()
            show(1 to "https://example.invalid/faded.png", transparentParent = true)
            val fail = checkNotNull(replies.poll(5, TimeUnit.SECONDS))
            fail(HttpReply(404, emptyList(), null))
            drain()
            expect("38/1/1/$IMAGE_ERROR")
            reveal()

            // Closing a dialog leaves its nodes mounted. A sibling still needs the same download.
            fun dialog(open: Boolean) {
                scene.revision++
                scene.nodes[3] = SceneNode(3).apply { flags = FLAG_DIALOG_ROOT }
                scene.nodes.getValue(1).parentId = 3
                syncSceneImageDemands(scene, store, 1f, 100f, 100f) { it == 3 && open }
            }
            val photo = "https://example.invalid/photo.png"
            show(1 to photo, 2 to photo)
            val respond = checkNotNull(replies.poll(5, TimeUnit.SECONDS))
            dialog(true)
            dialog(false)
            respond(HttpReply(200, listOf("Cache-Control" to "no-store"), png.readBytes()))
            drain()
            expect("42/2/1/$IMAGE_LOAD")
            check(delivered.isEmpty()) { "closed dialog received $delivered" }
            dialog(true)
            drain()
            expect("43/1/1/$IMAGE_LOAD")

            // Only the second A can report, behind the sibling queued during B.
            show(good)
            show(missing, 2 to missing.second)
            show(good, 2 to missing.second)
            drain()
            expect("46/2/1/$IMAGE_ERROR")
            expect("46/1/1/$IMAGE_LOAD")

            show(1 to ":exact-vec:missing")
            drain()
            expect("47/1/1/$IMAGE_ERROR")

            val bytes = png.readBytes()
            val body = Base64.getEncoder().encodeToString(bytes)
            val inline = "data:image/png;base64,$body"
            check(imageDataBytes(inline, bytes.size).contentEquals(bytes))
            check(imageDataBytes(inline, 1) == null)
            check(imageDataBytes("data:image/png;base64,AAAB", 1) == null)
            // ImageIO has no WebP reader. Check the lossless bytes passed to Android.
            val webp = "data:image/webp;base64,"
            val lossless = Base64.getDecoder().decode(
                "UklGRjoAAABXRUJQVlA4TC0AAAAvJ8AEABcgEEjaH3qN+RcQFPk/2vwHXwrUtG0ElWR7D7qbA/bmiP6HdABrfw8A",
            )
            val webpUrl = webp + Base64.getEncoder().encodeToString(lossless)
            check(imageDataHeader(webpUrl) == webp)
            check(imageDataBytes(webpUrl, IMAGE_BODY_CEILING_BYTES).contentEquals(lossless))

            val cache = ImageStore::class.java.getDeclaredField("cache").apply { isAccessible = true }
                .get(store) as android.util.LruCache<*, *>
            cache.evictAll()
            val maxSize = cache.maxSize()
            cache.resize(inline.length + 8)
            show(1 to inline)
            check(drain().single() == inline)
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            val bitmap = checkNotNull(store.getOrFetch(inline, 32, 32, FIT_FILL))
            check(bitmap.width == 2 && bitmap.height == 1 && bitmap.getPixel(0, 0) == color)
            check(store.getOrFetch(inline, 32, 32, FIT_FILL) === bitmap)
            check(cache.size() == inline.length + bitmap.allocationByteCount) { "inline charge ${cache.size()}" }

            // A larger key is held only while the scene already owns the source.
            val larger = " DATA:IMAGE/PNG;BASE64,$body "
            cache.evictAll()
            show(good)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            val neighbor = checkNotNull(store.getOrFetch(good.second, 32, 32, FIT_FILL))
            show(1 to larger)
            check(drain().single() == larger)
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            check(store.getOrFetch(larger, 32, 32, FIT_FILL)?.getPixel(0, 0) == color)
            check(store.getOrFetch(good.second, 32, 32, FIT_FILL) === neighbor) { "inline key evicted its neighbor" }
            check(cache.size() == bitmap.allocationByteCount + neighbor.allocationByteCount)
            show()
            check(cache.size() == neighbor.allocationByteCount) { "oversized key outlived its view" }
            show(1 to larger)
            check(drain().single() == larger)
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            cache.evictAll()
            check(cache.size() == 0)
            cache.resize(maxSize)

            for (format in listOf("jpeg", "gif")) {
                val encoded = ByteArrayOutputStream()
                check(ImageIO.write(BufferedImage(2, 1, BufferedImage.TYPE_INT_RGB), format, encoded))
                val url = "data:image/$format;base64," + Base64.getEncoder().encodeToString(encoded.toByteArray())
                show(1 to url)
                check(drain().single() == url)
                expect("${scene.revision}/1/1/$IMAGE_LOAD")
                check(store.getOrFetch(url, 32, 32, FIT_FILL)?.width == 2)
            }
            for (source in listOf(
                "data:image/png;base64,",
                "data:image/png;base64,%%%%",
                "data:İmage/png;base64,$body",
                "data:image/jpeg;base64,$body",
                "data:image/svg+xml;base64,$body",
            )) {
                show(1 to source)
                check(drain().isEmpty())
                expect("${scene.revision}/1/1/$IMAGE_ERROR")
            }
            // The PNG reader accepts trailing bytes. Only the store's body limit rejects this image.
            val oversized = bytes.copyOf(16 * 1024 * 1024 + 1)
            show(1 to "data:image/png;base64," + Base64.getEncoder().encodeToString(oversized))
            check(drain().isEmpty()) { "decoded more than 16 MiB" }
            expect("${scene.revision}/1/1/$IMAGE_ERROR")
            check(replies.isEmpty()) { "data URL reached HTTP" }

            val blue = 0xff0078e6.toInt()
            val orange = 0xffee700f.toInt()
            fun reply(image: BufferedImage, policy: String): HttpReply {
                val bytes = java.io.ByteArrayOutputStream()
                ImageIO.write(image, "png", bytes)
                return HttpReply(200, listOf("Cache-Control" to policy), bytes.toByteArray())
            }
            fun reply(color: Int, policy: String) =
                reply(BufferedImage(1, 1, BufferedImage.TYPE_INT_RGB).also { it.setRGB(0, 0, color) }, policy)
            fun redisplay(mode: String, policy: String, expected: Int) {
                val url = "https://example.invalid/$mode.png"
                fun current() = store.getOrFetch(url, 32, 32)?.getPixel(0, 0)
                fun next() = checkNotNull(replies.poll(5, TimeUnit.SECONDS)) { "no GET for $mode" }
                show(1 to url)
                val first = next()
                if (mode != "late") {
                    first(reply(blue, policy))
                    drain()
                    expect("${scene.revision}/1/1/$IMAGE_LOAD")
                    check(current() == blue)
                }
                show()
                show(1 to url)
                if (mode == "late") first(reply(blue, policy))
                if (expected == orange) {
                    check(current() == null) { "$mode showed old pixels before GET 2" }
                    next()(reply(orange, policy))
                }
                drain()
                expect("${scene.revision}/1/1/$IMAGE_LOAD")
                check(current() == expected && replies.isEmpty()) { "$mode reused the wrong response" }
            }
            // Removing no-store makes the first bitmap observable again on remount.
            redisplay("control", "private, max-age=600", blue)
            redisplay("late", "private, no-store", orange)
            redisplay("visible", "private, No-Store", orange)

            // An image of the app's own file that moves or comes back shows its picture at once.
            val own = "app:/data/own.png"
            fun shown() = store.getOrFetch(own, 32, 32)?.getPixel(0, 0)
            var painted = 0L
            fun paint(color: Int) {
                val image = BufferedImage(1, 1, BufferedImage.TYPE_INT_RGB).also { it.setRGB(0, 0, color) }
                val file = File(data, "own.png")
                ImageIO.write(image, "png", file)
                painted += 1_000
                check(file.setLastModified(painted))
            }
            fun loaded(id: Int) {
                drain()
                expect("${scene.revision}/$id/1/$IMAGE_LOAD")
            }
            val appImages = ImageStore::class.java.getDeclaredField("appImages").apply { isAccessible = true }.get(store)
            fun member(name: String) = appImages.javaClass.getDeclaredField(name).apply { isAccessible = true }
            // A worker asks for the time before it reads a file, so each permit lets one file be read.
            // The time is ahead, so a file just written counts as old enough to be kept (AppImages.kt).
            val reads = Semaphore(0)
            val clock = member("now").get(appImages)
            member("now").set(appImages, {
                check(reads.tryAcquire(30, TimeUnit.SECONDS)) { "no permit to read $own" }
                System.currentTimeMillis() + 2_000
            })
            fun paintedBlue() {
                show()
                paint(blue)
                reads.release()
                show(1 to own)
                loaded(1)
                check(shown() == blue)
            }
            /** [early] lets the new file load before the first frame, which is blank otherwise. */
            fun replaced(early: Boolean, interfere: () -> Unit = {}) {
                show()
                paint(orange)
                interfere()
                if (early) reads.release()
                show(1 to own)
                fun frame() = shown().also {
                    check(it == null || it == orange) { "a replaced file came back as ${Integer.toHexString(it!!)}" }
                }
                if (early) {
                    val end = System.nanoTime() + TimeUnit.SECONDS.toNanos(30)
                    while (frame() == null) {
                        check(System.nanoTime() < end) { "the replaced file did not load" }
                        Thread.sleep(1)
                    }
                } else {
                    check(frame() == null) { "the replaced file loaded without a permit" }
                    reads.release()
                }
                loaded(1)
                check(shown() == orange)
            }
            paintedBlue()
            show(2 to own)
            check(shown() == blue) { "a picture that moved was blank" }
            loaded(2)
            show()
            show(1 to own)
            check(shown() == blue) { "a picture that came back was blank" }
            loaded(1)
            replaced(early = false)
            paintedBlue()
            replaced(early = true)

            // The same check refuses the old bitmap when the store is made to keep it.
            paintedBlue()
            @Suppress("UNCHECKED_CAST")
            val decodes = member("held").get(appImages) as MutableMap<Any, Any>
            val (key, old) = decodes.entries.single { (it.key as ImageCacheKey).url == own }.toPair()
            val refusal = runCatching { replaced(early = false) { decodes[key] = old } }.exceptionOrNull()?.message
            check(refusal == "a replaced file came back as ${Integer.toHexString(blue)}") { "the old bitmap gave: $refusal" }
            loaded(1)
            check(reads.availablePermits() == 0)
            member("now").set(appImages, clock)

            // A scroll can retry the same missing file before the owner handles the first miss.
            show(1 to "app:/data/missing.png")
            drain()
            syncSceneImageDemands(scene, store, 1f, 100f, 100f)
            val retryMiss = queued.retryAfterDrain(IMAGE_ERROR, { false }) { true }
            check(!retryMiss) { "retrying the same bitmap displaced its pending error" }
            expect("${scene.revision}/1/1/$IMAGE_ERROR")

            // A file can arrive while the owner is waiting for a new image size.
            for (width in listOf(32f, 80f)) {
                val resized = 1 to "app:/data/resized-$width.png"
                show(resized)
                drain()
                val before = scene.revision
                png.copyTo(File(data, "resized-$width.png"))
                scene.nodes.getValue(1).width = width
                scene.revision++
                syncSceneImageDemands(scene, store, 1f, 100f, 100f)
                while (batch().isEmpty()) continue
                val stale = queued.retryAfterDrain(IMAGE_ERROR, { false }) { error("posted an obsolete bitmap") }
                expect("$before/1/1/$IMAGE_ERROR", retry = stale)
                var busy = false
                val retry = queued.retryAfterDrain(IMAGE_LOAD, { busy }) {
                    busy = true
                    false
                }
                expect("${scene.revision}/1/1/$IMAGE_LOAD", retry)
                busy = false
                val retryAccepted = queued.retryAfterDrain(IMAGE_LOAD, { busy }) {
                    busy = true
                    true
                }
                expect("${scene.revision}/1/1/$IMAGE_LOAD", retryAccepted)
                show(resized)
                store.drainReadyUrls(ArrayList())
                check(delivered.isEmpty()) { "resizing replayed an accepted load" }
            }

            // A failed decode belongs to one bitmap, even after another variant succeeds.
            fun outcome(kind: Int) {
                drain()
                expect("${scene.revision}/1/1/$kind")
            }
            show(1 to remote, width = 64f)
            outcome(IMAGE_ERROR)
            check(replies.isEmpty()) { "A 404 must cover every size" }

            png.copyTo(File(assets, "broken.png"), overwrite = true)
            show(broken, width = 33f)
            outcome(IMAGE_LOAD)
            show()
            show(broken)
            outcome(IMAGE_ERROR)

            // The owner may have published a new size while settling the error.
            for (retry in listOf(true, false)) {
                show()
                show(broken)
                drain()
                val revision = scene.revision
                show(broken, width = 33f)
                expect("$revision/1/1/$IMAGE_ERROR", retry)
                if (retry) expect("${scene.revision}/1/1/$IMAGE_LOAD")
                batch()
                check(delivered.isEmpty())
            }

            val resized = 1 to "https://example.invalid/resize.png"
            show(resized)
            checkNotNull(replies.poll(5, TimeUnit.SECONDS))(HttpReply(200, emptyList(), byteArrayOf(1)))
            outcome(IMAGE_ERROR)
            show()
            show(resized, fit = FIT_COVER)
            val coverReply = checkNotNull(replies.poll(5, TimeUnit.SECONDS)) { "decode failure blocked another fit" }
            coverReply(reply(blue, "no-store"))
            outcome(IMAGE_LOAD)
            show()
            show(resized)
            outcome(IMAGE_ERROR)
            check(replies.isEmpty())

            // A closed dialog can retain the mount and the same source.
            show(missing)
            drain()
            val open = scene.revision
            dialog(false)
            val hidden = queued.retryAfterDrain(IMAGE_ERROR, { false }) { error("posted to a closed dialog") }
            expect("$open/1/1/$IMAGE_ERROR", hidden)
            check(delivered.isEmpty())
            dialog(true)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_ERROR")
            show(good)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")

            // The UI batch can run between rejecting a torn delta and applying its replacement.
            show(missing)
            scene.resetOnDecodeFailure()
            store.suspendImageEvents()
            batch()
            check(delivered.isEmpty())
            show(missing)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_ERROR")
            scene.resetOnDecodeFailure()
            store.suspendImageEvents()
            show(missing)
            store.drainReadyUrls(ArrayList())
            check(delivered.isEmpty()) { "recovery replayed an accepted failure" }
            show(missing)
            store.drainReadyUrls(ArrayList())
            check(delivered.isEmpty()) { "whole snapshot replayed an accepted failure" }
            show(missing, renewed = 1)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_ERROR")

            // A thumbnail keeps a line that is one pixel wide in the file.
            val lined = BufferedImage(600, 600, BufferedImage.TYPE_INT_RGB)
            for (i in 0 until 600 * 600) lined.setRGB(i % 600, i / 600, if (i % 600 == 301) 0 else 0xffffff)
            ImageIO.write(lined, "png", File(assets, "lined.png"))
            show(1 to "assets/lined.png", width = 96f, fit = FIT_COVER)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            val cover = checkNotNull(store.getOrFetch("assets/lined.png", 96, 32, FIT_COVER))
            check(cover.width == 96 && cover.height == 96) { "${cover.width} by ${cover.height}" }
            val ink = (0 until 96).sumOf { 255 - (cover.getPixel(it, 48) and 255) }
            check(ink in 30..50) { "a black line covers 0.16 of a pixel, or 41 of 255: got $ink" }

            // One download serves a sharp picture and a blurred one.
            val halves = BufferedImage(64, 64, BufferedImage.TYPE_INT_RGB)
            for (i in 0 until 64 * 64) halves.setRGB(i % 64, i / 64, if (i % 64 < 32) 0 else 0xffffff)
            val twice = "https://example.invalid/halves.png"
            show(1 to twice, 2 to twice, width = 64f, fit = FIT_COVER, blurs = mapOf(2 to 4f))
            checkNotNull(replies.poll(5, TimeUnit.SECONDS))(reply(halves, "max-age=600"))
            for (id in 1..2) {
                if (delivered.isEmpty()) drain()
                expect("${scene.revision}/$id/1/$IMAGE_LOAD")
            }
            check(replies.isEmpty()) { "a blurred picture was fetched again" }
            val (sharp, soft) = (1..2).map { id ->
                checkNotNull(store.getOrFetch(twice, 64, 32, scene.imageFit(scene.nodes.getValue(id), 1f)))
            }
            fun row(image: Bitmap) = listOf(0, 28, 31, 32, 63).map { image.getPixel(it, 0) and 255 }
            check(row(sharp) == listOf(0, 0, 0, 255, 255)) { "sharp: ${row(sharp)}" }
            // The value 3.5 pixels before the edge is the normal distribution's at 0.875 deviations: 0.19.
            val (left, near, before, after, right) = row(soft)
            check(left == 0 && near in 46..51 && before in 112..120 && before + after in 254..256 && right == 255) {
                "blurred: ${row(soft)}"
            }
            check(soft.getPixel(0, 0) ushr 24 == 255) { "the blur left the edge of the box translucent" }

            // Another blur draws the last picture of the same source until its own is decoded.
            val node = scene.nodes.getValue(2)
            check(scene.shownImage(node, soft) === soft && scene.shownImage(node, null) === soft)
            node.imageUrl = "assets/good.png"
            check(scene.shownImage(node, null) == null)
            node.imageUrl = twice

            // The store blurs by layout units on every screen where the picture keeps its own size.
            ImageIO.write(halves, "png", File(assets, "halves.png"))
            val local = "assets/halves.png"
            for (fit in listOf(FIT_NONE, FIT_SCALE_DOWN)) {
                show()
                show(1 to local, width = 64f, height = 64f, fit = fit, blurs = mapOf(1 to 4f))
                drain()
                expect("${scene.revision}/1/1/$IMAGE_LOAD")
                scene.revision++
                syncSceneImageDemands(scene, store, 2.625f, 100f, 100f)
                // The node has had its load event, so only the decode is announced.
                check(batch().single() == local && delivered.isEmpty()) { "another density gave $delivered" }
                for (density in listOf(1f, 2.625f)) {
                    val side = (64 * density).toInt()
                    val image = checkNotNull(store.getOrFetch(local, side, side, scene.imageFit(scene.nodes.getValue(1), density)))
                    val at = row(image)
                    check(image.width == 64 && at[1] in 44..53 && at[2] in 110..122) { "fit $fit at $density: $at" }
                }
            }

            // A blurred image without a width still loads, as its file may give it one.
            show(good, width = 0f, fit = FIT_CONTAIN, blurs = mapOf(1 to 4f))
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")

            // A large box decodes no more pixels for a blurred image than for a sharp one.
            ImageIO.write(BufferedImage(2200, 2200, BufferedImage.TYPE_INT_RGB), "png", File(assets, "large.png"))
            show(1 to "assets/large.png", width = 2100f, height = 2100f, blurs = mapOf(1 to 1f))
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            val large = store.getOrFetch("assets/large.png", 2100, 2100, scene.imageFit(scene.nodes.getValue(1), 1f))
            check(large?.width == 2048 && large.height == 2048) { "${large?.width} by ${large?.height}" }

            // A load tells the size of the file, whatever the size of its bitmap.
            fun size(request: ImageRequest, expected: String) {
                val told = store.loadSize(request.key)
                check(told == expected) { "${request.key} is $told, not $expected" }
            }
            val big = queued
            size(big, "2200,2200")
            check(store.loadSize(null) == "")
            show(good)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            size(queued, "2,1")
            size(big, "")
            show()
            size(queued, "")
            // The second mount finds its bitmap in memory.
            show(good)
            drain()
            expect("${scene.revision}/1/1/$IMAGE_LOAD")
            size(queued, "2,1")

            // A result that waits for the owner keeps its size when its route is covered,
            // though a no-store bitmap is let go.
            val private = "https://example.invalid/covered.png"
            show(1 to private)
            checkNotNull(replies.poll(5, TimeUnit.SECONDS))(reply(halves, "no-store"))
            drain()
            val posted = scene.revision
            cover(true)
            size(queued, "64,64")
            expect("$posted/1/1/$IMAGE_LOAD")

            // The app replaces a file while a result waits for the owner, then shows it a second
            // time with a blur, which reads it again. Each load tells the size of its own picture.
            val swapped = "app:/data/swapped.png"
            png.copyTo(File(data, "swapped.png"))
            show(1 to swapped)
            drain()
            val first = queued
            val told = scene.revision
            File(assets, "halves.png").copyTo(File(data, "swapped.png"), overwrite = true)
            show(1 to swapped, 2 to swapped, blurs = mapOf(2 to 4f))
            while (store.getOrFetch(swapped, 32, 32, scene.imageFit(scene.nodes.getValue(2), 1f)) == null) batch()
            size(first, "2,1")
            expect("$told/1/1/$IMAGE_LOAD")
            if (delivered.isEmpty()) drain()
            size(queued, "64,64")
            expect("${scene.revision}/2/1/$IMAGE_LOAD")

            // Too little memory is a failed image. A method missing from the framework is not.
            show(1 to "assets/too-large.png")
            drain()
            expect("${scene.revision}/1/1/$IMAGE_ERROR")
            val crashes = LinkedBlockingQueue<Throwable>()
            val handler = Thread.getDefaultUncaughtExceptionHandler()
            Thread.setDefaultUncaughtExceptionHandler { _, crash -> crashes.add(crash) }
            show(1 to "assets/missing-method.png")
            check(crashes.poll(5, TimeUnit.SECONDS) is NoSuchMethodError) { "a missing method became a failed image" }
            Thread.setDefaultUncaughtExceptionHandler(handler)

            show(good)
            store.shutdown()
            batch()
            check(delivered.isEmpty() && pending.isEmpty())
        } finally {
            store.shutdown()
            transport.shutdown()
            root.deleteRecursively()
        }
    }
}

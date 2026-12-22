package exact.android

import android.content.ContextWrapper
import exact.android.images.FLAG_IMAGE_SIZE
import exact.android.images.ImageMeasurement
import exact.android.images.ImageStore
import java.awt.image.BufferedImage
import java.io.File
import java.nio.file.Files
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import javax.imageio.ImageIO

internal object ImageSizesTest {
    @JvmStatic
    fun main(args: Array<String>) {
        check(!IMAGE_EVENTS)
        val root = Files.createTempDirectory("image-sizes").toFile()
        val context = object : ContextWrapper(null) {
            override fun getCacheDir() = root
            override fun getFilesDir() = File(root, "files")
        }
        val transport = HttpTransport({ error("unexpected network request") }, false)
        val ready = LinkedBlockingQueue<Unit>()
        val store = ImageStore(context, context.assets, transport, { it }) { ready.add(Unit) }
        try {
            val file = File(root, "app_assets/logo.png")
            checkNotNull(file.parentFile).mkdirs()
            ImageIO.write(BufferedImage(600, 144, BufferedImage.TYPE_INT_RGB), "png", file)
            val scene = SceneState()
            val reports = ArrayList<ImageMeasurement>()
            val pending = ArrayDeque<(Boolean) -> Unit>()
            store.observeSizes(scene) { revision, batch, settled ->
                check(revision == scene.revision)
                reports.addAll(batch)
                pending.addLast(settled)
            }
            val logo = SceneNode(1).apply {
                kind = KIND_IMAGE
                flags = FLAG_IMAGE_SIZE
                generation = 1
                imageUrl = "assets/logo.png"
                height = 16f
            }
            scene.revision = 1
            scene.nodes[logo.id] = logo
            scene.imageNodesByUrl[logo.imageUrl] = linkedSetOf(logo.id)
            syncSceneImageDemands(scene, store, 2f, 390f, 844f)
            check(ready.poll(5, TimeUnit.SECONDS) != null) { "height-only image was never decoded" }
            val urls = ArrayList<String>()
            store.drainReadyUrls(urls)
            check(urls.single() == logo.imageUrl)
            val thumbnail = checkNotNull(store.getOrFetch(logo.imageUrl, 0, 32, logo.objectFit))
            check(thumbnail.width == 134 && thumbnail.height == 32)
            val expected = ImageMeasurement(1, 1, logo.imageUrl, 600, 144)
            check(reports.single() == expected)
            pending.removeFirst()(false)
            check(store.getOrFetch(logo.imageUrl, 134, 32, logo.objectFit) === thumbnail) {
                "the measured frame requested a second decode of the same thumbnail"
            }
            reports.clear()
            fun sync() {
                scene.revision++
                syncSceneImageDemands(scene, store, 2f, 390f, 844f)
                store.drainReadyUrls(urls)
            }
            sync()
            check(reports.isEmpty()) { "unchanged image measured twice" }
            logo.generation++
            sync()
            check(ready.poll() != null) { "cached remount did not schedule a frame" }
            check(reports.single() == expected.copy(generation = 2)) { "cached remount lost its size" }
            // The acknowledgement for one mount can arrive after a row reuses the same URL.
            logo.generation++
            sync()
            pending.removeFirst()(false)
            check(reports.last() == expected.copy(generation = 3)) { "old receipt hid a new mount" }
            pending.removeFirst()(true)
            check(reports.size == 3 && reports.last() == expected.copy(generation = 3))
            pending.removeFirst()(false)
            scene.imageNodesByUrl.clear()
            logo.imageUrl = ""
            sync()
            check(reports.last() == ImageMeasurement(1, 3, "", 0, 0))
            pending.removeFirst()(false)
            check(pending.isEmpty())

            // Fifty pending measurements share the file and the next frame. The fixed
            // sibling uses the same bitmap but must never contribute to layout.
            logo.imageUrl = "assets/logo.png"
            val ids = (1..51).toMutableSet()
            scene.imageNodesByUrl[logo.imageUrl] = ids
            for (id in 2..51) {
                scene.nodes[id] = SceneNode(id).apply {
                    kind = KIND_IMAGE
                    if (id <= 50) flags = FLAG_IMAGE_SIZE else width = 12f
                    imageUrl = logo.imageUrl
                    height = logo.height
                }
            }
            // Evict after a cache hit and after a fresh decode, before either frame drains.
            for (gen in 4..5) {
                for (id in ids) scene.nodes.getValue(id).generation = gen
                scene.revision++
                reports.clear()
                urls.clear()
                ready.clear()
                syncSceneImageDemands(scene, store, 2f, 390f, 844f)
                check(ready.poll(5, TimeUnit.SECONDS) != null)
                store.onTrimMemory(80)
                store.drainReadyUrls(urls)
                if (gen == 5) check(urls.single() == logo.imageUrl) { "missing fresh decode after eviction" }
                check(reports.sortedBy { it.id } == (1..50).map { expected.copy(id = it, generation = gen) }) {
                    "trim lost the natural dimensions for mount $gen"
                }
                check(pending.size == 1)
                pending.removeFirst()(false)
                check(pending.isEmpty())
            }
        } finally {
            store.shutdown()
            transport.shutdown()
            root.deleteRecursively()
        }
    }
}

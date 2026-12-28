package exact.android.images

import android.app.Activity
import android.widget.FrameLayout
import exact.android.ExactCanvasView
import exact.android.KIND_IMAGE
import exact.android.KIND_NATIVE_VIEW
import exact.android.NativeViewHostTest.addNode
import exact.android.SceneNode
import exact.android.SceneState
import exact.android.createNativeViewHostSlot
import exact.android.onDestroyNativeViewHost

// ImageResults only passes these on. The real store needs Android's decoder.
internal data class ImageCacheKey(val url: String)
internal class ImageDemandSpec(val url: String) : ImageTarget()
internal class ImageStore : ImageEventHost() {
    class Flight : FlightTargets() {
        var completed = false
        var cancelled = false
    }
}

/** One picture whose pixels are cached, and the mounts whose load the app has accepted. */
private class CachedImage(private val scene: SceneState) {
    val loads = ArrayList<Int>()
    private val results = ImageResults(scene) { _, request, settle ->
        loads += request.mount.generation
        settle(false)
    }
    private val store = ImageStore().also { it.results = results }

    fun suspend() = results.suspendDelivery()

    fun show(generation: Int) {
        scene.nodes[9] = SceneNode(9).also {
            it.kind = KIND_IMAGE
            it.generation = generation
            it.imageUrl = "assets/avatar.png"
        }
        val spec = ImageDemandSpec("assets/avatar.png").also { it.nodeId = 9 }
        store.beginTargets()
        store.demandTarget(spec, ImageCacheKey(spec.url))
        store.reportCached(spec, true)
        store.flushTargets()
    }
}

/** The activity holds image reports while the scene has no revision, until a whole snapshot replaces it. */
internal fun testImageLoadsAcrossAFailedNativeView() {
    fun requireLoads(expected: List<Int>, image: CachedImage, label: String) {
        if (image.loads != expected) throw AssertionError("$label: expected $expected, got ${image.loads}")
    }
    val activity = Activity()
    val scene = SceneState().apply { revision = 1L }
    val host = createNativeViewHostSlot(
        activity, "dev.exact.test", FrameLayout(activity), scene, ExactCanvasView(activity),
        onNativeEvent = { _, _, _, _, _ -> }, onHardResetSheets = {}, session = null,
    )
    val image = CachedImage(scene)
    image.show(generation = 1)
    requireLoads(listOf(1), image, "a cached picture reports its load")

    val failure = host.publishScene(
        rev = 2L,
        whole = false,
        onCanvasUpdated = {
            scene.revision = 2L
            addNode(scene, 2, kind = KIND_NATIVE_VIEW)
            scene.nativeViewIds = hashSetOf(2)
        },
        onSyncDialogs = {},
    )
    check(failure != null && scene.revision == 0L) { "a native view without a spec fails the scene: $failure" }
    image.suspend()
    val replaced = host.publishScene(
        rev = 3L,
        whole = true,
        onCanvasUpdated = {
            scene.revision = 3L
            image.show(generation = 1)
        },
        onSyncDialogs = {},
    )
    check(replaced == null) { "the whole snapshot is published: $replaced" }
    requireLoads(listOf(1), image, "the snapshot does not repeat a load that the app has accepted")
    image.show(generation = 2)
    requireLoads(listOf(1, 2), image, "a new mount of the picture reports its own load")
    host.onDestroyNativeViewHost()
}

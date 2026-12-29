package exact.android

import exact.android.images.*
import kotlin.math.ceil

internal fun ExactActivity.syncSceneImages(images: ImageStore, window: WindowSample, dialogs: ExactDialogHost?) {
    val display = resources.displayMetrics
    syncSceneImageDemands(
        scene, images, display.density,
        vpW = if (window.width > 0f) window.width else display.widthPixels / display.density,
        vpH = if (window.height > 0f) window.height else display.heightPixels / display.density,
        // Only the canvas that draws a box knows when its keyframes end.
        showsClear = { (dialogs?.sheetCanvasFor(it) ?: canvasView).gestures.showsClear(it) },
        isDialogOpen = { dialogs?.isDialogOpen(it) == true },
    )
}

/** Marks the nodes whose images became ready, and returns whether there are any. */
internal fun SceneState.takeReadyImages(images: ImageStore, urls: ArrayList<String>): Boolean {
    urls.clear()
    images.drainReadyUrls(urls)
    var anyDirty = false
    for (i in 0 until urls.size) {
        val ids = imageNodesByUrl[urls[i]] ?: continue
        for (id in ids) {
            nodeById(id)?.let { n ->
                n.cachedShader = null
                n.cachedShaderBmp = null
                if (IMAGE_FADES && n.imageUrl == urls[i]) pictureArrived(n)
            }
            markEnclosingRowDirty(id)
            anyDirty = true
        }
    }
    if (UNIFORM && anyDirty) uniform.pictureArrived()
    return anyDirty
}

/**
 * Computes live image demand specs from [SceneState], assigning HIGH priority to nodes intersecting
 * the visible viewport (plus 40 dp edge margin) and NORMAL priority to mounted lookahead rows
 * (`LLP 1240.003` D2/S3). Skips covered and closed/hidden dialog subtrees.
 */
internal fun syncSceneImageDemands(
    scene: SceneState,
    images: ImageStore,
    density: Float,
    vpW: Float,
    vpH: Float,
    showsClear: (SceneNode) -> Boolean = { false },
    isDialogOpen: (Int) -> Boolean = { false },
) {
    if (IMAGE_EVENTS && scene.revision == 0L) return
    // A scroll changes only which pictures come first.
    if (images.hasAll(scene.revision)) return
    var all = true
    if (scene.imageNodesByUrl.isEmpty()) {
        images.syncSceneNodes(emptyList(), -1L)
        return
    }
    val specs = ArrayList<ImageDemandSpec>(scene.imageNodesByUrl.size)
    for ((url, ids) in scene.imageNodesByUrl) {
        if (url.isEmpty() || (!IMAGE_EVENTS && url.startsWith("exact-vec:"))) continue
        for (id in ids) {
            val n = scene.nodeById(id) ?: continue
            if (n.isCovered) continue
            if (n.isDialogRoot && !isDialogOpen(id)) {
                all = false
                continue
            }
            val standIn = IMAGE_FADES && scene.standsIn(n, url)
            val measure = IMAGE_SIZES && !standIn && n.flags and FLAG_IMAGE_SIZE != 0 && n.kind == KIND_IMAGE
            // A run of a paragraph has no box of its own.
            val icon = if (INLINE_ATOMS) n.atomPicture(url, density) else 0
            if (!IMAGE_EVENTS && !measure && icon == 0 && (n.width <= 0f || n.height <= 0f)) continue
            var absX = if (n.isDialogRoot) 0f else n.x + (scene.columnOf(id)?.colX ?: 0f)
            var absY = if (n.isDialogRoot) 0f else n.y
            var hidden = false
            var openDialogId = if (n.isDialogRoot && isDialogOpen(id)) id else 0
            var pid = if (n.isDialogRoot) 0 else n.parentId
            var depth = 0
            while (pid != 0 && depth < MAX_SCENE_DEPTH) {
                val p = scene.nodeById(pid)
                // A load handler can reveal a parent whose opacity starts at zero.
                if (p == null || p.isCovered) {
                    hidden = true
                    break
                }
                if (!IMAGE_EVENTS && p.opacity <= 0f && !showsClear(p)) {
                    all = false
                    hidden = true
                    break
                }
                if (p.isDialogRoot) {
                    if (!isDialogOpen(pid)) {
                        all = false
                        hidden = true
                        break
                    }
                    if (p.isScrollable) {
                        absX -= p.scrollX
                        absY -= scene.shownScrollY(p)
                    }
                    openDialogId = pid
                    break
                }
                absX += p.x + (scene.columnOf(pid)?.colX ?: 0f) - if (p.isScrollable) p.scrollX else 0f
                absY += p.y - if (p.isScrollable) scene.shownScrollY(p) else 0f
                pid = p.parentId
                depth++
            }
            if (hidden) continue
            val boundW: Float
            val boundH: Float
            if (openDialogId != 0) {
                val dlg = scene.nodeById(openDialogId)
                boundW = if (dlg != null && dlg.width > 0f) minOf(dlg.width, vpW) else vpW
                boundH = if (dlg != null && dlg.height > 0f) minOf(dlg.height, vpH) else vpH
            } else {
                boundW = vpW
                boundH = vpH
            }
            val visible = absX + n.width >= -40f && absX <= boundW + 40f &&
                absY + n.height >= -40f && absY <= boundH + 40f
            val spec = ImageDemandSpec(
                url = url,
                widthPx = if (INLINE_ATOMS && icon > 0) icon else ceil((scene.keyboardMotion.imageWidth(n) ?: n.width) * density).toInt(),
                heightPx = if (INLINE_ATOMS && icon > 0) icon else ceil((scene.keyboardMotion.imageHeight(n) ?: n.height) * density).toInt(),
                fit = if (INLINE_ATOMS && icon > 0) FIT_CONTAIN else if (IMAGE_BLUR) scene.imageFit(n, density) else n.objectFit,
                priority = if (visible) HTTP_PRIORITY_HIGH else HTTP_PRIORITY_NORMAL,
            )
            // Uses of one URL are adjacent. Only measurements and events need each node.
            if (!IMAGE_EVENTS && !IMAGE_SIZES && ids.size > 1 && spec == specs.lastOrNull()) continue
            specs.add(spec)
            if (IMAGE_EVENTS && icon == 0 && !standIn) spec.captureImageNode(id)
            if (IMAGE_SIZES && measure) spec.measureId = id
        }
    }
    images.syncSceneNodes(specs, if (all) scene.revision else -1L)
}

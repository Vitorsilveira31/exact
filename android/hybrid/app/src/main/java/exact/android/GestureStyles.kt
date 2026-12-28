package exact.android

import exact.android.GestureController.Companion.LAND
import exact.android.GestureController.StyleSlot
import exact.android.GestureController.TransformState

// Style-only samples never enter the hit chain or occupy a real scene node id.
internal fun GestureController.styleKey(id: Int) = (1L shl 32) + id.toLong()

internal fun GestureController.reducedMotion() = !android.animation.ValueAnimator.areAnimatorsEnabled()

internal fun GestureController.setStyle(
    key: Long, prop: Int, timing: CanvasTiming?, now: Double,
    x: Float, y: Float = 0f, z: Float = 0f, w: Float = 0f, box: SceneNode? = null,
) {
    check(Native.gestureSetBoxStyle(handle, key, prop, x.toDouble(), y.toDouble(), z.toDouble(), w.toDouble(),
        box?.shownWidth?.toDouble() ?: 0.0, box?.shownHeight?.toDouble() ?: 0.0, timing?.curve ?: -1,
        timing?.duration?.toDouble() ?: 0.0, timing?.delay?.toDouble() ?: 0.0, timing?.p1?.toDouble() ?: 0.0,
        timing?.p2?.toDouble() ?: 0.0, timing?.p3?.toDouble() ?: 0.0, timing?.p4?.toDouble() ?: 0.0, now))
}

/**
 * Give an element with a gesture its authored value, and return whether it now plays. A property that a finger
 * holds ignores the value. The translation of [box] also has the percentages of its style.
 */
private fun GestureController.observe(id: Int, prop: Int, x: Float, y: Float, now: Double, still: Boolean, box: SceneNode? = null): Boolean {
    val z = if (box != null && prop == 0) scene.transforms.txPct(id).toDouble() else 0.0
    val w = if (box != null && prop == 0) scene.transforms.tyPct(id).toDouble() else 0.0
    val width = box?.shownWidth?.toDouble() ?: 0.0
    val height = box?.shownHeight?.toDouble() ?: 0.0
    val changed = Native.gestureObserveStyle(handle, id.toLong(), prop, x.toDouble(), y.toDouble(), z, w, width, height, now)
    if (MOTION_TRANSACTION && still && changed) {
        check(Native.gestureSetBoxStyle(handle, id.toLong(), prop, x.toDouble(), y.toDouble(), z, w, width, height,
            LAND, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, now))
        return false
    }
    return changed
}

internal fun GestureController.syncTransform(node: SceneNode, now: Double, still: Boolean = false) =
    node.observeTransform { property, x, y -> observe(node.id, property, x, y, now, still, node) }

internal fun GestureController.syncAuthored(node: SceneNode, binding: MotionBinding, now: Double, still: Boolean = false): Boolean {
    if (binding.kind != 0) {
        syncTarget(node.id, binding, now, still)
        return false
    }
    var wake = syncTransform(node, now, still)
    if (node.gestureStyleMask and 16 != 0 && observe(node.id, 4, node.gestureAuthoredHeight, 0f, now, still)) wake = true
    return wake
}

internal fun GestureController.syncTarget(id: Int, binding: MotionBinding, now: Double, still: Boolean = false) {
    val node = scene.nodes[binding.target] ?: return
    if (binding.kind == HEIGHT_HANDLE) {
        if (id in settlements) return
        observe(id, 4, node.height, 0f, now, still)
    } else if (binding.kind == PHOTO_HANDLE) {
        val m = node.motion
        observe(id, 0, m?.tx ?: 0f, m?.ty ?: 0f, now, still)
        observe(id, 1, m?.scale ?: 1f, 0f, now, still)
    }
}

internal fun GestureController.queueGeometry(id: Int, binding: MotionBinding) {
    val size = scene.keyboardMotion.settled { scene.geometry(binding) } ?: return
    if (size == delivered[id] || !pending.add(id)) return
    hostView.post {
        if (registrations[id] !== binding || !pending.remove(id)) return@post
        val node = scene.nodes[id] ?: return@post
        if (scene.motionBinding(node, canvasRoot) != binding) return@post
        val latest = scene.keyboardMotion.settled { scene.geometry(binding) } ?: return@post
        if (latest == delivered[id]) return@post
        delivered[id] = latest
        onCommit(id, binding.kind, latest.payload())
    }
}

internal fun GestureController.sampleVisuals(now: Double): Boolean {
    /** Resolve the sampled percentages, and leave out the translation that the scene applies to [node]. */
    fun TransformState.leaveAuthored(node: SceneNode) {
        tx += node.shownWidth * sampled[6].toFloat() * 0.01f - scene.transforms.dx(node)
        ty += node.shownHeight * sampled[7].toFloat() * 0.01f - scene.transforms.dy(node)
    }

    var active = false
    for ((id, sample) in transforms) {
        if (Native.gestureSampleTransform(handle, id.toLong(), now, sampled)) active = true
        sample.readSample(sampled)
        val binding = registrations[id] ?: continue
        if (binding.kind == 0) scene.nodes[id]?.let { sample.leaveAuthored(it) }
        val photo = binding.target.takeIf { binding.kind == PHOTO_HANDLE } ?: continue
        // The scene applies the authored translation of a photo to the sample.
        if (scene.transforms.hasTransform(photo)) scene.nodes[photo]?.motion?.let {
            sample.tx -= it.tx
            sample.ty -= it.ty
        }
    }
    if (styles.isEmpty()) return active
    val animate = !reducedMotion()
    var changed = false
    for ((id, slot) in styles) {
        if (!slot.pending && !slot.active && !(KEYFRAMES && slot.follows)) continue
        val node = scene.nodes[id] ?: continue
        val m = slot.style
        val key = styleKey(id)
        if (slot.pending || slot.active && !animate) {
            setStyle(key, 1, m.timing.takeIf { animate }, now, m.scale, m.scaleY)
            if (m.observesOpacity) setStyle(key, 3, m.opacityTiming.takeIf { animate }, now, slot.opacity)
            if (m.observesTranslate) setStyle(key, 0, m.translateTiming.takeIf { animate }, now, m.tx, m.ty, m.txPct, m.tyPct, node)
            if (m.observesRotate) setStyle(key, 2, m.rotateTiming.takeIf { animate }, now, m.rotate)
            // Keyframes start with the first frame that shows them.
            slot.pending = KEYFRAMES && m.keyframes != null && !showsKeyframes(hostView, node)
            if (KEYFRAMES && !slot.pending) {
                slot.follows = playKeyframes(handle, key, m.keyframes, now, !animate)
                slot.still = if (animate) null else slot.still ?: watchAnimators {
                    hostView.post { if (styles[id] === slot) syncFromScene() }
                }
            }
        }
        slot.active = Native.gestureSampleTransform(handle, key, now, sampled)
        if (slot.active && (!KEYFRAMES || m.keyframes == null || showsKeyframes(hostView, node))) active = true
        if (KEYFRAMES && m.keyframes != null) sampleFill(slot, node)
        val sample = slot.sample
        val seen = KEYFRAMES && sample.opacityOr(node.opacity) > 0f
        sample.readSample(sampled, authored = true)
        // The scene applies the authored translation and angle to the sample.
        if (m.observesTranslate) {
            sample.leaveAuthored(node)
        } else if (!scene.transforms.hasTransform(id)) {
            sample.tx = m.tx
            sample.ty = m.ty
        }
        if (m.observesRotate) sample.rotateDeg = (sample.rotateDeg - scene.transforms.angle(id)) % 360f
        sample.opacityOverride = if (m.fades && sample.opacity != node.opacity) sample.opacity else Float.NaN
        sample.opacity = 1f
        // Other motion of a box that rests at zero cannot show it.
        val shows = (slot.shows || slot.opacity > 0f || node.hasKeyframes) &&
            (slot.pending || slot.active || slot.follows || sample.opacityOr(node.opacity) > 0f)
        if (shows != slot.shows && node.opacity <= 0f) changed = true
        slot.shows = shows
        if (node.hasKeyframes && seen != sample.opacityOr(node.opacity) > 0f) {
            (hostView as? ExactCanvasView)?.onKeyframesShown()
        }
    }
    // A fade can end long before the next revision asks for images.
    if (changed && scene.imageNodesByUrl.isNotEmpty()) hostView.post {
        if (styles.isNotEmpty()) (hostView as? ExactCanvasView)?.onFadeEnded()
    }
    return active
}

internal fun GestureController.sampleFill(slot: StyleSlot, node: SceneNode) {
    val fill = keyframeFill(handle, styleKey(node.id), node.bgColor)
    if (fill == slot.fill) return
    slot.fill = fill
    node.renderDirty = true
    // A native view paints the boxes behind it itself.
    if (EXACT_NATIVE_VIEWS_ENABLED) scene.nativeViewLayoutSeq++
}

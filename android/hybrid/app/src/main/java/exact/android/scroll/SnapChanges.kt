package exact.android

import kotlin.math.abs

internal const val SNAP_CHANGES = true

private const val SCROLL_SNAP_CHANGE = 67
private const val NOTHING = "0,0,0,0"

internal fun snapChanges(scene: SceneState, report: (Int, Int, String) -> Unit) = SnapChanges(scene, report)

/** Tells a scroller's listener when it comes to rest on another element than the time before. */
internal class SnapChanges(
    private val scene: SceneState, private val report: (Int, Int, String) -> Unit,
) {
    // [elements] names the block axis's node and generation and then the inline axis's. An element keeps
    // them while the rows around it change. The listener has [heard] of a change on this scroller.
    private class Rest(val generation: Int, val elements: String, val heard: Boolean)

    private val rests = HashMap<Int, Rest>()
    private val moved = LinkedHashSet<Int>()
    val owes get() = moved.isNotEmpty()

    /** The first layout puts a scroller on an element, and so do its first rows. Neither is a change. */
    fun noteStarts() {
        rests.entries.removeAll { (id, rest) -> scene.nodes[id]?.generation != rest.generation }
        for (id in scene.snapPorts.keys) {
            val node = scene.nodes[id] ?: continue
            if (!node.reportsScrollEnd) continue
            val rest = rests[id]
            if (rest == null || id !in moved && !rest.heard && rest.elements == NOTHING) {
                rests[id] = Rest(node.generation, elements(node), heard = false)
            }
        }
    }

    fun moved(node: SceneNode) {
        if (node.id in rests) moved.add(node.id)
    }

    /** Runs before the `scrollend` of the same movement, which can be that of [only] one scroller. */
    fun rested(only: Int = 0) {
        val ids = moved.filter { (only == 0 || it == only) && it !in scene.unrested }
        moved.removeAll(ids)
        for (id in ids) {
            val node = scene.nodes[id] ?: continue
            val was = rests[id]?.takeIf { it.generation == node.generation } ?: continue
            val now = elements(node)
            val changed = now != was.elements
            rests[id] = Rest(node.generation, now, was.heard || changed)
            if (changed) report(node.id, SCROLL_SNAP_CHANGE, now)
        }
    }

    private fun elements(node: SceneNode) = "${element(node, false)},${element(node, true)}"

    private fun element(node: SceneNode, across: Boolean) =
        scene.snappedTo(node, across)?.let { "${it.id},${it.generation}" } ?: "0,0"
}

/** The element whose stop is nearest to the offset at rest. The first one along the axis wins a tie. */
internal fun SceneState.snappedTo(node: SceneNode, across: Boolean): SceneNode? {
    val port = snapPorts[node.id] ?: return null
    if (port.axes and (if (across) 1 else 2) == 0) return null
    val length = port.length(node, across)
    if (length <= 0f) return null
    val maximum = if (across) node.maxScrollX else node.maxScrollY
    val offset = when {
        across -> node.scrollX
        LIST_PLACEMENT -> placements.shownScrollY(this, node, node.scrollY)
        else -> node.scrollY
    }
    val forward = if (across && node.leftward) -1f else 1f
    var first = 0
    var start = 0f
    var distance = Float.POSITIVE_INFINITY
    for ((id, area) in snapAreas[node.id] ?: return null) {
        val stop = port.stop(area, across, length, offset)
        if (stop.isNaN()) continue
        val away = abs(stop.coerceIn(0f, maximum) - offset)
        val from = forward * ((if (across) area.x else area.y) - port.leading(across))
        if (away < distance || away == distance && (from < start || from == start && id < first)) {
            first = id
            start = from
            distance = away
        }
    }
    return if (port.mandatory || distance <= length / 3) nodes[first] else null
}

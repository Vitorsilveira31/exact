package exact.android

internal const val TILE_REORDER = true

internal fun SceneState.isTileGrid(list: Int): Boolean = reorderLists.any { it.node == list && it.tiles }

internal fun SceneState.isTile(handle: SceneNode): Boolean = isTileGrid(handle.reorderListNode)

/**
 * What scrolls under a drag in [grid]: the grid itself, or the nearest node around it that can move.
 * [root] is the node this view draws from. Nodes above it belong to another view.
 */
internal fun SceneState.tileScroller(grid: SceneNode, root: Int): SceneNode {
    var node = grid
    while (!node.isScrollable || node.maxScrollY <= 0f) {
        if (node.id == root) return grid
        node = nodes[node.parentId] ?: return grid
    }
    return node
}

/** Plain lists keep just the vertical map. A grid clears both axes together on each frame and on teardown. */
internal class ReorderOffsets(capacity: Int) : HashMap<Int, Float>(capacity) {
    private val horizontal = HashMap<Int, Float>(capacity)

    fun x(row: Int): Float = horizontal[row] ?: 0f

    fun putX(row: Int, dx: Float) {
        horizontal[row] = dx
    }

    override fun clear() {
        super.clear()
        horizontal.clear()
    }
}

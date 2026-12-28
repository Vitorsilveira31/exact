package exact.android

internal const val TEXT_GROUPS = true

private val SceneNode.participates get() =
    !isDisabled && !inert && !isPressable && !unseen && !isCovered &&
        (kind == KIND_SCROLL || (kind == KIND_TEXT || kind == KIND_BOX) && flags and FLAG_FIELD_COMPUTED == 0)

/** An explicit selection starts a separate document. Runs belong to their paragraph. */
internal fun SceneState.selectionOwner(text: SceneNode): SceneNode? {
    if (text.kind != KIND_TEXT || !text.participates || text.isSelectable) return null
    var parent = nodes[text.parentId]
    while (parent != null && parent.participates && parent.kind != KIND_TEXT) {
        if (parent.kind == KIND_BOX && parent.flags and FLAG_SELECTABLE != 0) return parent
        parent = nodes[parent.parentId]
    }
    return null
}

internal fun SceneState.visitGroup(owner: SceneNode, visit: (SceneNode) -> Unit) {
    val pending = ArrayDeque<SceneNode>()
    pending.add(owner)
    while (pending.isNotEmpty()) {
        val next = pending.removeLast()
        if (!next.participates) continue
        if (next.kind == KIND_TEXT) {
            if (!next.isSelectable) visit(next)
        } else if (next === owner || next.kind == KIND_SCROLL || next.flags and FLAG_SELECTABLE == 0) {
            val children = if (PAINT_ORDER) next.readingChildren else next.children
            for (i in children.indices.reversed()) nodes[children[i]]?.let(pending::add)
        }
    }
}

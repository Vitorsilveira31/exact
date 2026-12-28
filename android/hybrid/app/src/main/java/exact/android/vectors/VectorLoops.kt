package exact.android

import java.nio.ByteBuffer

internal const val VECTOR_LOOPS = true

/** The shapes and groups that a record holds once for each element inside its loops. */
internal class VectorLoops(private val parts: Map<Int, Part>) {
    class Part(val node: Int, val nodes: Int, /** Stands at the place of the outermost loop. */ val group: Int)

    fun part(site: Int): Part? = parts[site]

    /** Whether an element at [site] stands inside a loop. */
    fun has(site: Int) = site in parts

    fun isGroup(node: Int) = parts.values.any { it.group == node }
}

/** The table that ends a record with loops. */
internal fun readLoops(record: ByteBuffer, parents: IntArray): VectorLoops {
    check(record.remaining() >= 2) { "truncated vectors.bin loops" }
    val count = record.short.toInt() and 0xFFFF
    check(record.remaining() >= count * 7) { "truncated vectors.bin loops: $count" }
    val inside = BooleanArray(parents.size)
    val parts = HashMap<Int, VectorLoops.Part>(count)
    repeat(count) {
        val node = record.short.toInt() and 0xFFFF
        val nodes = record.get().toInt() and 0xFF
        val site = record.int
        check(nodes > 0 && node + nodes <= parents.size && parents[node] >= 0) { "invalid vectors.bin loop part: $node" }
        inside.fill(true, node, node + nodes)
        var group = parents[node]
        while (inside[group]) {
            group = parents[group]
            check(group >= 0) { "a vectors.bin loop has no group: $node" }
        }
        parts[site] = VectorLoops.Part(node, nodes, group)
    }
    return VectorLoops(parts)
}

/** An element of a drawing in the scene. An id can pass to a new element, which has another generation. */
internal class LoopItem<T>(val id: Int, val generation: Int, val parent: Int, val site: Int, val part: T)

internal fun <T> readLoopItem(buf: ByteBuffer, site: Int, part: T): LoopItem<T> {
    check(buf.remaining() >= 12) { "truncated EXVC element" }
    return LoopItem(buf.int, buf.int, buf.int, site, part)
}

/** The elements of a drawing as the scene has them now, in document order. */
internal class LoopItems<T>(private val items: List<LoopItem<T>>) {
    private val places = HashMap<Int, Int>(items.size).also { for (i in items.indices) it[items[i].id] = i }

    /** What to draw in each group of the record, and in each item, whose key is negative. */
    private var children: Map<Int, IntArray>? = null

    /** The items in a group of the record or in an item, or null for the record's own nodes. */
    fun children(loops: VectorLoops, node: Int, item: Int): IntArray? {
        val all = children ?: arrange(loops).also { children = it }
        // The nodes of a shape with a layer for each paint are the record's own.
        if (item >= 0) return all[-1 - item] ?: NONE.takeIf { loops.part(items[item].site)!!.nodes == 1 }
        return all[node] ?: NONE.takeIf { loops.isGroup(node) }
    }

    private fun arrange(loops: VectorLoops): Map<Int, IntArray> {
        val lists = LinkedHashMap<Int, ArrayList<Int>>()
        for (i in items.indices) {
            val part = loops.part(items[i].site) ?: continue
            val around = places[items[i].parent]?.takeIf { loops.has(items[it].site) }
            lists.getOrPut(if (around == null) part.group else -1 - around) { ArrayList() }.add(i)
        }
        return lists.mapValues { it.value.toIntArray() }
    }

    fun part(item: Int): T = items[item].part

    fun node(loops: VectorLoops, item: Int): Int = loops.part(items[item].site)!!.node

    /** The values of the element at [site] that is [item] or stands around it. */
    fun owner(item: Int, site: Int): T? {
        var at: Int? = item
        while (at != null) {
            if (items[at].site == site) return items[at].part
            at = places[items[at].parent]
        }
        return null
    }

    /** Visits the elements inside loops that were in [last] too. */
    fun pairs(last: LoopItems<T>, loops: VectorLoops, visit: (site: Int, old: T, new: T) -> Unit) {
        for (item in items) {
            if (!loops.has(item.site)) continue
            val old = last.places[item.id]?.let { last.items[it] } ?: continue
            if (old.generation == item.generation && old.site == item.site) visit(item.site, old.part, item.part)
        }
    }

    val size get() = items.size

    private companion object {
        val NONE = IntArray(0)
    }
}

internal fun <T> loopItems(items: List<LoopItem<T>>) = LoopItems(items)

package exact.android

import java.nio.ByteBuffer

internal const val VECTOR_LOOPS = false
internal typealias VectorLoops = Any

internal typealias LoopItem<T> = List<T>
internal typealias LoopItems<T> = List<T>

internal fun <T> readLoopItem(
    @Suppress("UNUSED_PARAMETER") buf: ByteBuffer,
    @Suppress("UNUSED_PARAMETER") site: Int,
    part: T,
): LoopItem<T> = listOf(part)
internal fun <T> loopItems(@Suppress("UNUSED_PARAMETER") items: List<LoopItem<T>>): LoopItems<T> = emptyList()
internal fun readLoops(
    @Suppress("UNUSED_PARAMETER") record: ByteBuffer,
    @Suppress("UNUSED_PARAMETER") parents: IntArray,
): VectorLoops? = null
internal fun VectorLoops.has(@Suppress("UNUSED_PARAMETER") site: Int) = false
internal fun <T> LoopItems<T>.children(
    @Suppress("UNUSED_PARAMETER") loops: VectorLoops,
    @Suppress("UNUSED_PARAMETER") node: Int,
    @Suppress("UNUSED_PARAMETER") item: Int,
): IntArray? = null
internal fun <T> LoopItems<T>.node(
    @Suppress("UNUSED_PARAMETER") loops: VectorLoops,
    @Suppress("UNUSED_PARAMETER") item: Int,
) = 0
internal fun <T> LoopItems<T>.part(item: Int): T = get(item)
internal fun <T> LoopItems<T>.owner(
    @Suppress("UNUSED_PARAMETER") item: Int,
    @Suppress("UNUSED_PARAMETER") site: Int,
): T? = null
internal fun <T> LoopItems<T>.pairs(
    @Suppress("UNUSED_PARAMETER") last: LoopItems<T>,
    @Suppress("UNUSED_PARAMETER") loops: VectorLoops,
    @Suppress("UNUSED_PARAMETER") visit: (site: Int, old: T, new: T) -> Unit,
) = Unit

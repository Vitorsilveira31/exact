package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

/** The paint of a field's ranges: its rows, its colours in each scheme, and the room it leaves for a selection. */
object FieldDecorationsTest {
    private const val FIELD = 7

    private fun words(vararg words: Long): ByteArray =
        ByteBuffer.allocate(4 * words.size).order(ByteOrder.LITTLE_ENDIAN)
            .apply { words.forEach { putInt(it.toInt()) } }.array()

    private val wire = Base64.getEncoder().encodeToString(
        words(0, 5, 3, 0x112233ff, 0x445566ff, 0x01020380, 0x040506ff) + words(3, 9, 24, 0, 0, 0, 0),
    )
    private val lines = DecorationRange(3, 9, 24, 0, 0)

    private fun SceneState.tail(magic: String, removed: List<Int>, dark: Boolean?) {
        val body = wire.toByteArray()
        val buf = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN)
        buf.put(magic.toByteArray()).putInt(removed.size)
        removed.forEach(buf::putInt)
        buf.putInt(if (dark == null) 0 else 1)
        if (dark != null) buf.putInt(FIELD).put(if (dark) 1 else 0).putInt(body.size).put(body)
        buf.flip()
        readDecorations(buf)
        requireHybridEquals(if (magic == "DECO") 0 else buf.limit(), buf.remaining(), "the bytes after the table")
    }

    private fun rows() {
        val node = SceneNode(FIELD)
        val scene = SceneState().apply { nodes[FIELD] = node }
        scene.tail("ATOM", emptyList(), dark = false)
        requireHybridEquals(null, node.decorations, "another table")
        scene.tail("DECO", emptyList(), dark = false)
        val light = DecorationRange(0, 5, 3, 0xff112233.toInt(), 0x80010203.toInt())
        requireHybridEquals(listOf(light, lines), node.decorations, "the light colours")
        scene.tail("DECO", emptyList(), dark = true)
        val dark = DecorationRange(0, 5, 3, 0xff445566.toInt(), 0xff040506.toInt())
        requireHybridEquals(listOf(dark, lines), node.decorations, "the dark colours")
        scene.tail("DECO", listOf(FIELD, 99), dark = null)
        requireHybridEquals(null, node.decorations, "a removed row")
    }

    private fun selection() {
        val back = DecorationRange(2, 8, 3, 1, 2)
        val plain = back.copy(flags = 1)
        fun expect(selected: IntRange?, vararg ranges: DecorationRange) =
            requireHybridEquals(ranges.toList() + lines, listOf(back, lines).around(selected), "around $selected")
        expect(null, back)
        expect(0..1, back)
        expect(8..9, back)
        expect(0..9, plain)
        expect(0..3, plain.copy(end = 4), back.copy(start = 4))
        expect(4..5, back.copy(end = 4), plain.copy(start = 4, end = 6), back.copy(start = 6))
    }

    @JvmStatic fun main(args: Array<String>) {
        rows()
        selection()
    }
}

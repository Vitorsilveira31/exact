package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder

/** What a Markdown field changes after an edit, and the `format` commands of a scene. */
object MarkdownFieldTest {
    /** A field with [count] lines, each with a heading, a marker and a bold word. */
    private fun lines(count: Int): List<MarkdownRow> = List(count) {
        val at = 20 * it
        listOf(MarkdownRow(at, at + 19, 256), MarkdownRow(at, at + 2, 64), MarkdownRow(at + 8, at + 12, 1))
    }.flatten()

    private fun edits() {
        val page = lines(200)
        val nothing = emptyList<Int>() to emptyList<MarkdownRow>()
        requireHybridEquals(nothing, restyle(page, page, null), "no edit")
        // A letter before the bold word of line 100: the platform moves the spans behind it, and the
        // exclusive end of the word's own span leaves the letter out.
        fun moved(row: MarkdownRow) =
            if (row.end <= 2006) row else row.copy(start = if (row.start > 2006) row.start + 1 else row.start, end = row.end + 1)
        val held = page.map(::moved)
        requireHybridEquals(nothing, restyle(held, held, null), "a plain letter")
        val word = held.indexOfFirst { it.start == 2009 && it.look == 1 }
        val wanted = held.toMutableList().also { it[word] = MarkdownRow(2009, 2014, 1) }
        requireHybridEquals(listOf(word) to listOf(wanted[word]), restyle(held, wanted, null), "one of 600 spans")
    }

    private fun composing() {
        val held = listOf(MarkdownRow(0, 9, 256), MarkdownRow(12, 16, 1))
        val wanted = listOf(MarkdownRow(0, 9, 512), MarkdownRow(12, 18, 1), MarkdownRow(20, 22, 64))
        requireHybridEquals(
            listOf(0) to listOf(wanted[0], wanted[2]), restyle(held, wanted, 14 until 18), "composed text keeps its span",
        )
        requireHybridEquals(listOf(0, 1) to wanted, restyle(held, wanted, null), "the end of the composition")
    }

    private fun commands() {
        val texts = listOf("bold\n", "link\nhttps://e.dev/é").map(String::toByteArray)
        fun wire(vararg rows: IntArray, trailing: Int = 0): ByteBuffer {
            val buf = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN).putInt(0x45585256).putInt(rows.size)
            for (row in rows) for (word in row) buf.putInt(word)
            texts.forEach(buf::put)
            repeat(trailing) { buf.put(9) }
            buf.flip()
            return buf
        }
        val bold = intArrayOf(7, 7, 96, texts[0].size, 0, 0)
        val link = intArrayOf(7, 7, 96 + texts[0].size, texts[1].size, 0, 0)
        val select = intArrayOf(7, 5, 2, 6, 0, 0)
        val focus = intArrayOf(8, 3, 0, 0, 0, 0)
        val buf = wire(select, bold, link, focus, trailing = 3)
        val rows = checkNotNull(readSceneCommands(buf))
        requireHybridEquals(3, buf.remaining(), "the tail after the texts")
        val said = mutableListOf<String>()
        rows.applyFieldCommands(
            { _, _ -> error("no reveal") }, { id, anchor, edge -> said.add("select $id $anchor $edge") },
            { id, _ -> said.add("focus $id") }, { id, words -> said.add("format $id $words") },
        )
        requireHybridEquals(
            listOf("select 7 2 6", "format 7 bold\n", "format 7 link\nhttps://e.dev/é", "focus 8"), said, "the order",
        )
        requireThrows("a text out of place") { readSceneCommands(wire(select, link, bold, focus)) }
        requireThrows("a text past the end") {
            readSceneCommands(wire(select, bold, link.clone().also { it[3] = 200 }, focus))
        }
    }

    @JvmStatic fun main(args: Array<String>) {
        edits()
        composing()
        commands()
    }
}

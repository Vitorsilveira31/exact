@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

import java.nio.ByteBuffer

internal const val MARKDOWN_FIELD = false
internal typealias MarkdownHost = DisclosureHost
internal typealias MarkdownBinding = Any

internal inline fun ByteBuffer.skipFormats(rows: ByteBuffer) {}
internal inline fun ByteBuffer.formatWords(row: Int) = ""
internal inline fun ExactFieldHost?.inOrder(id: Int, command: () -> Unit) = command()
internal inline fun ExactFieldHost.dropCommands() {}
internal inline fun ExactFieldHost.formatField(id: Int, words: String) {}
internal inline fun ExactFieldHost.FieldBinding.batchEnded() {}
internal inline fun ExactFieldHost.syncMarkdown(binding: ExactFieldHost.FieldBinding) {}

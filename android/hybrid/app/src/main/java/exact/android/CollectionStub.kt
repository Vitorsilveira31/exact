@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

internal const val COLLECTION_FILE = ""
internal const val COLLECTION = COLLECTION_FILE != ""

internal inline fun ExactActivity.bindCollection(app: Long) {}
internal inline fun ExactActivity.openRecords(open: () -> Long): Long = open()

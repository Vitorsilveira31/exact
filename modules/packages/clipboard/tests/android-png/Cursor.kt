package android.database

interface Cursor

class MatrixCursor(val columns: Array<String>) : Cursor {
    val rows = mutableListOf<List<Any?>>()
    fun addRow(values: Iterable<Any?>) {
        rows += values.toList()
    }
}

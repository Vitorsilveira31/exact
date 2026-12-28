package android.database

class Cursor(private val columns: List<String>, private vararg val rows: List<String?>) : java.io.Closeable {
    private var at = -1
    var closed = false

    fun getColumnIndex(name: String) = columns.indexOf(name)
    fun getColumnIndexOrThrow(name: String) = getColumnIndex(name).also { require(it >= 0) { name } }
    fun moveToNext() = ++at < rows.size
    fun getString(column: Int) = rows[at][column]
    override fun close() { closed = true }
}

package android.content

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException

class Context(val filesDir: File) {
    val contentResolver = ContentResolver()
}

class ContentValues {
    val fields = mutableMapOf<String, Any>()
    fun put(key: String, value: Any) { fields[key] = value }
}

class ContentResolver {
    var refuse = false
    var failWrite = false
    var failDelete = false
    var pending = false
    var inserted = 0
    var deleted = 0
    val saved = mutableListOf<ByteArray>()
    private lateinit var bytes: ByteArrayOutputStream

    fun insert(uri: String, values: ContentValues): String {
        if (refuse) throw SecurityException()
        check(!pending && values.fields["pending"] == 1)
        check(values.fields["mime"] == "image/png")
        pending = true
        inserted++
        return "row"
    }

    fun openOutputStream(uri: String): ByteArrayOutputStream {
        check(pending && uri == "row")
        bytes = object : ByteArrayOutputStream() {
            override fun write(b: ByteArray) {
                if (failWrite) throw IOException()
                super.write(b)
            }
        }
        return bytes
    }

    fun update(uri: String, values: ContentValues, where: String?, args: Array<String>?): Int {
        check(pending && uri == "row" && values.fields["pending"] == 0)
        saved.add(bytes.toByteArray())
        pending = false
        return 1
    }

    fun delete(uri: String, where: String?, args: Array<String>?): Int {
        check(pending && uri == "row")
        deleted++
        if (failDelete) throw SecurityException()
        pending = false
        return 1
    }
}

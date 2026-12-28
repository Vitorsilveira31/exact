package android.graphics

object BitmapFactory {
    fun decodeByteArray(bytes: ByteArray, offset: Int, length: Int): Bitmap {
        val input = java.nio.ByteBuffer.wrap(bytes)
        return Bitmap(input.int, input.int)
    }

    fun decodeFile(path: String): Bitmap {
        val (w, h, turn, mirror) = java.io.File(path).readText().split(" ")
        return Bitmap(w.toInt(), h.toInt(), turn.toFloat(), mirror.toBoolean())
    }
}

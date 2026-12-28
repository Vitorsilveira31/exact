package android.content

open class Context {
    fun <T> getSystemService(type: Class<T>): T = error("Unexpected service $type")
    fun checkSelfPermission(name: String): Int {
        check(name == "android.permission.CAMERA")
        return 0
    }
}

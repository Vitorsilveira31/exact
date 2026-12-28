package android.util

object Log {
    fun e(tag: String, message: String, error: Throwable) {
        check(tag == "Exact" && message.isNotEmpty())
        check(error is IllegalStateException || error is java.io.IOException)
    }
}

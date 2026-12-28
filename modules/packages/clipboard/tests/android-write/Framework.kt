package android.os

object Build {
    object VERSION {
        @JvmField var SDK_INT = 36
    }

    object VERSION_CODES {
        const val R = 30
    }
}

class PersistableBundle {
    val values = HashMap<String, Boolean>()
    fun putBoolean(name: String, value: Boolean) = values.set(name, value)
}

class TransactionTooLargeException : Exception()

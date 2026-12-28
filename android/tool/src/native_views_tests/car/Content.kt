package android.content

class Intent(val action: String = "host") {
    class FilterComparison(intent: Intent) {
        private val action = intent.action
        override fun equals(other: Any?) = other is FilterComparison && action == other.action
        override fun hashCode() = action.hashCode()
    }
}

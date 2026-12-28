package android.animation

/** The system's "Remove animations". */
class ValueAnimator {
    fun interface DurationScaleChangeListener { fun onChanged(scale: Float) }

    companion object {
        private val listeners = ArrayList<DurationScaleChangeListener>()
        private var enabled = true
        val watchers get() = listeners.size

        fun areAnimatorsEnabled() = enabled
        fun registerDurationScaleChangeListener(next: DurationScaleChangeListener) = listeners.add(next)
        fun unregisterDurationScaleChangeListener(last: DurationScaleChangeListener) = listeners.remove(last)

        fun enable(value: Boolean, tell: Boolean = true) {
            enabled = value
            if (tell) for (one in listeners) one.onChanged(if (value) 1f else 0f)
        }
    }
}

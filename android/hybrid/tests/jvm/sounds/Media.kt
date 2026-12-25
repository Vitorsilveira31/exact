package android.media

import android.os.Handler

class AudioAttributes {
    companion object {
        const val USAGE_MEDIA = 1
        const val USAGE_ASSISTANCE_SONIFICATION = 13
        const val CONTENT_TYPE_SONIFICATION = 4
    }
    class Builder {
        fun setUsage(usage: Int) = this
        fun setContentType(type: Int) = this
        fun build() = AudioAttributes()
    }
}

class AudioFocusRequest(val listener: AudioManager.OnAudioFocusChangeListener) {
    class Builder(gain: Int) {
        private lateinit var listener: AudioManager.OnAudioFocusChangeListener
        fun setAudioAttributes(attributes: AudioAttributes) = this
        fun setOnAudioFocusChangeListener(value: AudioManager.OnAudioFocusChangeListener, handler: Handler) =
            apply { listener = value }
        fun build() = AudioFocusRequest(listener)
    }
}

class AudioManager {
    fun interface OnAudioFocusChangeListener { fun onAudioFocusChange(change: Int) }

    fun requestAudioFocus(request: AudioFocusRequest): Int {
        if (refuses) return 0
        holder = request
        return AUDIOFOCUS_REQUEST_GRANTED
    }

    fun abandonAudioFocusRequest(request: AudioFocusRequest): Int {
        if (holder === request) holder = null
        return AUDIOFOCUS_REQUEST_GRANTED
    }

    companion object {
        const val AUDIOFOCUS_REQUEST_GRANTED = 1
        const val AUDIOFOCUS_GAIN = 1
        const val AUDIOFOCUS_GAIN_TRANSIENT = 2
        const val AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK = 3
        const val AUDIOFOCUS_LOSS = -1
        const val AUDIOFOCUS_LOSS_TRANSIENT = -2
        const val AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK = -3

        /** The request that Android keeps informed. */
        var holder: AudioFocusRequest? = null
        var refuses = false
    }
}

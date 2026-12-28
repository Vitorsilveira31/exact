package android.speech.tts

import android.content.Context
import android.os.Looper
import java.util.Locale

abstract class UtteranceProgressListener {
    abstract fun onStart(id: String)
    abstract fun onRangeStart(id: String, start: Int, end: Int, frame: Int)
    abstract fun onDone(id: String)
    abstract fun onError(id: String)
    open fun onError(id: String, code: Int) = onError(id)
    abstract fun onStop(id: String, interrupted: Boolean)
}

class Voice(val name: String, val locale: Locale, val isNetworkConnectionRequired: Boolean)

class TextToSpeech(context: Context, val ready: (Int) -> Unit) {
    companion object {
        const val SUCCESS = 0
        const val ERROR = -1
        const val ERROR_NETWORK = -6
        const val ERROR_NETWORK_TIMEOUT = -7
        const val ERROR_NOT_INSTALLED_YET = -9
        const val QUEUE_ADD = 1
        const val QUEUE_FLUSH = 0
        lateinit var current: TextToSpeech
    }
    init {
        check(Looper.myLooper() != null)
        current = this
    }
    lateinit var listener: UtteranceProgressListener
    val defaultVoice = Voice("tea", Locale.JAPAN, false)
    var voices = setOf(defaultVoice)
    var selected: Voice? = null
    fun setVoice(value: Voice): Int {
        selected = value
        return SUCCESS
    }
    var closed = false
    var mode = QUEUE_FLUSH
    var id = ""
    var rate = 0f

    fun setSpeechRate(value: Float): Int {
        rate = value
        return if ((value * 100).toInt() > 0) SUCCESS else ERROR
    }

    fun setOnUtteranceProgressListener(value: UtteranceProgressListener): Int {
        listener = value
        return SUCCESS
    }

    fun setLanguage(language: Locale) = if (language.toLanguageTag() == "ja-JP") SUCCESS else ERROR

    fun speak(text: String, queue: Int, params: Any?, id: String): Int {
        check(!closed)
        mode = queue
        this.id = id
        return SUCCESS
    }

    fun stop() = listener.onStop(id, true)

    fun shutdown() {
        check(!closed && Looper.myLooper() != null)
        closed = true
    }
}

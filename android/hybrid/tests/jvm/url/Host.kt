package exact.android

import android.content.Intent
import android.view.Window

typealias CaptureActivity = HapticActivity

open class MotionActivity {
    open fun onResume() {}
    open fun onPause() {}
}

class ExactActivity : HapticActivity() {
    private val owner = ArrayDeque<Runnable>()

    init {
        bindHaptics { owner.addLast(it) }
    }

    fun runOwner() {
        while (owner.isNotEmpty()) owner.removeFirst().run()
    }

    val window = Window()
    val packageName = "org.exact.settings"
    var isDestroyed = false
    var isFinishing = false
    var onLaunch: (Intent) -> Unit = {}
    val launched = mutableListOf<Pair<String, String>>()
    var posted: MutableList<Runnable>? = null
    fun postOwnerResult(action: Runnable) {
        posted?.add(action) ?: action.run()
    }
    fun startActivity(intent: Intent) {
        onLaunch(intent)
        launched.add(intent.action to intent.data.text)
    }
}

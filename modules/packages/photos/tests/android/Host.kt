package exact.android

import android.content.Context
import android.content.Intent

class ExactCallFailure(val code: String, reason: String) : Exception(reason)
class Result(val resultCode: Int, val data: Intent?)

class ExactModuleContext(val androidContext: Context) {
    var choice: Intent? = null
    var action: String? = null
    var stop: () -> Unit = {}
    var service: AutoCloseable? = null
    /** The dialog's answer. Null means that no press started the call. */
    var dialog: ((String) -> Unit)? = null
    fun requestPermission(name: String): Boolean {
        val answer = dialog ?: throw SecurityException("No press")
        answer(name)
        return name in androidContext.allowed
    }
    fun <T : AutoCloseable> service(type: Class<T>, create: () -> T): T =
        checkNotNull(type.cast(service ?: create().also { service = it }))
    fun onStop(block: () -> Unit) { stop = block }
    fun present(intent: Intent): Result {
        action = intent.action
        return Result(if (choice == null) 0 else -1, choice)
    }
}

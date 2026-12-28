package android.app

import android.content.Context
import android.content.Intent

class Activity : Context() {
    companion object { const val RESULT_OK = -1 }
    val isDestroyed = false
    val isFinishing = false
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("The picker needs no permission")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("The test launches the picker")
    fun finishActivity(code: Int) = Unit
}

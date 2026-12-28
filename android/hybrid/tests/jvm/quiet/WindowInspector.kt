package android.view.inspector

import android.view.View

object WindowInspector {
    lateinit var root: View
    fun getGlobalWindowViews() = listOf(root)
}

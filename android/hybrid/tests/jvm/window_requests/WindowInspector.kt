package android.view.inspector

import android.view.View

object WindowInspector {
    val roots = mutableListOf<View>()

    @JvmStatic fun getGlobalWindowViews(): List<View> = roots
}

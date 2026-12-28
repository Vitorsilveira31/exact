package android.app

import android.content.Context
import android.content.ContextWrapper
import android.view.Window
import android.view.WindowManager

open class Activity : ContextWrapper(Context()) {
    val window = Window()
    val windowManager = WindowManager()
}

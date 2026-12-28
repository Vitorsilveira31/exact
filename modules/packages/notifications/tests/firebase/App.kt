package com.google.firebase

import android.content.Context

/** Like Firebase, it takes a second start without an error. */
class FirebaseApp {
    companion object {
        var starts = 0
        fun initializeApp(context: Context) = FirebaseApp().also { starts++ }
    }
}

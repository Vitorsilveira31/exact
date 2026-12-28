package org.maplibre.android

import android.content.Context

object MapLibre {
    var ready = false
    var online = true
    fun getInstance(context: Context) { ready = true }
    fun isConnected() = online
}

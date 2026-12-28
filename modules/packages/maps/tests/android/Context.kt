package android.content

import android.content.res.AssetManager
import android.content.res.Resources

open class Context {
    fun getColor(id: Int) = id
    val resources = Resources()
    val assets = AssetManager()
    val callbacks = mutableListOf<ComponentCallbacks>()
    fun registerComponentCallbacks(callback: ComponentCallbacks) { callbacks += callback }
    fun <T> getSystemService(type: Class<T>): T = type.getDeclaredConstructor().newInstance()
}

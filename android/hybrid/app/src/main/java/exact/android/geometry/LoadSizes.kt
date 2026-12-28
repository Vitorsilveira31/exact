package exact.android.images

import android.util.Size
import java.util.concurrent.ConcurrentHashMap

internal const val LOAD_SIZES = true

/**
 * The size of each decode of a mounted source, which its `load` event carries. A result can wait
 * behind a covered route, and the app can replace a file between two decodes.
 */
internal open class LoadSizes {
    private val loaded = ConcurrentHashMap<ImageCacheKey, Size>()

    fun measured(key: ImageCacheKey, natural: Size) {
        loaded[key] = natural
    }

    fun retain(urls: Set<String>) {
        loaded.keys.retainAll { it.url in urls }
    }

    operator fun get(key: ImageCacheKey) = loaded[key]
}

/** `width,height` in the file's upright pixels, or nothing for a symbol. */
internal fun ImageStore.loadSize(key: ImageCacheKey?): String {
    val size = key?.let { sizes?.get(it) } ?: return ""
    return "${size.width},${size.height}"
}

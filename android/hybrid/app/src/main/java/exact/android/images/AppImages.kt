package exact.android.images

import java.nio.ByteBuffer
import java.nio.channels.FileChannel
import java.nio.file.Files
import java.nio.file.LinkOption
import java.nio.file.Path
import java.nio.file.StandardOpenOption
import java.nio.file.attribute.FileTime
import java.util.concurrent.ConcurrentHashMap

/** A file as it was when it was read. A write or a replacement changes its size, times or inode. */
private class AppImageFile private constructor(private val path: Path, private val seen: Map<String, Any?>) {
    fun isCurrent(): Boolean = seen == look(path)

    companion object {
        /**
         * Some volumes count a file's times in whole seconds, the others in ticks of a few
         * milliseconds, so writes this close can leave the same times.
         */
        private const val SETTLED_MS = 1_050L

        private fun look(path: Path): Map<String, Any?>? = try {
            Files.readAttributes(path, "unix:dev,ino,size,lastModifiedTime,ctime", LinkOption.NOFOLLOW_LINKS)
        } catch (_: Exception) {
            null
        }

        /** Null for a file so newly written at [now] that another write might not change its times. */
        fun of(path: Path, now: Long): AppImageFile? {
            val seen = look(path) ?: return null
            val age = now - (seen["ctime"] as FileTime).toMillis()
            return if (age < SETTLED_MS) null else AppImageFile(path, seen)
        }
    }
}

/**
 * Decodes of the app's own files, held while the scene shows them. The app may write or
 * replace a file after its image mounts, so, as on Apple, a decode comes [back] to a later
 * image only if its file is unchanged. A miss is read again once the scene's images are next
 * counted.
 */
internal class AppImages<K : Any, B : Any>(
    private val files: AppFiles,
    private val now: () -> Long = System::currentTimeMillis,
    private val urlOf: (K) -> String,
) {
    private val held = ConcurrentHashMap<K, B>()
    private val missed = ConcurrentHashMap.newKeySet<K>()
    private val kept = ConcurrentHashMap<K, Kept<B>>()

    private class Kept<B>(val image: B, val file: AppImageFile)

    /** The bytes of the file [url] names, or null when it is refused, missing or not 1..[limit] bytes. */
    fun read(url: String, limit: Int): ByteArray? = files.path(url)?.let { read(it, limit) }

    private fun read(path: Path, limit: Int): ByteArray? {
        return try {
            FileChannel.open(path, StandardOpenOption.READ, LinkOption.NOFOLLOW_LINKS).use { channel ->
                val size = channel.size()
                if (size <= 0 || size > limit) return null
                val buffer = ByteBuffer.allocate(size.toInt())
                while (buffer.hasRemaining() && channel.read(buffer) >= 0) Unit
                if (buffer.hasRemaining()) null else buffer.array()
            }
        } catch (_: Exception) {
            null
        }
    }

    operator fun get(key: K): B? = held[key]

    /** True unless [key] is held or was missed since the last [sync]. */
    fun wanted(key: K): Boolean = !held.containsKey(key) && !missed.contains(key)

    /**
     * Reads [key]'s file of 1..[limit] bytes and holds its decode; false on a miss. [keep]
     * receives a decode that can come [back]. Its owner calls [forget] when it drops it.
     */
    fun load(key: K, limit: Int, current: () -> Boolean, keep: (B) -> Unit, decode: (ByteArray) -> B?): Boolean {
        val path = files.path(urlOf(key))
        val file = path?.let { AppImageFile.of(it, now()) }
        val image = path?.let { read(it, limit) }?.let(decode)
        // A retired worker cannot repopulate the cache after sync has dropped its URL.
        synchronized(this) {
            if (!current()) return false
            if (image == null) {
                missed.add(key)
                return false
            }
            held[key] = image
            if (file?.isCurrent() == true) {
                kept[key] = Kept(image, file)
                keep(image)
            }
            return true
        }
    }

    fun forget(key: K, image: B) {
        kept.computeIfPresent(key) { _, own -> own.takeIf { it.image !== image } }
    }

    /** Holds [image], the kept decode of [key], for a new image; false once its file has changed. */
    fun back(key: K, image: B): Boolean {
        val own = kept[key] ?: return false
        if (own.image !== image || files.path(urlOf(key)) == null || !own.file.isCurrent()) return false
        held[key] = image
        return true
    }

    /** Drops the decodes of files that no image in [shown] names, and forgets every miss. */
    @Synchronized
    fun sync(shown: Set<String>) {
        held.keys.retainAll { urlOf(it) in shown }
        missed.clear()
    }
}

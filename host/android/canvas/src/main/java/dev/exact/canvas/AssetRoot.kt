package dev.exact.canvas

import android.content.Context
import android.graphics.ImageDecoder
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.nio.file.AtomicMoveNotSupportedException
import java.nio.file.LinkOption
import java.nio.file.StandardCopyOption
import java.util.UUID

/**
 * Where the running generation's assets live (LLP 1030.006 D1): a signed update's verified directory
 * ([Native.assetRoot]), else the installed APK's `app/` tree (read directly via `AAssetManager` in native code, and
 * extracted on demand into `filesDir/app` for Android APIs that require a real file path). Asked at each open so an
 * activated update takes effect at once.
 */
object AssetRoot {
    private const val DONE = ".done"
    private const val PREFS = "exact.asset_root"
    private const val KEY_STAMP = "stamp"
    private const val KEY_ROOT = "root"
    private const val MAX_RECORD_BYTES = 256 * 1024L
    private val lock = Any()
    private val materializedTrees = HashSet<String>()

    /** Result of resolving the active generation's asset root (distinguishing entry zero from an unresolved OTA). */
    sealed class ResolvedRoot {
        data class Ota(val dir: File) : ResolvedRoot()
        object Apk : ResolvedRoot()
        object Unknown : ResolvedRoot()
    }

    fun of(context: Context): File = otaRoot()?.let(::File) ?: defaultRoot(context)

    /**
     * Persist the running blessed generation's OTA asset root (or clear it when on entry zero), keyed to this APK's
     * install stamp, so cold background processes such as direct FCM Live Update pushes can resolve the active OTA
     * generation without booting the presenter or falling back to stale APK assets.
     */
    internal fun recordActiveRoot(context: Context, overrideRoot: String? = otaRoot()) {
        val stamp = installStamp(context)
        val prefs = context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val validated = overrideRoot?.let { verifiedOtaDir(context, File(it)) }
        prefs.edit().apply {
            putString(KEY_STAMP, stamp)
            if (validated != null) putString(KEY_ROOT, validated.path) else remove(KEY_ROOT)
        }.apply()
    }

    /**
     * Resolve the active generation's asset root. When the presenter is live in this process, [Native.assetRoot] is
     * authoritative. In a cold process where the presenter has not booted, verifies on-disk `update/record.json`
     * against the last blessed OTA root so an active signed update never silently falls back to APK assets.
     */
    internal fun resolveRoot(context: Context, presenterLive: Boolean): ResolvedRoot {
        otaRoot()?.let { return ResolvedRoot.Ota(File(it)) }
        if (presenterLive) return ResolvedRoot.Apk
        val app = context.applicationContext
        val exactDir = File(app.noBackupFilesDir, "exact")
        val exactPath = exactDir.toPath()
        if (java.nio.file.Files.exists(exactPath, LinkOption.NOFOLLOW_LINKS)) {
            if (!java.nio.file.Files.isDirectory(exactPath, LinkOption.NOFOLLOW_LINKS)) return ResolvedRoot.Unknown
        } else {
            return ResolvedRoot.Apk
        }
        val allowedOtaDirs = ArrayList<File>()
        var anySelected = false
        var anyLastGood = false
        val children = exactDir.listFiles() ?: return ResolvedRoot.Unknown
        for (appDir in children) {
            val appPath = appDir.toPath()
            if (java.nio.file.Files.isSymbolicLink(appPath)) return ResolvedRoot.Unknown
            if (!java.nio.file.Files.isDirectory(appPath, LinkOption.NOFOLLOW_LINKS)) continue
            val updateDir = File(appDir, "update")
            val updatePath = updateDir.toPath()
            if (!java.nio.file.Files.exists(updatePath, LinkOption.NOFOLLOW_LINKS)) continue
            if (!java.nio.file.Files.isDirectory(updatePath, LinkOption.NOFOLLOW_LINKS)) return ResolvedRoot.Unknown
            val recordFile = File(updateDir, "record.json")
            val recordPath = recordFile.toPath()
            if (!java.nio.file.Files.exists(recordPath, LinkOption.NOFOLLOW_LINKS)) continue
            if (!Files.regular(recordFile) || recordFile.length() > MAX_RECORD_BYTES) return ResolvedRoot.Unknown
            val record = runCatching { JSONObject(recordFile.readText(Charsets.UTF_8)) }.getOrNull()
                ?: return ResolvedRoot.Unknown
            if (record.has("selected") && !record.isNull("selected")) {
                anySelected = true
                val selected = record.optString("selected", "")
                if (!isSafeEntryId(selected)) return ResolvedRoot.Unknown
                val assetsDir = verifiedOtaDir(app, File(File(File(updateDir, "entries"), selected), "assets"))
                    ?: return ResolvedRoot.Unknown
                allowedOtaDirs.add(assetsDir)
            }
            if (record.has("last_good") && !record.isNull("last_good")) {
                anyLastGood = true
                val lastGood = record.optString("last_good", "")
                if (!isSafeEntryId(lastGood)) return ResolvedRoot.Unknown
                val assetsDir = verifiedOtaDir(app, File(File(File(updateDir, "entries"), lastGood), "assets"))
                if (assetsDir != null) allowedOtaDirs.add(assetsDir)
            }
        }
        if (!anySelected) return ResolvedRoot.Apk
        val prefs = app.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        if (prefs.getString(KEY_STAMP, null) != installStamp(app)) return ResolvedRoot.Unknown
        val recorded = prefs.getString(KEY_ROOT, null)?.takeIf { it.isNotEmpty() }
        if (recorded == null) {
            // Entry zero was explicitly blessed on this APK stamp while the first OTA waits for next launch.
            return if (!anyLastGood) ResolvedRoot.Apk else ResolvedRoot.Unknown
        }
        val persisted = verifiedOtaDir(app, File(recorded)) ?: return ResolvedRoot.Unknown
        return if (allowedOtaDirs.any { sameFile(it, persisted) }) ResolvedRoot.Ota(persisted) else ResolvedRoot.Unknown
    }

    /** Materialize [relativePath] strictly from [resolved], never touching the APK under [ResolvedRoot.Ota] or [ResolvedRoot.Unknown]. */
    internal fun materializeFrom(context: Context, resolved: ResolvedRoot, relativePath: String): File? {
        val clean = normalizeRelative(relativePath) ?: return null
        return when (resolved) {
            is ResolvedRoot.Unknown -> null
            is ResolvedRoot.Ota -> existingRegularUnder(resolved.dir, clean)
            is ResolvedRoot.Apk -> {
                val root = defaultRoot(context)
                val stamp = installStamp(context)
                synchronized(lock) { prepareIfStaleLocked(root, stamp) }
                extractFile(context, root, clean)
            }
        }
    }

    internal fun rootDir(context: Context, resolved: ResolvedRoot): File? = when (resolved) {
        is ResolvedRoot.Ota -> resolved.dir
        is ResolvedRoot.Apk -> defaultRoot(context)
        is ResolvedRoot.Unknown -> null
    }

    private fun isSafeEntryId(id: String): Boolean =
        id.isNotEmpty() && id.length <= 128 && id.all {
            it in 'a'..'z' || it in 'A'..'Z' || it in '0'..'9' || it == '-' || it == '_'
        }

    private fun verifiedOtaDir(context: Context, dir: File): File? {
        val base = try { context.noBackupFilesDir.canonicalFile } catch (_: IOException) { return null }
        val basePrefix = base.path.trimEnd(File.separatorChar) + File.separator
        val rawStr = dir.toPath().normalize().toString()
        val rawBaseStr = context.noBackupFilesDir.toPath().normalize().toString().trimEnd(File.separatorChar) + File.separator
        val walkBase: File
        val walkRel: String
        when {
            rawStr.startsWith(basePrefix) -> { walkBase = base; walkRel = rawStr.substring(basePrefix.length) }
            rawStr.startsWith(rawBaseStr) -> { walkBase = context.noBackupFilesDir; walkRel = rawStr.substring(rawBaseStr.length) }
            else -> return null
        }
        if (walkRel.isEmpty()) return null
        var cur = walkBase
        for (segment in walkRel.split(File.separatorChar)) {
            if (segment.isEmpty() || segment == "." || segment == "..") return null
            cur = File(cur, segment)
            if (!java.nio.file.Files.isDirectory(cur.toPath(), LinkOption.NOFOLLOW_LINKS)) return null
        }
        val canonical = try { cur.canonicalFile } catch (_: IOException) { return null }
        return if (canonical.path.startsWith(basePrefix)) canonical else null
    }

    /**
     * Prepare `filesDir/app` for this APK install without copying any APK assets. When the install stamp changed
     * (new install or APK upgrade), stale extracted files from any previous APK are deleted and the new stamp is
     * written atomically.
     */
    internal fun prepare(context: Context) {
        val root = defaultRoot(context)
        val stamp = installStamp(context)
        synchronized(lock) {
            if (isCurrent(root, stamp)) return
            resetRoot(root, stamp)
        }
    }

    /**
     * Ensure [relativePath] (for example `assets/clip.mp4`) is present on disk as a regular file and return it, or
     * null if no such asset exists or the path escapes the root.
     *
     * Under a signed update ([Native.assetRoot] != null), resolves strictly inside the update directory and never
     * reads from the APK (LLP 1030.006 D1). Under entry zero, returns an existing regular file under `filesDir/app`
     * or atomically extracts `app/<relativePath>` from the APK on demand.
     */
    fun materialize(context: Context, relativePath: String): File? {
        val clean = normalizeRelative(relativePath) ?: return null
        val ota = otaRoot()?.let(::File)
        if (ota != null) return existingRegularUnder(ota, clean)
        val root = defaultRoot(context)
        val stamp = installStamp(context)
        synchronized(lock) { prepareIfStaleLocked(root, stamp) }
        return extractFile(context, root, clean)
    }

    /**
     * Materialize every APK asset beneath [dirPath] (for example `assets/deck`) so a local HTML `iframe` can load
     * sibling scripts, stylesheets, images and subpages via `file://`. Under a signed update, returns the existing
     * directory inside the update root without reading from the APK.
     */
    fun materializeTree(context: Context, dirPath: String): File? {
        val clean = normalizeRelative(dirPath) ?: return null
        val ota = otaRoot()?.let(::File)
        if (ota != null) return existingDirUnder(ota, clean)
        val root = defaultRoot(context)
        val stamp = installStamp(context)
        val key = "$stamp:$clean"
        synchronized(lock) {
            prepareIfStaleLocked(root, stamp)
            if (key in materializedTrees) {
                existingDirUnder(root, clean)?.let { return it }
                materializedTrees.remove(key)
            }
        }
        val extracted = extractTree(context, root, clean)
        val dir = if (extracted) existingDirUnder(root, clean) else null
        if (dir != null) synchronized(lock) { materializedTrees.add(key) }
        return dir
    }

    /**
     * Materialize [relativePath] (and its containing subdirectory when [tree] is true) only when [assets] is the
     * entry-zero default root and no signed update is active.
     */
    internal fun materializeUnder(context: Context, assets: File, relativePath: String, tree: Boolean): File? {
        if (otaRoot() != null) return null
        val root = defaultRoot(context)
        if (!sameFile(assets, root)) return null
        val clean = normalizeRelative(relativePath) ?: return null
        val stamp = installStamp(context)
        synchronized(lock) { prepareIfStaleLocked(root, stamp) }
        val file = extractFile(context, root, clean) ?: return null
        if (tree) {
            val dir = clean.substringBeforeLast('/', "")
            if (dir.isNotEmpty()) materializeTree(context, dir)
        }
        return file
    }

    /** Materialize a guest `file://` navigation target under [assets] when running entry zero. */
    internal fun materializeFileUnder(context: Context, assets: File, target: File, tree: Boolean) {
        if (otaRoot() != null) return
        val root = defaultRoot(context)
        if (!sameFile(assets, root)) return
        val base = try { root.canonicalPath.trimEnd(File.separatorChar) + File.separator } catch (_: IOException) { return }
        val resolved = try { target.canonicalPath } catch (_: IOException) { return }
        if (!resolved.startsWith(base)) return
        val relative = resolved.substring(base.length).replace(File.separatorChar, '/')
        materializeUnder(context, assets, relative, tree)
    }

    /** `ImageDecoder` source for op 26 (animated GIF/WebP): either an APK entry-zero asset or a file path. */
    internal fun imageSource(context: Context, path: String): ImageDecoder.Source =
        if (path.startsWith("apk:app/")) ImageDecoder.createSource(context.assets, path.removePrefix("apk:"))
        else ImageDecoder.createSource(File(path))

    private fun otaRoot(): String? = try { Native.assetRoot() } catch (_: LinkageError) { null }

    private fun defaultRoot(context: Context): File = File(context.filesDir, "app")

    private fun installStamp(context: Context): String {
        val info = context.packageManager.getPackageInfo(context.packageName, 0)
        return "${info.longVersionCode}-${info.lastUpdateTime}"
    }

    private fun isCurrent(root: File, stamp: String): Boolean {
        val done = File(root, DONE)
        return Files.regular(done) && runCatching { done.readText() }.getOrNull() == stamp
    }

    private fun prepareIfStaleLocked(root: File, stamp: String) {
        val done = File(root, DONE)
        if (Files.regular(done)) {
            if (runCatching { done.readText() }.getOrNull() == stamp) return
            resetRoot(root, stamp)
        } else if (!java.nio.file.Files.exists(root.toPath(), LinkOption.NOFOLLOW_LINKS)) {
            resetRoot(root, stamp)
        }
    }

    private fun resetRoot(root: File, stamp: String) {
        materializedTrees.clear()
        Files.removeTree(root)
        val rootPath = root.toPath()
        if (!root.mkdirs() && !java.nio.file.Files.isDirectory(rootPath, LinkOption.NOFOLLOW_LINKS)) return
        val done = File(root, DONE)
        val tmp = File(root, ".$DONE.${UUID.randomUUID()}.tmp")
        try {
            Files.write(tmp, stamp.toByteArray(Charsets.UTF_8))
            moveAtomic(tmp, done)
        } catch (_: IOException) {
            tmp.delete()
        }
    }

    private fun extractFile(context: Context, root: File, clean: String): File? {
        existingRegularUnder(root, clean)?.let { return it }
        val target = File(root, clean)
        if (java.nio.file.Files.exists(target.toPath(), LinkOption.NOFOLLOW_LINKS)) return null
        if (!ancestorsAreRealDirs(root, clean)) return null
        val stream = try { context.assets.open("app/$clean") } catch (_: IOException) { return null }
        stream.use { input ->
            val dir = synchronized(lock) { safeParentLocked(root, clean) } ?: return null
            val tmp = File(dir, ".${target.name}.${UUID.randomUUID()}.tmp")
            try {
                Files.output(tmp).use { out -> input.copyTo(out) }
                synchronized(lock) {
                    existingRegularUnder(root, clean)?.let { tmp.delete(); return it }
                    if (java.nio.file.Files.exists(target.toPath(), LinkOption.NOFOLLOW_LINKS)) {
                        tmp.delete()
                        return null
                    }
                    moveAtomic(tmp, target)
                }
            } catch (_: IOException) {
                tmp.delete()
                return null
            }
        }
        return existingRegularUnder(root, clean)
    }

    private fun extractTree(context: Context, root: File, cleanDir: String): Boolean {
        val names = try { context.assets.list("app/$cleanDir") } catch (_: IOException) { null } ?: return false
        if (names.isEmpty()) return false
        var any = false
        for (name in names) {
            if (name.isEmpty() || name == "." || name == ".." || '/' in name || '\\' in name || '\u0000' in name) continue
            val child = "$cleanDir/$name"
            val sub = try { context.assets.list("app/$child") } catch (_: IOException) { null }
            if (!sub.isNullOrEmpty()) {
                if (extractTree(context, root, child)) any = true
            } else {
                if (extractFile(context, root, child) != null) any = true
            }
        }
        return any
    }

    private fun normalizeRelative(raw: String): String? {
        if (raw.isEmpty() || '\u0000' in raw || '\\' in raw || ':' in raw) return null
        val parts = ArrayList<String>()
        for (segment in raw.trimStart('/').split('/')) {
            when (segment) {
                "", "." -> {}
                ".." -> if (parts.isEmpty()) return null else parts.removeAt(parts.lastIndex)
                else -> parts.add(segment)
            }
        }
        if (parts.isEmpty() || parts[0] == DONE) return null
        return parts.joinToString("/")
    }

    private fun ancestorsAreRealDirs(root: File, clean: String): Boolean {
        val rootPath = root.toPath()
        if (java.nio.file.Files.exists(rootPath, LinkOption.NOFOLLOW_LINKS) &&
            !java.nio.file.Files.isDirectory(rootPath, LinkOption.NOFOLLOW_LINKS)) return false
        val segments = clean.split('/')
        var current = root
        for (i in 0 until segments.lastIndex) {
            current = File(current, segments[i])
            val p = current.toPath()
            if (java.nio.file.Files.exists(p, LinkOption.NOFOLLOW_LINKS) &&
                !java.nio.file.Files.isDirectory(p, LinkOption.NOFOLLOW_LINKS)) return false
        }
        return true
    }

    private fun existingRegularUnder(root: File, clean: String): File? {
        if (!ancestorsAreRealDirs(root, clean)) return null
        val target = File(root, clean)
        if (!Files.regular(target)) return null
        return if (under(target, root)) target.canonicalFile else null
    }

    private fun existingDirUnder(root: File, clean: String): File? {
        if (!ancestorsAreRealDirs(root, clean)) return null
        val target = File(root, clean)
        if (!java.nio.file.Files.isDirectory(target.toPath(), LinkOption.NOFOLLOW_LINKS)) return null
        return if (under(target, root)) target.canonicalFile else null
    }

    private fun safeParentLocked(root: File, clean: String): File? {
        val rootPath = root.toPath()
        if (java.nio.file.Files.exists(rootPath, LinkOption.NOFOLLOW_LINKS)) {
            if (!java.nio.file.Files.isDirectory(rootPath, LinkOption.NOFOLLOW_LINKS)) return null
        } else if (!root.mkdirs() && !java.nio.file.Files.isDirectory(rootPath, LinkOption.NOFOLLOW_LINKS)) {
            return null
        }
        val rootCanonical = try { root.canonicalFile } catch (_: IOException) { return null }
        val segments = clean.split('/')
        var current = root
        for (i in 0 until segments.lastIndex) {
            current = File(current, segments[i])
            val p = current.toPath()
            if (java.nio.file.Files.exists(p, LinkOption.NOFOLLOW_LINKS)) {
                if (!java.nio.file.Files.isDirectory(p, LinkOption.NOFOLLOW_LINKS)) return null
            } else if (!current.mkdir() && !java.nio.file.Files.isDirectory(p, LinkOption.NOFOLLOW_LINKS)) {
                return null
            }
        }
        val parentCanonical = try { current.canonicalFile } catch (_: IOException) { return null }
        val base = rootCanonical.path.trimEnd(File.separatorChar)
        return if (parentCanonical.path == base || parentCanonical.path.startsWith(base + File.separator)) current else null
    }

    private fun moveAtomic(source: File, target: File) {
        try {
            java.nio.file.Files.move(source.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING)
        } catch (_: AtomicMoveNotSupportedException) {
            java.nio.file.Files.move(source.toPath(), target.toPath(), StandardCopyOption.REPLACE_EXISTING)
        }
    }

    private fun sameFile(a: File, b: File): Boolean = try {
        a.canonicalFile == b.canonicalFile
    } catch (_: IOException) {
        a.absoluteFile == b.absoluteFile
    }

    private fun under(file: File, root: File): Boolean = try {
        val base = root.canonicalPath
        file.canonicalPath.startsWith(base.trimEnd(File.separatorChar) + File.separator)
    } catch (_: IOException) {
        false
    }
}

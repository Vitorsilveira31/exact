package exact.android.images

import java.io.File
import java.io.RandomAccessFile
import java.nio.file.Files

/**
 * Reads `app:/` names and loads their images against a temporary app whose storage directory
 * is reached through a link, as `/data/user/0` reaches `/data/data`. `main` runs every case
 * against [AppFiles] and [AppImages], then against each seeded copy named in its arguments,
 * which the runner compiled into a package of that name and which must each fail a case.
 */
object AppFilesTest {
    /** The file and image readers compiled into [pkg], reading the storage at [files] and [caches]. */
    private class Copy(private val pkg: String, files: File, caches: File) {
        private val appFiles: Any = Class.forName("$pkg.AppFiles").getField("Companion").get(null).let {
            it.javaClass.getMethod("forApp", File::class.java, File::class.java).invoke(it, files, caches)
        }

        fun path(url: String) = call(appFiles, "path", url)
        fun target(url: String) = call(appFiles, "target", url)
        fun read(url: String, limit: Int) = call(images(), "read", url, limit) as ByteArray?

        /** A fresh image holder keyed by URL, whose decode is the file's first byte. */
        fun images(now: () -> Long = System::currentTimeMillis): Any {
            val urlOf = { url: String -> url }
            return Class.forName("$pkg.AppImages").constructors.single { it.parameterCount == 3 }
                .newInstance(appFiles, now, urlOf)
        }
    }

    private fun call(target: Any, name: String, vararg args: Any?): Any? =
        target.javaClass.methods.single { it.name == name }.invoke(target, *args)

    private fun failures(pkg: String): List<String> {
        val top = Files.createTempDirectory("exact-app-files").toFile()
        try {
            val real = File(top, "real").apply { mkdirs() }
            val alias = File(top, "alias")
            Files.createSymbolicLink(alias.toPath(), real.toPath())
            val data = File(alias, "files/data")
            val cache = File(alias, "cache/cache")
            val tmp = File(alias, "cache/tmp")
            for (dir in listOf(data, cache, tmp, File(data, "sub"), File(top, "outside"))) dir.mkdirs()
            File(data, "a.png").writeBytes(byteArrayOf(1))
            File(data, "sub/b.png").writeBytes(byteArrayOf(2))
            File(data, "sub\\b.png").writeBytes(byteArrayOf(2))
            File(cache, "c.png").writeBytes(byteArrayOf(3))
            File(tmp, "d.png").writeBytes(byteArrayOf(4))
            File(data, "a%20b.png").writeBytes(byteArrayOf(5))
            File(data, "empty.png").writeBytes(ByteArray(0))
            File(data, "big.png").writeBytes(ByteArray(9))
            File(top, "secret.png").writeBytes(byteArrayOf(6))
            File(top, "outside/x.png").writeBytes(byteArrayOf(7))
            Files.createSymbolicLink(File(data, "alias.png").toPath(), File(data, "a.png").toPath())
            Files.createSymbolicLink(File(data, "out.png").toPath(), File(top, "secret.png").toPath())
            Files.createSymbolicLink(File(data, "linked").toPath(), File(top, "outside").toPath())
            Files.createSymbolicLink(File(data, "inner").toPath(), File(data, "sub").toPath())

            val copy = Copy(pkg, File(alias, "files"), File(alias, "cache"))
            val shown = mapOf(
                "app:/data/a.png" to 1, "app:/data/sub/b.png" to 2,
                "app:/cache/c.png" to 3, "app:/tmp/d.png" to 4,
            )
            // Java's file API refuses a NUL itself, so no seed removes the check for one.
            val refused = listOf(
                "app:/", "app:/data", "app:/data/", "app://data/a.png", "app:/unknown/a.png",
                "app:/../secret.png", "app:/data/../../../secret.png", "app:/data/sub/../a.png",
                "app:/data/%2e%2e/a.png", "app:/data/a%20b.png", "app:/data/sub/..", "app:/data/./a.png",
                "app:/data//a.png", "app:/data/sub\\b.png", "app:/data/a.png\u0000", "app:/data/sub",
                "app:/data/missing.png", "app:/data/empty.png", "app:/data/big.png", "app:/data/alias.png",
                "app:/data/out.png", "app:/data/linked/x.png", "app:/data/inner/b.png", "app:/files/data/a.png",
                "/data/a.png", "data/a.png",
            )
            val out = ArrayList<String>()
            for ((url, byte) in shown) {
                val bytes = copy.read(url, 8)
                if (bytes == null || !bytes.contentEquals(byteArrayOf(byte.toByte()))) out.add("not shown: $url")
            }
            for (url in refused) {
                if (copy.read(url, 8) != null) out.add("not refused: $url")
            }
            // A video plays from the path, so only an image has a size limit.
            for (url in refused - listOf("app:/data/empty.png", "app:/data/big.png")) {
                if (copy.path(url) != null) out.add("path not refused: $url")
            }
            if (copy.path("app:/data/big.png") == null) out.add("no path: app:/data/big.png")

            Files.createSymbolicLink(File(data, "gone").toPath(), File(top, "outside/gone").toPath())
            for (url in refused - listOf("app:/data/missing.png", "app:/data/empty.png", "app:/data/big.png") + "app:/data/gone") {
                if (copy.target(url) != null) out.add("written: $url")
            }
            for ((url, file) in mapOf("app:/data/new/deep/a.png" to "new/deep/a.png", "app:/data/a.png" to "a.png")) {
                if (copy.target(url) != File(data, file).toPath().parent.toRealPath().resolve("a.png")) out.add("not written: $url")
            }

            var clock: Long? = null
            val images = copy.images { clock ?: System.currentTimeMillis() }
            val load = { url: String ->
                call(images, "load", url, 8, { true }, { _: Byte -> }, { bytes: ByteArray -> bytes[0] }) as Boolean
            }
            val held = { url: String -> call(images, "get", url) }
            val wanted = { url: String -> call(images, "wanted", url) as Boolean }
            val sync = { urls: Set<String> -> call(images, "sync", urls) }
            // The app replaces a shown file; the image shows the new bytes once it mounts again.
            val a = "app:/data/a.png"
            if (!load(a) || held(a) != 1.toByte()) out.add("not loaded: $a")
            File(data, "a.png").writeBytes(byteArrayOf(9))
            sync(emptySet())
            if (held(a) != null) out.add("held after its image went: $a")
            sync(setOf(a))
            if (!wanted(a) || !load(a) || held(a) != 9.toByte()) out.add("not reloaded: $a")
            // The last image leaves while the worker is decoding. A later mount must read again.
            val retired = "app:/data/sub/b.png"
            sync(setOf(retired))
            var current = true
            val decode = { bytes: ByteArray ->
                current = false
                sync(emptySet())
                bytes[0]
            }
            call(images, "load", retired, 8, { current }, { _: Byte -> }, decode)
            sync(setOf(retired))
            if (!wanted(retired) || held(retired) != null) out.add("cancelled decode was kept: $retired")
            // The app writes a file after its image mounts; the next count of images reads it.
            val late = "app:/data/late.png"
            if (load(late) || wanted(late)) out.add("a miss is read again before the next count")
            File(data, "late.png").writeBytes(byteArrayOf(8))
            sync(setOf(late))
            if (!wanted(late) || !load(late) || held(late) != 8.toByte()) out.add("not shown once written: $late")

            // A later image has its decode back only while the file is the one that was read.
            val kept = "app:/data/folder/kept.png"
            val folder = File(data, "folder").apply { mkdirs() }
            val file = File(folder, "kept.png")
            var own: Any? = null
            val back = { call(images, "back", kept, own ?: Any()) as Boolean && held(kept) === own }
            fun remount(decode: (ByteArray) -> Any = { Any() }): Boolean {
                sync(emptySet())
                own = null
                call(images, "load", kept, 8, { true }, { image: Any -> own = image }, decode)
                sync(emptySet())
                return own != null
            }
            fun write(byte: Byte) = RandomAccessFile(file, "rw").use { it.write(byte.toInt()) }
            write(1)
            clock = file.lastModified() / 1000 * 1000 + 1000
            if (remount()) out.add("kept a file whose next write could share its times")
            clock = file.lastModified() + 3_600_000
            if (!remount() || !back()) out.add("an unchanged file did not come back")
            val first = checkNotNull(own)
            if (!remount() || call(images, "back", kept, first) as Boolean) out.add("a decode came back under another")
            call(images, "forget", kept, first)
            if (!back()) out.add("the end of an older decode took the new one along")
            Thread.sleep(20) // The next write moves the times of the test machine's volume.
            val written = file.lastModified()
            write(2)
            file.setLastModified(written)
            sync(emptySet())
            if (back()) out.add("a rewritten file came back")
            Thread.sleep(20)
            if (remount { Any().also { write(3) } }) out.add("kept a file written during the read")
            if (!remount()) out.add("a settled file was not kept")
            val aside = File(data, "aside")
            Files.move(folder.toPath(), aside.toPath())
            Files.createSymbolicLink(folder.toPath(), aside.toPath())
            if (back()) out.add("a decode came back through a link")
            Files.delete(folder.toPath())
            Files.move(aside.toPath(), folder.toPath())
            call(images, "forget", kept, own)
            if (back()) out.add("a forgotten file came back")
            return out
        } finally {
            top.deleteRecursively()
        }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val real = failures("exact.android.images")
        check(real.isEmpty()) { "AppFiles: $real" }
        for (seed in args) {
            check(failures("exact.android.images.$seed").isNotEmpty()) { "seeded $seed: every case passed" }
        }
        println("AppFilesTest passed; refused ${args.size} seeds")
    }
}

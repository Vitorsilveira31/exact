package exact.local.gallery

import android.content.Context
import exact.android.ExactModuleContext
import java.io.RandomAccessFile
import java.nio.file.Files
import java.util.Base64

suspend fun main() {
    val root = Files.createTempDirectory("gallery").toFile()
    try {
        val app = Context(root)
        val store = app.contentResolver
        val context = ExactModuleContext(app)
        val data = root.resolve("data").apply { mkdir() }
        val png = Base64.getDecoder().decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=")
        val original = data.resolve("edit.png").apply { writeBytes(png) }
        root.resolve("outside").writeBytes(png)
        data.resolve("bad").writeText("bad")
        RandomAccessFile(data.resolve("large"), "rw").use {
            it.write(png)
            it.setLength((32L shl 20) + 1)
        }
        Files.createSymbolicLink(data.resolve("link").toPath(), original.toPath())
        Files.createSymbolicLink(data.resolve("folder").toPath(), root.toPath())
        suspend fun expect(path: String, expected: String) {
            val actual = saveImage(context, "app:/$path")
            check(actual == expected) { "$path returned $actual, expected $expected" }
        }
        for (path in listOf("outside", "data/../outside", "data/link", "data/folder/outside", "data/bad", "data/large")) {
            expect(path, "failed")
        }
        check(store.inserted == 0)
        store.refuse = true
        expect("data/edit.png", "refused")
        store.refuse = false
        store.failWrite = true
        expect("data/edit.png", "failed")
        check(store.deleted == 1 && !store.pending && store.saved.isEmpty())
        store.failWrite = false
        expect("data/edit.png", "saved")
        check(!store.pending && store.saved.single().contentEquals(png))
        check(original.readBytes().contentEquals(png))
        store.failWrite = true
        store.failDelete = true
        expect("data/edit.png", "failed")
        check(store.deleted == 2)
        println("GalleryTest passed")
    } finally {
        root.deleteRecursively()
    }
}

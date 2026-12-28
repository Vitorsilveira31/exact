package exact.modules.exact_photos

import android.content.Clip
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.ext.SdkExtensions
import android.provider.MediaStore
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import java.io.File
import java.io.InputStream
import java.util.concurrent.CompletableFuture
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.coroutines.*

data class PhotoAsset(val id: String, val kind: String, val path: String?)

fun main() {
    val app = Context()
    val host = ExactModuleContext(app)
    val photo = "content://media/external/images/media/1"
    val video = "content://media/external/video/media/2"
    val resolver = app.contentResolver
    val normal = resolver.stream
    fun pick(vararg paths: String): CompletableFuture<Result<List<PhotoAsset>>> {
        host.choice = if (paths.isEmpty()) null else Intent("result").apply {
            clipData = Clip(paths.map(::Uri))
        }
        val future = CompletableFuture<Result<List<PhotoAsset>>>()
        suspend { pickMedia(host) }.startCoroutine(Continuation(EmptyCoroutineContext) { future.complete(it) })
        return future
    }
    fun <T> CompletableFuture<T>.await() = get(5, TimeUnit.SECONDS)
    val failures = mutableListOf<String>()
    fun expect(ok: Boolean, label: String) {
        if (!ok) failures.add(label)
    }
    try {
        library(::expect)
        expect((pick().await().exceptionOrNull() as? ExactCallFailure)?.code == "Cancelled", "cancel")
        val pair = pick(photo, video).await().getOrThrow()
        expect(pair.map { it.kind } == listOf("image", "video"), "mixed")
        val tmp = File(app.cacheDir, "tmp")
        val copies = pair.map { File(tmp, it.id.removePrefix("app:/tmp/")) }
        expect(pair.all { it.id.startsWith("app:/tmp/") } &&
            copies.map { it.readText() } == listOf(photo, video), "copies")
        for (route in listOf("picker", "picker_get_content")) {
            expect(pick("content://media/$route/10/cloud.example/media/photo_72").await().isSuccess, route)
        }
        for (bad in listOf("file:///private", "content://dev.example.files/private")) {
            expect(pick(bad).await().isFailure, bad)
        }
        resolver.stream = { object : InputStream() {
            var left = 50 * 1024 * 1024 + 1
            override fun read() = error("expected bulk read")
            override fun read(bytes: ByteArray, off: Int, len: Int): Int {
                if (left == 0) return -1
                return minOf(left, len).also { left -= it }
            }
        } }
        val before = tmp.list()!!.toSet()
        val oversized = pick(photo).await().exceptionOrNull()
        expect((oversized as? ExactCallFailure)?.code == "TooLarge" && tmp.list()!!.toSet() == before, "limit")
        resolver.stream = normal
        val pm = app.packageManager
        pm.picker = false
        pick().await()
        expect(host.action == Intent.ACTION_PICK, "fallback")
        pm.gallery = false
        expect((pick().await().exceptionOrNull() as? ExactCallFailure)?.code == "Unavailable", "unavailable")
        pm.gallery = true
        pm.picker = true
        Build.VERSION.SDK_INT = 30
        for (version in 1..2) {
            SdkExtensions.version = version
            pick().await()
            expect(host.action == (if (version == 1) Intent.ACTION_PICK else MediaStore.ACTION_PICK_IMAGES), "extension $version")
        }
        val reading = CountDownLatch(1)
        val release = CountDownLatch(1)
        val interrupted = CountDownLatch(1)
        resolver.stream = { object : InputStream() {
            override fun read(): Int {
                reading.countDown()
                try {
                    release.await(5, TimeUnit.SECONDS)
                } catch (e: InterruptedException) {
                    interrupted.countDown()
                    release.await(5, TimeUnit.SECONDS)
                }
                return -1
            }
        } }
        val old = pick(photo)
        check(reading.await(5, TimeUnit.SECONDS))
        host.stop()
        resolver.stream = normal
        val retry = pick(video)
        expect(!retry.isDone, "retry waits")
        release.countDown()
        expect((old.await().exceptionOrNull() as? ExactCallFailure)?.code == "Cancelled", "stop")
        expect(retry.await().isSuccess, "retry succeeds")
        expect(interrupted.count == 0L, "interrupt")
        expect(copies.all { it.exists() }, "retained")
        host.service!!.close()
        expect(tmp.list()!!.isEmpty(), "cleanup")
        check(failures.isEmpty()) { failures.joinToString() }
    } finally {
        host.service?.close()
        app.cacheDir.deleteRecursively()
    }
}

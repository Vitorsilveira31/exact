package exact.local.supabase

import android.app.Activity
import android.content.Intent
import android.os.Build
import android.provider.MediaStore
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import exact.android.ExactModuleContext
import java.io.File
import java.io.RandomAccessFile
import java.security.KeyStore
import java.util.concurrent.Executors
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import kotlin.coroutines.suspendCoroutine

private const val PROJECT = "replace-with-project-ref"
private const val PUBLISHABLE_KEY = "replace-with-publishable-key"

private fun sessionKey(create: Boolean): SecretKey {
    val alias = "supabase-$PROJECT"
    val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
    store.getKey(alias, null)?.let { return it as SecretKey }
    check(create)
    val purposes = KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT
    val spec = KeyGenParameterSpec.Builder(alias, purposes)
        .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
        .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
        .setKeySize(256)
        .build()
    return KeyGenerator.getInstance("AES", "AndroidKeyStore").run {
        init(spec)
        generateKey()
    }
}

/** The app's modules share one worker, so this module waits for the network on a thread of its own. */
private class Background : AutoCloseable {
    private val thread = Executors.newSingleThreadExecutor()

    suspend fun <T> run(work: () -> T): T = suspendCoroutine { answer ->
        thread.execute { answer.resumeWith(runCatching(work)) }
    }

    override fun close() = thread.shutdown()
}

private suspend fun <T> ExactModuleContext.inBackground(work: () -> T): T =
    service(Background::class.java) { Background() }.run(work)

private suspend fun <T> ExactModuleContext.withSession(block: BatchSession.(Supabase) -> T): T = inBackground {
    val api = Supabase(PROJECT, PUBLISHABLE_KEY)
    val app = checkNotNull(androidContext).applicationContext
    val root = File(app.noBackupFilesDir, "supabase-$PROJECT")
    // Coordinate workers in this app and take a file lock against other processes.
    synchronized(app) {
        check(root.mkdirs() || root.isDirectory)
        RandomAccessFile(File(root, "lock"), "rw").use { lock ->
            lock.channel.lock().use {
                checkNotNull(androidContext)
                BatchSession(root, ::sessionKey, api) { System.currentTimeMillis() / 1000 }.block(api)
            }
        }
    }
}

private suspend fun <T> ExactModuleContext.request(login: String, send: Supabase.(Tokens) -> T): T =
    withSession { api -> request(login) { api.send(it) } }

private val ExactModuleContext.pickedPhotos
    get() = File(checkNotNull(androidContext).cacheDir, "supabase-photos")

suspend fun openSession(context: ExactModuleContext, createAfterSignOut: Boolean): String =
    context.withSession { open(createAfterSignOut) }

suspend fun renewSession(context: ExactModuleContext, login: String): Boolean =
    context.request(login) { true }

suspend fun linkApple(context: ExactModuleContext, login: String, idToken: String, nonce: String): Boolean =
    context.withSession { api -> link(login) { tokens, started -> api.linkApple(tokens.access, idToken, nonce, started) } }

suspend fun signOut(context: ExactModuleContext, login: String): Boolean = context.withSession {
    signOut(login).also { context.pickedPhotos.deleteRecursively() }
}

suspend fun listNotes(context: ExactModuleContext, login: String): List<Note> =
    context.request(login) { listNotes(it.access) }

suspend fun pushNotes(context: ExactModuleContext, login: String, bodies: List<String>): Boolean {
    context.request(login) { insertNotes(it.access, bodies) }
    return true
}

suspend fun updateNote(context: ExactModuleContext, login: String, note: Note): Boolean =
    context.request(login) { updateNote(it.access, note) }

suspend fun saveNotes(context: ExactModuleContext, login: String, notes: List<Note>): Boolean {
    context.request(login) { saveNotes(it.access, notes) }
    return true
}

suspend fun removeNote(context: ExactModuleContext, login: String, id: String): Boolean =
    context.request(login) { removeNote(it.access, id) }

/** An empty string if the person closed the picker. */
suspend fun choosePhoto(context: ExactModuleContext): String {
    val picker = if (Build.VERSION.SDK_INT >= 33) Intent(MediaStore.ACTION_PICK_IMAGES)
        else Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
    val result = context.present(picker.setType("image/*"))
    val photo = result.data?.data
    if (result.resultCode != Activity.RESULT_OK || photo == null) return ""
    return context.inBackground {
        val resolver = checkNotNull(context.androidContext).contentResolver
        checkNotNull(resolver.openInputStream(photo)).use { keepPhoto(context.pickedPhotos, it) }
    }
}

suspend fun uploadPhoto(context: ExactModuleContext, login: String, photo: String): Boolean {
    val picked = File(context.pickedPhotos, photoName(photo))
    context.request(login) {
        uploadPhoto(it, picked)
        picked.delete()
    }
    return true
}

suspend fun listPhotos(context: ExactModuleContext, login: String): List<String> =
    context.request(login) { listPhotos(it) }

/** An address that shows the photo for an hour to anyone who has it. */
suspend fun photoUrl(context: ExactModuleContext, login: String, photo: String): String =
    context.request(login) { photoUrl(it, photo) }

suspend fun removePhoto(context: ExactModuleContext, login: String, photo: String): Boolean =
    context.request(login) { removePhoto(it, photo) }

suspend fun summarizeNotes(context: ExactModuleContext, login: String): String =
    context.request(login) { summarizeNotes(it.access) }

suspend fun describePhoto(context: ExactModuleContext, login: String, photo: String): String =
    context.request(login) { describePhoto(it, photo) }

package exact.local.documents

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.database.ContentObserver
import android.database.Cursor
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.CancellationSignal
import android.os.ParcelFileDescriptor
import android.os.Process
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import android.system.ErrnoException
import android.system.Os
import android.system.OsConstants
import android.webkit.MimeTypeMap
import exact.android.ExactModuleContext
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileOutputStream
import java.io.InputStream
import java.io.OutputStream
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors
import kotlin.concurrent.thread
import kotlin.coroutines.Continuation
import kotlin.coroutines.suspendCoroutine

/** The longest document that one call reads into memory. */
private const val MAX_READ = 16 shl 20
private const val DATA = "app:/data/"
private const val MAX_LISTED = 10_000
private const val READ = Intent.FLAG_GRANT_READ_URI_PERMISSION
private const val WRITE = Intent.FLAG_GRANT_WRITE_URI_PERMISSION
private val COLUMNS = arrayOf(
    Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
    Document.COLUMN_FLAGS, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED,
)

/**
 * `types` takes MIME types and file name endings such as ".md". An empty list allows every file. Each picker
 * opens in `startIn`, a chosen folder or the folder of a chosen document, for as long as the app can reach it.
 */
suspend fun openDocuments(
    context: ExactModuleContext, types: List<String>, multiple: Boolean, startIn: String? = null,
): List<ChosenDocument> {
    val mimes = types.map { type ->
        if (!type.startsWith(".")) type
        else MimeTypeMap.getSingleton().getMimeTypeFromExtension(type.drop(1).lowercase()) ?: "*/*"
    }.distinct()
    val request = Intent(Intent.ACTION_OPEN_DOCUMENT)
        .addCategory(Intent.CATEGORY_OPENABLE)
        .setType(mimes.singleOrNull() ?: "*/*")
        .putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multiple)
    if (mimes.size > 1 && "*/*" !in mimes) request.putExtra(Intent.EXTRA_MIME_TYPES, mimes.toTypedArray())
    return context.choose(request, startIn)
}

suspend fun openFolder(context: ExactModuleContext, startIn: String? = null): List<ChosenDocument> =
    context.choose(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), startIn)

suspend fun createDocument(
    context: ExactModuleContext, name: String, mime: String, startIn: String? = null,
): List<ChosenDocument> = context.choose(
    Intent(Intent.ACTION_CREATE_DOCUMENT)
        .addCategory(Intent.CATEGORY_OPENABLE)
        .setType(mime)
        .putExtra(Intent.EXTRA_TITLE, name),
    startIn,
)

suspend fun describeDocument(context: ExactModuleContext, id: String): ChosenDocument =
    context.work(id) { describe(Uri.parse(id)) }

suspend fun readText(context: ExactModuleContext, id: String): String =
    // A lossy decoding would damage the file at the next write.
    readBytes(context, id).decodeToString(throwOnInvalidSequence = true)

suspend fun writeText(context: ExactModuleContext, id: String, text: String): Boolean =
    writeBytes(context, id, text.encodeToByteArray())

suspend fun readBytes(context: ExactModuleContext, id: String): ByteArray = context.read(id) { input, known ->
    // A pipe has no size.
    val size = known.coerceAtLeast(0)
    checkLength(size)
    val out = ByteArrayOutputStream(size.toInt())
    val part = ByteArray(64 shl 10)
    while (true) {
        val count = input.read(part)
        if (count < 0) break
        checkLength(out.size() + count.toLong())
        out.write(part, 0, count)
    }
    out.toByteArray()
}

private fun checkLength(length: Long) = check(length <= MAX_READ) { "The document is longer than 16 MiB" }

suspend fun writeBytes(context: ExactModuleContext, id: String, data: ByteArray): Boolean =
    context.work(id) { write(id) { it.write(data) } }

/**
 * Copies a document of any length to the app's file `path`, such as "app:/data/import.mp4". The file changes
 * only once the whole document is there.
 */
suspend fun importDocument(context: ExactModuleContext, id: String, path: String): Boolean {
    val app = checkNotNull(context.androidContext)
    val file = app.dataFile(path)
    return context.read(id) { input, _ ->
        check(file.parentFile!!.run { mkdirs() || isDirectory } && !file.isDirectory) { "Cannot save a file at $path" }
        // Android can count the cache as other storage, which a file cannot be renamed out of.
        val folder = File(app.filesDir, "exact-documents").apply { mkdirs() }
        val mine = "document-${Process.myPid()}-"
        // What the app left when it ended during a copy.
        folder.listFiles()?.forEach { if (!it.name.startsWith(mine)) it.delete() }
        val copy = File.createTempFile(mine, null, folder)
        try {
            copy.outputStream().use { output ->
                input.copyTo(output)
                output.fd.sync()
            }
            check(copy.renameTo(file)) { "Cannot save a file at $path" }
        } finally {
            copy.delete()
        }
        true
    }
}

/** Replaces a document with the app's file `path`, of any length. */
suspend fun exportDocument(context: ExactModuleContext, id: String, path: String): Boolean {
    val app = checkNotNull(context.androidContext)
    return context.work(id) {
        // Opened first, because opening the document empties it.
        app.dataFile(path).inputStream().use { input -> write(id) { input.copyTo(it) } }
    }
}

/** Refuses a name that would lead out of `app:/data/`, or that a request could not send. */
private fun Context.dataFile(path: String): File {
    val names = path.removePrefix(DATA).split('/')
    val file = names.fold(File(filesDir, "data").canonicalFile, ::File)
    val plain = path.startsWith(DATA) && names.none { it in setOf("", ".", "..") } && path.none { it in "%\\\u0000" }
    // A link has another canonical path.
    if (!plain || file.canonicalFile != file) throw SecurityException("The path is not a file in $DATA")
    return file
}

/** `use` gets the length that the provider knows, or a negative number. */
private suspend fun <T> ExactModuleContext.read(id: String, use: (InputStream, Long) -> T): T {
    val stop = CancellationSignal()
    onStop(stop::cancel)
    return work(id) {
        val file = checkNotNull(resolver.openFileDescriptor(allowed(id), "r", stop))
        // A cloud provider can hold a pipe open without sending anything.
        stop.setOnCancelListener { runCatching(file::close) }
        // This stream reports a provider that ends its pipe with an error.
        ParcelFileDescriptor.AutoCloseInputStream(file).use { use(it, file.statSize) }
    }
}

/** A write that has started goes on when the page that asked for it closes. */
private fun Documents.write(id: String, fill: (OutputStream) -> Unit): Boolean {
    val file = checkNotNull(resolver.openFileDescriptor(allowed(id), "wt"))
    file.use {
        fill(FileOutputStream(file.fileDescriptor))
        try {
            Os.fsync(file.fileDescriptor)
        } catch (error: ErrnoException) {
            // A pipe cannot sync. Any other error means that the text may be lost.
            if (error.errno != OsConstants.EINVAL && error.errno != OsConstants.ESPIPE) throw error
        }
    }
    // Closing reads what the provider has said about the bytes so far. This throws if it refused them.
    file.checkError()
    return true
}

suspend fun listFolder(context: ExactModuleContext, id: String): FolderListing = context.work(id) {
    val folder = allowed(id)
    val writable = writable(folder)
    checkNotNull(resolver.query(children(folder), COLUMNS, Bundle.EMPTY, null)).use { rows ->
        // Counted here, because a provider need not know the count before it has read the folder.
        val found = ArrayList<ChosenDocument>()
        val ids = rows.getColumnIndexOrThrow(Document.COLUMN_DOCUMENT_ID)
        while (rows.moveToNext()) {
            check(found.size < MAX_LISTED) { "The folder holds more than $MAX_LISTED documents" }
            val child = DocumentsContract.buildDocumentUriUsingTree(folder, rows.getString(ids))
            found.add(rows.document(child, writable))
        }
        FolderListing(
            documents = found.sortedWith(compareBy(String.CASE_INSENSITIVE_ORDER) { it.name }),
            loading = rows.extras?.getBoolean(DocumentsContract.EXTRA_LOADING) == true,
        )
    }
}

suspend fun addDocument(context: ExactModuleContext, folder: String, name: String, mime: String): ChosenDocument =
    context.work(folder) {
        describe(checkNotNull(DocumentsContract.createDocument(resolver, allowed(folder), mime, name)))
    }

suspend fun addFolder(context: ExactModuleContext, folder: String, name: String): ChosenDocument =
    addDocument(context, folder, name, Document.MIME_TYPE_DIR)

/** A provider can give a renamed document another ID. */
suspend fun renameDocument(context: ExactModuleContext, id: String, name: String): ChosenDocument = context.work(id) {
    val old = allowed(id)
    val picked = root(old) == old
    check(!picked || !DocumentsContract.isTreeUri(old)) { "Only a document in a chosen folder, or a chosen file, can be renamed" }
    val kept = old in persisted()
    val renamed = DocumentsContract.renameDocument(resolver, old, name) ?: old
    if (picked && renamed != old) {
        chosen.add(renamed)
        // The provider passes on the grant but not that the app kept it.
        if (kept) synchronized(resolver) {
            runCatching { resolver.releasePersistableUriPermission(old, READ or WRITE) }
            keep(renamed)
        }
        chosen.remove(old)
    }
    describe(renamed)
}

/** Removes a document of a chosen folder. The person's own choice stays. */
suspend fun removeDocument(context: ExactModuleContext, id: String): Boolean = context.work(id) {
    val document = allowed(id)
    check(root(document) != document) { "Only a document in a chosen folder can be removed" }
    DocumentsContract.deleteDocument(resolver, document)
}

/** Answers "kept", "full" or "refused". */
suspend fun keepDocument(context: ExactModuleContext, id: String): String = context.work(id) { keep(whole(id)) }

suspend fun keptDocuments(context: ExactModuleContext): List<ChosenDocument> =
    context.work("kept") { persisted().map(::describe) }

suspend fun forgetDocument(context: ExactModuleContext, id: String): Boolean = context.work(id) {
    val document = whole(id)
    (document in persisted()).also { if (it) resolver.releasePersistableUriPermission(grant(document), READ or WRITE) }
}

/** Counts the changes that the provider reports. Many providers report none. */
suspend fun documentChanges(context: ExactModuleContext, id: String, emit: suspend (Long) -> Unit): Long {
    val changes = Changes()
    val stop = context.work(id) {
        val document = allowed(id)
        val watched = if (describe(document).folder) children(document) else document
        // The app would end with a provider that ends, if the client were a stable one.
        val client = checkNotNull(resolver.acquireUnstableContentProviderClient(watched))
        // Local storage watches a folder for as long as one of its cursors is open.
        val rows = try {
            checkNotNull(client.query(watched, COLUMNS, Bundle.EMPTY, null))
        } catch (error: Exception) {
            client.close()
            throw error
        }
        rows.registerContentObserver(changes)
        val stop = {
            // A page closes on the main thread, and a slow provider must not hold that up.
            if (changes.end()) thread {
                // This also ends the observer.
                runCatching(rows::close)
                client.close()
            }
        }
        stop
    }
    context.onStop(stop)
    try {
        var last = 0L
        while (true) {
            last = changes.next() ?: return last
            emit(last)
        }
    } finally {
        stop()
    }
}

private class Changes : ContentObserver(null) {
    private var count = 0L
    private var sent = -1L
    private var ended = false
    private var waiting: Continuation<Long?>? = null

    override fun deliverSelfNotifications() = true

    @Synchronized override fun onChange(selfChange: Boolean) {
        count++
        answer()
    }

    /** Answers whether this call ended them. */
    @Synchronized fun end(): Boolean {
        if (ended) return false
        ended = true
        answer()
        return true
    }

    suspend fun next(): Long? = suspendCoroutine { reply ->
        synchronized(this) {
            waiting = reply
            answer()
        }
    }

    private fun answer() {
        val reply = waiting ?: return
        if (!ended && sent == count) return
        waiting = null
        sent = count
        reply.resumeWith(Result.success(if (ended) null else count))
    }
}

private suspend fun ExactModuleContext.choose(request: Intent, startIn: String?): List<ChosenDocument> {
    // Without a place to start in, the picker opens where the person last used it.
    val start = startIn?.let { describeDocument(this, it) }
    // A document that is gone has no type. A virtual one has no bytes, but it is in a folder.
    if (start != null && start.mime.isNotEmpty()) {
        request.putExtra(DocumentsContract.EXTRA_INITIAL_URI, Uri.parse(start.id))
    }
    val answer = present(request)
    val data = answer.data
    if (answer.resultCode != Activity.RESULT_OK || data == null) return emptyList()
    val several = data.clipData
    val uris = if (several == null) listOfNotNull(data.data) else List(several.itemCount) {
        // An item can hold text or an intent instead.
        checkNotNull(several.getItemAt(it).uri) { "The picker returned an item that is not a document" }
    }
    return work("chosen") {
        uris.map { uri ->
            val document = if (DocumentsContract.isTreeUri(uri)) {
                DocumentsContract.buildDocumentUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri))
            } else uri
            chosen.add(document)
            describe(document)
        }
    }
}

private suspend fun <T> ExactModuleContext.work(id: String, use: Documents.() -> T): T {
    val app = checkNotNull(androidContext).applicationContext
    val documents = service(Documents::class.java) { Documents(app) }
    return suspendCoroutine { reply -> documents.post(id) { reply.resumeWith(runCatching { documents.use() }) } }
}

/**
 * The documents that the person chose in this session. Android holds the grants and the ones to keep. An ID
 * is the document's `content:` URI. An app can store it, but only a choice or a kept grant makes it work.
 */
private class Documents(private val app: Context) : AutoCloseable {
    val resolver = checkNotNull(app.contentResolver)
    val chosen: MutableSet<Uri> = ConcurrentHashMap.newKeySet()
    private val threads = Executors.newCachedThreadPool()
    private val turns = HashMap<String, ArrayDeque<() -> Unit>>()

    /** Calls for one document run in order. They do not wait for another document's slow provider. */
    fun post(id: String, work: () -> Unit) = synchronized(turns) {
        val waiting = turns[id]
        if (waiting != null) {
            waiting.add(work)
        } else {
            turns[id] = ArrayDeque()
            threads.execute { drain(id, work) }
        }
    }

    private fun drain(id: String, first: () -> Unit) {
        var work = first
        while (true) {
            work()
            work = synchronized(turns) {
                val next = turns.getValue(id).removeFirstOrNull()
                if (next == null) turns.remove(id)
                next
            } ?: return
        }
    }

    /** Saves that are under way still finish. */
    override fun close() = threads.shutdown()

    fun allowed(id: String): Uri {
        val given = Uri.parse(id)
        // Build a folder's URI again, so that nothing but the document's own ID is taken from the app.
        val document = if (DocumentsContract.isTreeUri(given)) {
            DocumentsContract.buildDocumentUriUsingTree(given, DocumentsContract.getDocumentId(given))
        } else given
        val root = root(document)
        if (root !in chosen && root !in persisted()) throw SecurityException("The person did not choose this document")
        return document
    }

    fun whole(id: String) = allowed(id).also {
        check(root(it) == it) { "Keep the chosen folder, not a document in it" }
    }

    /** What the person chose to give access to `document`: itself, or the folder that it is in. */
    fun root(document: Uri): Uri = if (!DocumentsContract.isTreeUri(document)) document
        else DocumentsContract.buildDocumentUriUsingTree(document, DocumentsContract.getTreeDocumentId(document))

    /** Android grants a folder by its tree. */
    fun grant(root: Uri): Uri = if (!DocumentsContract.isTreeUri(root)) root
        else DocumentsContract.buildTreeDocumentUri(root.authority, DocumentsContract.getTreeDocumentId(root))

    fun children(folder: Uri): Uri =
        DocumentsContract.buildChildDocumentsUriUsingTree(folder, DocumentsContract.getDocumentId(folder))

    /** The newest first. Other parts of the app can hold grants for URIs that are no documents. */
    fun persisted(): List<Uri> = resolver.persistedUriPermissions
        .sortedByDescending { it.persistedTime }
        .map { it.uri }
        .filter { it.pathSegments.firstOrNull() in setOf("tree", "document") }
        .map(::root)

    /** The sessions of an app share the resolver and the limit, so its lock keeps the count true until the grant. */
    fun keep(document: Uri): String = synchronized(resolver) {
        // Android would drop the oldest grant for one above its limit.
        val limit = if (Build.VERSION.SDK_INT >= 30) 512 else 128
        if (document !in persisted() && resolver.persistedUriPermissions.size >= limit) return@synchronized "full"
        for (mode in listOf(READ or WRITE, READ)) {
            try {
                resolver.takePersistableUriPermission(grant(document), mode)
                return@synchronized "kept"
            } catch (_: SecurityException) {
                // The provider offered less, or nothing that lasts.
            }
        }
        "refused"
    }

    fun writable(document: Uri): Boolean =
        app.checkUriPermission(document, Process.myPid(), Process.myUid(), WRITE) == PackageManager.PERMISSION_GRANTED

    fun describe(document: Uri): ChosenDocument {
        val row = try {
            val known = allowed(document.toString())
            resolver.query(known, COLUMNS, Bundle.EMPTY, null)?.use { rows ->
                if (rows.moveToFirst()) rows.document(known, writable(known)) else null
            }
        } catch (_: SecurityException) {
            null
        } catch (_: IllegalArgumentException) {
            // Providers report a document that is gone this way.
            null
        }
        return row ?: ChosenDocument(document.toString(), "", "", false, "none", null, null)
    }

    /** A provider can answer other columns than the ones asked for, in its own order. */
    private fun <T> Cursor.value(column: String, read: Cursor.(Int) -> T): T? {
        val at = getColumnIndex(column)
        return if (at < 0 || isNull(at)) null else read(at)
    }

    fun Cursor.document(uri: Uri, writable: Boolean): ChosenDocument {
        val mime = value(Document.COLUMN_MIME_TYPE, Cursor::getString).orEmpty()
        val flags = value(Document.COLUMN_FLAGS, Cursor::getInt) ?: 0
        val folder = mime == Document.MIME_TYPE_DIR
        val writes = if (folder) Document.FLAG_DIR_SUPPORTS_CREATE else Document.FLAG_SUPPORTS_WRITE
        return ChosenDocument(
            id = uri.toString(),
            name = value(Document.COLUMN_DISPLAY_NAME, Cursor::getString).orEmpty(),
            mime = mime,
            folder = folder,
            access = when {
                // A virtual document, such as an online spreadsheet, has no bytes of its own.
                flags and Document.FLAG_VIRTUAL_DOCUMENT != 0 -> "none"
                writable && flags and writes != 0 -> "readwrite"
                else -> "read"
            },
            size = if (folder) null else value(Document.COLUMN_SIZE, Cursor::getLong),
            modifiedMs = value(Document.COLUMN_LAST_MODIFIED, Cursor::getLong)?.toDouble(),
        )
    }
}

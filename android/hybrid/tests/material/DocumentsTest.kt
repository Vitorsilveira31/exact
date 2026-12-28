package exact.local.documents

import android.app.Activity
import android.content.ClipData
import android.content.ContentResolver
import android.content.Intent
import android.content.pm.ProviderInfo
import android.database.Cursor
import android.database.CursorWrapper
import android.database.MatrixCursor
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.CancellationSignal
import android.os.Looper
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import android.provider.DocumentsProvider
import exact.android.ExactActivityResult
import exact.android.ExactModuleContext
import java.io.File
import java.io.FileInputStream
import java.io.FileNotFoundException
import java.io.FileOutputStream
import java.io.IOException
import java.nio.file.Files
import java.util.concurrent.CountDownLatch
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit.SECONDS
import kotlin.concurrent.thread
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNotSame
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import org.robolectric.shadow.api.Shadow
import org.robolectric.shadows.ShadowContentResolver
import org.robolectric.shadows.ShadowParcelFileDescriptor

// The build generates these from module.contract.
data class ChosenDocument(val id: String, val name: String, val mime: String, val folder: Boolean,
    val access: String, val size: Long?, val modifiedMs: Double?)
data class FolderListing(val documents: List<ChosenDocument>, val loading: Boolean)

private const val AUTHORITY = "dev.exact.notes.documents"

/** Files in a folder, as local storage serves them: an ID is a path, so a rename changes it. */
class Shelf : DocumentsProvider() {
    lateinit var root: File
    var loading = false
    /** What this provider answers instead of the columns that a query asks for. */
    var columns: Array<String>? = null
    private var pipes = 0
    /** The bytes of this file go through a pipe, as from a cloud provider. `send` fills the pipe of a read. */
    var piped: String? = null
    var send: (File) -> Unit = {}
    val received = LinkedBlockingQueue<String>()
    /** What the provider knows of the size before it sends anything. */
    var size = -1L
    /** How the provider ends the pipe. */
    var failure: String? = null
    /** A provider that lists while it reads does not know the count, and can go on for long. */
    var counted = true
    var repeats = 0
    /** The threads that closed the cursor of a folder. */
    val closed = LinkedBlockingQueue<Thread>()

    override fun onCreate(): Boolean {
        root = File(context!!.cacheDir, "shelf").apply { deleteRecursively(); mkdirs() }
        return true
    }
    private fun file(id: String) = File(root, id).canonicalFile.also { require(it.startsWith(root.canonicalFile)) }
    private fun id(file: File) = file.relativeTo(root.canonicalFile).path
    private fun rows(names: Array<String>?, files: List<File>) = MatrixCursor(columns ?: names).apply {
        for (file in files) newRow()
            .add(Document.COLUMN_DOCUMENT_ID, id(file))
            .add(Document.COLUMN_DISPLAY_NAME, file.name)
            .add(Document.COLUMN_MIME_TYPE, if (file.isDirectory) Document.MIME_TYPE_DIR else "text/markdown")
            .add(Document.COLUMN_FLAGS, when {
                file.isDirectory -> Document.FLAG_DIR_SUPPORTS_CREATE
                file.name.endsWith(".sheet") -> Document.FLAG_VIRTUAL_DOCUMENT
                file.name.startsWith("fixed") -> 0
                else -> Document.FLAG_SUPPORTS_WRITE
            })
            .add(Document.COLUMN_SIZE, if (file.name == piped) null else file.length())
            .add(Document.COLUMN_LAST_MODIFIED, 1000L)
    }
    override fun queryRoots(names: Array<String>?): Cursor = MatrixCursor(names)
    override fun queryDocument(id: String, names: Array<String>?): Cursor {
        if (!file(id).exists()) throw FileNotFoundException(id)
        return rows(names, listOf(file(id)))
    }
    override fun queryChildDocuments(id: String, names: Array<String>?, order: String?): Cursor =
        object : CursorWrapper(rows(names, file(id).listFiles()!!.toList()).apply {
            setNotificationUri(context!!.contentResolver, DocumentsContract.buildChildDocumentsUri(AUTHORITY, id))
            if (loading) extras = Bundle().apply { putBoolean(DocumentsContract.EXTRA_LOADING, true) }
        }) {
            override fun getCount() = if (counted) super.getCount() else -1
            override fun moveToNext() = super.moveToNext() || repeats-- > 0 && super.moveToFirst()
            override fun close() { super.close(); closed.add(Thread.currentThread()) }
        }
    fun changed(id: String) =
        context!!.contentResolver.notifyChange(DocumentsContract.buildChildDocumentsUri(AUTHORITY, id), null)

    override fun isChildDocument(parent: String, child: String) = file(child).startsWith(file(parent))
    override fun openDocument(id: String, mode: String, signal: CancellationSignal?): ParcelFileDescriptor {
        if (file(id).name != piped) return ParcelFileDescriptor.open(file(id), ParcelFileDescriptor.parseMode(mode))
        // Robolectric makes a plain file of createPipe(), whose reader never waits.
        val pipe = File(root.parentFile, "pipe${pipes++}")
        check(ProcessBuilder("mkfifo", pipe.path).start().waitFor() == 0)
        val near = if (mode == "r") {
            thread { send(pipe) }
            ParcelFileDescriptor.open(pipe, ParcelFileDescriptor.MODE_READ_ONLY)
        } else {
            check(mode == "wt")
            ParcelFileDescriptor.open(pipe, ParcelFileDescriptor.MODE_READ_WRITE).also {
                val far = FileInputStream(pipe)
                thread { received.add(far.use { it.readBytes().decodeToString() }) }
            }
        }
        return object : ParcelFileDescriptor(near) {
            override fun getStatSize() = size
            override fun canDetectErrors() = true
            override fun checkError() { failure?.let { throw IOException(it) } }
        }
    }
    override fun createDocument(parent: String, mime: String, name: String): String {
        val made = File(file(parent), name)
        check(if (mime == Document.MIME_TYPE_DIR) made.mkdir() else made.createNewFile())
        return id(made)
    }
    override fun renameDocument(id: String, name: String): String {
        val next = File(file(id).parentFile, name)
        check(file(id).renameTo(next))
        return id(next)
    }
    override fun deleteDocument(id: String) = check(file(id).deleteRecursively())
}

/** Lets a test act before a grant is kept and after one is given back. */
@Implements(ContentResolver::class)
class Grants : ShadowContentResolver() {
    @Volatile var changing = {}

    @Implementation
    override fun takePersistableUriPermission(uri: Uri, mode: Int) {
        changing()
        super.takePersistableUriPermission(uri, mode)
    }

    @Implementation
    override fun releasePersistableUriPermission(uri: Uri, mode: Int) {
        super.releasePersistableUriPermission(uri, mode)
        changing()
    }
}

/** Asks the provider's descriptor for the size, as Android does. Robolectric asks the file. */
@Implements(ParcelFileDescriptor::class)
class Sized : ShadowParcelFileDescriptor() {
    private var wrapped: ParcelFileDescriptor? = null

    @Implementation
    override fun __constructor__(wrapped: ParcelFileDescriptor) {
        super.__constructor__(wrapped)
        this.wrapped = wrapped
    }

    @Implementation
    override fun getStatSize(): Long = wrapped?.statSize ?: super.getStatSize()
}

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, shadows = [Grants::class, Sized::class])
class DocumentsTest {
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    private val resolver = activity.contentResolver
    private val shelf = Robolectric.buildContentProvider(Shelf::class.java).create(ProviderInfo().apply {
        authority = AUTHORITY
        exported = true
        grantUriPermissions = true
        readPermission = "android.permission.MANAGE_DOCUMENTS"
        writePermission = readPermission
    }).get()
    private var session = ExactModuleContext()
    private val asked = mutableListOf<Intent>()
    private var answer: Intent? = null

    private fun lease() = ExactModuleContext(androidContext = activity, session = session).apply {
        launch = { asked.add(it); ExactActivityResult(if (answer == null) Activity.RESULT_CANCELED else Activity.RESULT_OK, answer) }
    }

    private fun <T> start(context: ExactModuleContext = lease(), body: suspend (ExactModuleContext) -> T): () -> Result<T> {
        val reply = LinkedBlockingQueue<Result<T>>()
        suspend { body(context) }.startCoroutine(Continuation(EmptyCoroutineContext, reply::add))
        return { checkNotNull(reply.poll(20, SECONDS)) { "No answer" } }
    }
    private fun <T> call(body: suspend (ExactModuleContext) -> T): T = start(body = body)().getOrThrow()
    private fun <T> refused(body: suspend (ExactModuleContext) -> T) = start(body = body)().exceptionOrNull()!!

    private fun file(name: String, text: String = "") = File(shelf.root, name).apply { parentFile!!.mkdirs(); writeText(text) }
    private fun single(name: String): Uri = DocumentsContract.buildDocumentUri(AUTHORITY, name)

    private fun pick(name: String): ChosenDocument {
        answer = Intent().setData(single(name))
        return call { openDocuments(it, listOf("text/*"), false) }.single()
    }
    private fun pickFolder(name: String): ChosenDocument {
        answer = Intent().setData(DocumentsContract.buildTreeDocumentUri(AUTHORITY, name))
        return call { openFolder(it) }.single()
    }

    @Test
    fun `a chosen file is read and written where it is`() {
        val note = file("note.md", "old and longer")
        val chosen = pick("note.md")
        assertEquals(listOf("note.md", "text/markdown", "readwrite"), listOf(chosen.name, chosen.mime, chosen.access))
        assertEquals(14L, chosen.size)
        assertEquals("old and longer", call { readText(it, chosen.id) })
        assertTrue(call { writeText(it, chosen.id, "né") })
        assertEquals("né", note.readText())
        // Text that is not UTF-8 fails, because saving it again would lose bytes.
        note.writeBytes(byteArrayOf(0xe9.toByte()))
        refused { readText(it, chosen.id) }
        assertArrayEquals(byteArrayOf(0xe9.toByte()), call { readBytes(it, chosen.id) })
        assertEquals("read", pick(file("fixed.md").name).access)

        note.delete()
        assertEquals("none", call { describeDocument(it, chosen.id) }.access)
        refused { readBytes(it, chosen.id) }
    }

    @Test
    fun `a picker is asked for the types and answers each choice`() {
        file("a.md"); file("b.md")
        assertEquals(emptyList<ChosenDocument>(), call { openDocuments(it, listOf("image/png", "text/plain"), true) })
        asked.single().let {
            assertEquals(Intent.ACTION_OPEN_DOCUMENT, it.action)
            assertTrue(it.hasCategory(Intent.CATEGORY_OPENABLE) && it.getBooleanExtra(Intent.EXTRA_ALLOW_MULTIPLE, false))
            assertEquals("*/*", it.type)
            assertArrayEquals(arrayOf("image/png", "text/plain"), it.getStringArrayExtra(Intent.EXTRA_MIME_TYPES))
        }
        // An ending that Android does not know cannot narrow the choice.
        call { openDocuments(it, listOf("text/plain", ".unknown-ending"), false) }
        assertEquals("*/*", asked.last().type)
        assertFalse(asked.last().hasExtra(Intent.EXTRA_MIME_TYPES))
        assertEquals(emptyList<ChosenDocument>(), call { openFolder(it) })
        assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE, asked.last().action)

        answer = Intent().apply {
            clipData = ClipData.newRawUri(null, single("a.md")).apply { addItem(ClipData.Item(single("b.md"))) }
        }
        assertEquals(listOf("a.md", "b.md"), call { openDocuments(it, emptyList(), true) }.map { it.name })

        answer = Intent().setData(single("a.md"))
        assertEquals("a.md", call { createDocument(it, "Note.md", "text/markdown") }.single().name)
        assertEquals("Note.md", asked.last().getStringExtra(Intent.EXTRA_TITLE))
        assertEquals("text/markdown", asked.last().type)
    }

    @Test
    fun `a choice with an item that is no document registers none of it`() {
        file("a.md", "a"); file("b.md", "b")
        val document = ClipData.Item(single("a.md"))
        val text = ClipData.Item("a.md")
        for (items in listOf(listOf(document, text), listOf(text, document))) {
            answer = Intent().apply {
                clipData = ClipData("", arrayOf("*/*"), items[0]).apply { addItem(items[1]) }
            }
            val error = refused { openDocuments(it, emptyList(), true) }
            assertEquals("The picker returned an item that is not a document", error.message)
            assertTrue(refused { readText(it, single("a.md").toString()) } is SecurityException)
        }

        answer = Intent().apply {
            clipData = ClipData.newRawUri(null, single("a.md")).apply { addItem(ClipData.Item(single("b.md"))) }
        }
        val chosen = call { openDocuments(it, emptyList(), true) }
        assertEquals(listOf("a", "b"), chosen.map { document -> call { readText(it, document.id) } })
    }

    @Test
    fun `a picker opens in a folder that the app can still reach`() {
        file("notes/deep/a.md"); file("notes/online.sheet"); file("secret/b.md"); file("near.md")
        val folder = pickFolder("notes")
        val (deep, online) = call { listFolder(it, folder.id) }.documents.sortedBy { it.name }
        val near = pick("near.md")
        val pickers = listOf<suspend (ExactModuleContext, String?) -> List<ChosenDocument>>(
            { context, place -> openDocuments(context, emptyList(), false, place) },
            { context, place -> openFolder(context, place) },
            { context, place -> createDocument(context, "Note.md", "text/markdown", place) },
        )
        answer = null
        fun starts(place: String?) = pickers.map { picker ->
            assertEquals(emptyList<ChosenDocument>(), call { picker(it, place) })
            @Suppress("DEPRECATION")
            asked.last().getParcelableExtra<Uri>(DocumentsContract.EXTRA_INITIAL_URI)?.toString()
        }
        for (place in listOf(folder.id, deep.id, online.id, near.id)) assertEquals(List(3) { place }, starts(place))
        assertEquals(List(3) { folder.id }, starts("${folder.id}?other=1#part"))
        val nowhere = List(3) { null }
        assertEquals(nowhere, starts(null))
        val secret = DocumentsContract.buildTreeDocumentUri(AUTHORITY, "secret")
        val stranger = DocumentsContract.buildDocumentUriUsingTree(secret, "secret").toString()
        for (place in listOf(stranger, "", "nowhere")) assertEquals(place, nowhere, starts(place))
        refused { listFolder(it, stranger) }

        File(shelf.root, "notes").deleteRecursively()
        assertEquals(nowhere, starts(folder.id))
        // After a relaunch the app has only what it kept.
        relaunch()
        assertEquals(nowhere, starts(near.id))
        refused { readText(it, near.id) }
    }

    @Test
    fun `a pipe is read to its end and a broken one fails`() {
        file("cloud.md")
        shelf.piped = "cloud.md"
        val chosen = pick("cloud.md")
        assertNull(chosen.size)
        val long = "x".repeat(300_000)
        shelf.send = { it.writeText(long) }
        assertEquals(long, call { readText(it, chosen.id) })
        shelf.failure = "offline"
        assertEquals("offline", refused { readText(it, chosen.id) }.message)
        assertEquals("offline", refused { writeText(it, chosen.id, "up") }.message)
        shelf.failure = null
        assertTrue(call { writeText(it, chosen.id, "up") })
        assertEquals(listOf("up", "up"), List(2) { shelf.received.poll(20, SECONDS) })
    }

    @Test
    fun `a folder is counted while it is read`() {
        file("notes/a.md")
        val folder = pickFolder("notes")
        shelf.counted = false
        assertEquals("a.md", call { listFolder(it, folder.id) }.documents.single().name)
        shelf.repeats = 20_000
        assertEquals("The folder holds more than 10000 documents", refused { listFolder(it, folder.id) }.message)
    }

    @Test
    fun `a document that is known to be too long is not fetched`() {
        val chosen = pick(file("cloud.md").name)
        shelf.piped = "cloud.md"
        shelf.size = (16L shl 20) + 1
        shelf.send = { it.writeText("x") }
        assertEquals("The document is longer than 16 MiB", refused { readBytes(it, chosen.id) }.message)
    }

    @Test
    fun `a long document is copied into the app and out again`() {
        val long = ByteArray(20 shl 20) { (it * 31 shr 7).toByte() }
        val chosen = pick(file("film.bin").apply { writeBytes(long) }.name)
        refused { readBytes(it, chosen.id) }
        assertTrue(call { importDocument(it, chosen.id, "app:/data/films/one.bin") })
        val copy = File(activity.filesDir, "data/films/one.bin")
        assertArrayEquals(long, copy.readBytes())
        val target = file("copy.bin", "old")
        val other = pick("copy.bin")
        assertTrue(call { exportDocument(it, other.id, "app:/data/films/one.bin") })
        assertArrayEquals(long, target.readBytes())
        // A file that is not there must not empty the document.
        refused { exportDocument(it, other.id, "app:/data/films/two.bin") }
        assertArrayEquals(long, target.readBytes())
    }

    @Test
    fun `a copy that breaks off keeps the file that was there`() {
        val kept = File(activity.filesDir, "data/cloud.md").apply { parentFile!!.mkdirs(); writeText("kept") }
        val chosen = pick(file("cloud.md").name)
        shelf.piped = "cloud.md"
        shelf.send = { it.writeText("x".repeat(300_000)) }
        shelf.failure = "offline"
        fun copies() = File(activity.filesDir, "exact-documents").listFiles()!!.toList()
        assertEquals("offline", refused { importDocument(it, chosen.id, "app:/data/cloud.md") }.message)
        assertEquals("offline", refused { exportDocument(it, chosen.id, "app:/data/cloud.md") }.message)
        assertEquals("kept", kept.readText())
        assertEquals(emptyList<File>(), copies())

        // Nobody waits for the rest of a copy once its page has closed.
        shelf.failure = null
        val begun = CountDownLatch(1)
        shelf.send = {
            FileOutputStream(it).use { out ->
                runCatching { while (true) { out.write(65); begun.countDown(); Thread.sleep(20) } }
            }
        }
        val page = lease()
        val copied = start(page) { importDocument(it, chosen.id, "app:/data/cloud.md") }
        assertTrue(begun.await(20, SECONDS))
        page.retire()
        shadowOf(Looper.getMainLooper()).idle()
        assertTrue(copied().isFailure)
        assertEquals("kept", kept.readText())
        assertEquals(emptyList<File>(), copies())
    }

    @Test
    fun `a copy does not depend on the app's cache`() {
        val chosen = pick(file("cloud.md").name)
        shelf.piped = "cloud.md"
        // Android can clear the cache at any time, and can count it as storage that no rename leaves.
        shelf.send = { pipe ->
            FileOutputStream(pipe).use { out ->
                out.write(65)
                val part = { activity.dataDir.walk().any { it.isFile && it.name.startsWith("document") } }
                repeat(500) { if (!part()) Thread.sleep(10) }
                assertTrue(part())
                activity.cacheDir.walk().filter { it.name.startsWith("document") }.forEach { it.delete() }
                out.write(66)
            }
        }
        val left = File(activity.filesDir, "exact-documents/left.tmp").apply { parentFile!!.mkdirs(); writeText("x") }
        assertTrue(call { importDocument(it, chosen.id, "app:/data/cloud.md") })
        assertEquals("AB", File(activity.filesDir, "data/cloud.md").readText())
        assertFalse("the part that an earlier run left", left.exists())
    }

    @Test
    fun `an export waits for the import of the same document`() {
        val chosen = pick(file("cloud.md").name)
        shelf.piped = "cloud.md"
        val opened = CountDownLatch(1)
        val send = CountDownLatch(1)
        shelf.send = { FileOutputStream(it).use { out -> opened.countDown(); send.await(); out.write(65) } }
        val first = start { importDocument(it, chosen.id, "app:/data/cloud.md") }
        assertTrue(opened.await(20, SECONDS))
        val second = start { exportDocument(it, chosen.id, "app:/data/cloud.md") }
        send.countDown()
        assertTrue(first().getOrThrow())
        assertTrue(second().getOrThrow())
        assertEquals("A", shelf.received.poll(20, SECONDS))
    }

    @Test
    fun `a copy stays in the app's data folder`() {
        val chosen = pick(file("note.md", "text").name)
        val data = File(activity.filesDir, "data").apply { mkdirs() }
        val outside = File(activity.filesDir, "secret").apply { writeText("secret") }
        Files.createSymbolicLink(File(data, "link").toPath(), outside.toPath())
        Files.createSymbolicLink(File(data, "up").toPath(), activity.filesDir.toPath())
        val paths = listOf("", "app:/data/", "app:/data/../secret", "app:/data//a", "app:/data/./a", "app:/data/link",
            "app:/data/up/secret", "app:/data/a%2fb", "app:/tmp/a", "app:/database/a", outside.path, "secret")
        for (path in paths) {
            assertTrue(path, refused { importDocument(it, chosen.id, path) } is SecurityException)
            assertTrue(path, refused { exportDocument(it, chosen.id, path) } is SecurityException)
        }
        assertEquals("secret", outside.readText())
        assertEquals("text", File(shelf.root, "note.md").readText())
        val secret = single(file("secret.md").name).toString()
        assertTrue(refused { importDocument(it, secret, "app:/data/a") } is SecurityException)
        assertFalse(File(data, "a").exists())
    }

    @Test
    fun `a provider can answer other columns than the ones asked for`() {
        file("notes/a.md", "text")
        shelf.columns = arrayOf(Document.COLUMN_MIME_TYPE, Document.COLUMN_FLAGS, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID)
        val folder = pickFolder("notes")
        assertEquals(listOf("notes", true, "readwrite"), listOf(folder.name, folder.folder, folder.access))
        val note = call { listFolder(it, folder.id) }.documents.single()
        assertEquals(ChosenDocument(note.id, "a.md", "text/markdown", false, "readwrite", null, null), note)
        assertEquals("text", call { readText(it, note.id) })
    }

    @Test
    fun `a slow document holds up its own calls and no other`() {
        file("cloud.md"); file("near.md", "near")
        shelf.piped = "cloud.md"
        val slow = pick("cloud.md")
        val near = pick("near.md")
        val opened = CountDownLatch(1)
        val send = CountDownLatch(1)
        shelf.send = { FileOutputStream(it).use { out -> opened.countDown(); send.await(); out.write(65) } }
        val first = start { readText(it, slow.id) }
        assertTrue(opened.await(20, SECONDS))
        val second = start { describeDocument(it, slow.id).name + "!" }
        assertEquals("near", call { readText(it, near.id) })
        send.countDown()
        assertEquals("A", first().getOrThrow())
        assertEquals("cloud.md!", second().getOrThrow())
    }

    @Test
    fun `a folder is listed and changed without leaving it`() {
        file("notes/b.md"); file("notes/A.md"); file("notes/deep/c.md", "c"); file("notes/online.sheet"); file("secret.md")
        val folder = pickFolder("notes")
        assertTrue(folder.folder && folder.access == "readwrite" && folder.size == null)
        val listing = call { listFolder(it, folder.id) }
        assertEquals(listOf("A.md", "b.md", "deep", "online.sheet"), listing.documents.map { it.name })
        assertEquals("none", listing.documents.last().access)
        assertFalse(listing.loading)
        shelf.loading = true
        assertTrue(call { listFolder(it, folder.id) }.loading)
        val deep = call { listFolder(it, listing.documents[2].id) }.documents.single()
        assertEquals("c", call { readText(it, deep.id) })

        val made = call { addDocument(it, folder.id, "new.md", "text/markdown") }
        assertTrue(call { writeText(it, made.id, "new") })
        val moved = call { renameDocument(it, made.id, "moved.md") }
        assertEquals("new", File(shelf.root, "notes/moved.md").readText())
        assertEquals("moved.md", call { describeDocument(it, moved.id) }.name)
        assertTrue(call { addFolder(it, folder.id, "more") }.folder)
        assertTrue(call { removeDocument(it, moved.id) })
        assertFalse(File(shelf.root, "notes/moved.md").exists())
        refused { removeDocument(it, folder.id) }
        refused { renameDocument(it, folder.id, "other") }
        refused { keepDocument(it, deep.id) }
        assertTrue(File(shelf.root, "notes").exists())
    }

    @Test
    fun `an app reaches nothing that the person did not choose`() {
        file("note.md"); file("secret.md", "secret"); file("notes/a.md")
        val note = pick("note.md")
        pickFolder("notes")
        val secret = single("secret.md").toString()
        val tree = DocumentsContract.buildTreeDocumentUri(AUTHORITY, "secret.md")
        val inTree = DocumentsContract.buildDocumentUriUsingTree(tree, "secret.md").toString()
        for (id in listOf(secret, inTree, "", "file:///etc/hosts")) {
            assertTrue(id, refused { readText(it, id) } is SecurityException)
            refused { writeText(it, id, "") }
            assertEquals("none", call { describeDocument(it, id) }.access)
        }
        assertEquals("secret", File(shelf.root, "secret.md").readText())
        // Another session has its own choices.
        session = ExactModuleContext()
        refused { readText(it, note.id) }
    }

    private fun relaunch() { session.close(); session = ExactModuleContext() }

    @Test
    fun `a kept document stays after a relaunch until it is forgotten`() {
        file("note.md", "kept"); file("notes/a.md", "in")
        val note = pick("note.md")
        assertEquals("kept", call { keepDocument(it, note.id) })
        val folder = pickFolder("notes")
        assertEquals("kept", call { keepDocument(it, folder.id) })
        val inside = call { listFolder(it, folder.id) }.documents.single()
        relaunch()
        assertEquals(setOf(note.id, folder.id), call(::keptDocuments).map { it.id }.toSet())
        assertEquals("kept", call { readText(it, note.id) })
        assertEquals("in", call { readText(it, inside.id) })

        // This provider names a file by its path, so the grant has to move with it.
        val renamed = call { renameDocument(it, note.id, "journal.md") }
        relaunch()
        assertEquals("kept", call { readText(it, renamed.id) })
        assertEquals(2, resolver.persistedUriPermissions.size)

        // The person can remove the file or take the grant back. The app can still forget the file.
        File(shelf.root, "journal.md").delete()
        assertEquals("none", call(::keptDocuments).single { it.id == renamed.id }.access)
        assertTrue(call { forgetDocument(it, renamed.id) })
        refused { forgetDocument(it, renamed.id) }
        resolver.releasePersistableUriPermission(DocumentsContract.buildTreeDocumentUri(AUTHORITY, "notes"), 3)
        assertEquals("none", call { describeDocument(it, inside.id) }.access)
        assertEquals(emptyList<ChosenDocument>(), call(::keptDocuments))
    }

    @Test
    fun `a full list refuses a new document and drops none`() {
        val limit = if (Build.VERSION.SDK_INT >= 30) 512 else 128
        for (i in 1..limit) resolver.takePersistableUriPermission(single("old$i"), 1)
        file("note.md")
        val note = pick("note.md")
        assertEquals("full", call { keepDocument(it, note.id) })
        assertEquals(limit, resolver.persistedUriPermissions.size)
        resolver.releasePersistableUriPermission(single("old1"), 1)
        assertEquals("kept", call { keepDocument(it, note.id) })
        assertEquals("kept", call { keepDocument(it, note.id) })
    }

    @Test
    fun `no other document takes the last place meanwhile`() {
        val limit = if (Build.VERSION.SDK_INT >= 30) 512 else 128
        for (i in 1 until limit) resolver.takePersistableUriPermission(single("old$i"), 1)
        val mine = pick(file("mine.md").name)
        val other = pick(file("other.md").name)
        val grants = Shadow.extract<Grants>(activity.applicationContext.contentResolver)
        val answers = LinkedBlockingQueue<String>()
        fun meanwhile() {
            grants.changing = {
                grants.changing = {}
                start { answers.add(keepDocument(it, other.id)) }
                val end = System.nanoTime() + SECONDS.toNanos(20)
                while (answers.isEmpty() && !waits()) {
                    check(System.nanoTime() < end) { "The other call neither ended nor waited" }
                    Thread.sleep(50)
                }
            }
        }
        meanwhile()
        assertEquals("kept", call { keepDocument(it, mine.id) })
        assertEquals("full", answers.poll(20, SECONDS))
        // A renamed file gives its place back before it takes it again.
        meanwhile()
        val renamed = call { renameDocument(it, mine.id, "renamed.md") }
        assertEquals("full", answers.poll(20, SECONDS))
        assertTrue(resolver.persistedUriPermissions.any { it.uri.toString() == renamed.id })
        assertEquals(limit, resolver.persistedUriPermissions.size)
    }

    private fun waits() = Thread.getAllStackTraces().any { (thread, calls) ->
        thread.state == Thread.State.BLOCKED && calls.any { it.className == "exact.local.documents.Documents" }
    }

    @Test
    fun `changes of a folder are counted until the reader leaves`() {
        file("notes/a.md")
        val folder = pickFolder("notes")
        val seen = LinkedBlockingQueue<Long>()
        val context = lease()
        shelf.closed.clear()
        val end = start(context) { documentChanges(it, folder.id) { count -> seen.add(count) } }
        assertEquals(0L, seen.poll(20, SECONDS))
        shelf.changed("notes")
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals(1L, seen.poll(20, SECONDS))
        context.retire()
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals(1L, end().getOrThrow())
        // The page closes on the main thread, and the provider can be slow.
        assertNotSame(Looper.getMainLooper().thread, shelf.closed.poll(20, SECONDS)!!)
        shelf.changed("notes")
        assertNull(seen.poll())

        refused { documentChanges(it, folder.id) { error("No reader") } }
        assertNotNull(shelf.closed.poll(20, SECONDS))
        assertNull(shelf.closed.poll())
    }

    @Test
    fun `a page that closes stops its read and not its save`() {
        file("cloud.md"); file("near.md", "old")
        shelf.piped = "cloud.md"
        val slow = pick("cloud.md")
        val near = pick("near.md")
        val opened = CountDownLatch(1)
        // It has no end. On macOS a pipe closes only once a byte has woken the read that waits on it.
        shelf.send = {
            FileOutputStream(it).use { out ->
                runCatching { while (true) { out.write(65); opened.countDown(); Thread.sleep(20) } }
            }
        }
        val reading = lease()
        val read = start(reading) { readBytes(it, slow.id) }
        assertTrue(opened.await(20, SECONDS))
        val saving = lease()
        val saved = start(saving) { writeText(it, near.id, "new") }
        saving.retire()
        session.close()
        assertTrue(saved().getOrThrow())
        assertEquals("new", File(shelf.root, "near.md").readText())
        reading.retire()
        shadowOf(Looper.getMainLooper()).idle()
        assertTrue(read().isFailure)
    }
}

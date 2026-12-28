package exact.android

import android.app.Activity
import android.content.Intent
import android.database.Cursor
import android.net.Uri
import android.os.Build
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/contacts"
private const val FIELDS = "android.provider.extra.PICK_CONTACTS_REQUESTED_DATA_FIELDS"
private const val SYSTEM = "android.intent.extra.USE_SYSTEM_CONTACTS_PICKER"
private val DATA = listOf("lookup", "display_name", "mimetype", "data1")

private data class Person(
    val name: List<String>,
    val email: List<String>,
    val tel: List<String>,
    val address: List<List<Any>> = emptyList(),
)

/** One call. The person chooses `rows`, or closes the picker without a choice. */
private class Pick(val properties: List<String>, val multiple: Boolean? = null, val rows: Cursor? = null) {
    private val activity = Activity().also { it.contentResolver.rows = rows }
    var asked: Intent? = null

    fun people(): List<Person> {
        val context = ExactModuleContext(androidContext = activity)
        context.launch = { intent ->
            asked = intent
            if (rows == null) ExactActivityResult(0, null)
            else ExactActivityResult(Activity.RESULT_OK, Intent("done", Uri("picked")))
        }
        val calls = GeneratedLocalCalls()
        check(calls.presentation(ID, "selectContacts") == emptySet<String>()) { "a pick asks for a permission" }
        val bytes = Answer().apply {
            list(listOf(Unit), 1) {
                record(2) {
                    option(multiple, ::boolean)
                    list(properties, 9, ::text)
                }
            }
        }.finish()
        val reply = CompletableFuture<ByteArray>()
        val invoke = suspend { calls.invoke(context, ID, "selectContacts", bytes) { _, _, _, _ -> error("view") } }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) { result ->
            result.fold(reply::complete, reply::completeExceptionally)
        })
        val value = Arguments(reply.get(10, TimeUnit.SECONDS))
        fun texts() = value.list(9, value::text)
        return value.list(9) {
            value.record(4) {
                // A record holds its fields in alphabetical order, so an address starts with its line and its city.
                val address = value.list(9) { value.record(6) { listOf(texts()) + List(5) { value.text() } } }
                val email = texts()
                Person(email = email, name = texts(), tel = texts(), address = address)
            }
        }.also { value.end() }
    }
}

private fun same(actual: Any?, expected: Any?) = check(actual == expected) { "expected $expected, got $actual" }

fun main() {
    val session = Cursor(
        DATA,
        listOf("a", "Ada", "phone", "555-0100"),
        listOf("b", "Bo", "email", "bo@example.org"),
        listOf("a", "Ada", "phone", "555-0101"),
        listOf("a", "Ada", "email", "ada@example.org"),
    )
    val several = Pick(listOf("name", "tel", "email"), true, session)
    same(
        several.people(),
        listOf(
            Person(listOf("Ada"), listOf("ada@example.org"), listOf("555-0100", "555-0101")),
            Person(listOf("Bo"), listOf("bo@example.org"), emptyList()),
        ),
    )
    check(session.closed)
    with(checkNotNull(several.asked)) {
        same(action, "android.provider.action.PICK_CONTACTS")
        same(extras[SYSTEM], true)
        same(extras[Intent.EXTRA_ALLOW_MULTIPLE], true)
        same(extras[FIELDS], arrayListOf("phone", "email"))
    }

    // The app receives nothing that it did not ask for.
    val row = listOf("a", "Ada", "phone", "555-0100")
    same(Pick(listOf("tel"), rows = Cursor(DATA, row)).people(), listOf(Person(emptyList(), emptyList(), listOf("555-0100"))))
    same(Pick(listOf("email"), rows = Cursor(DATA, row)).people(), listOf(Person(emptyList(), emptyList(), emptyList())))

    val closed = Pick(listOf("name"))
    same(closed.people(), emptyList<Person>())
    same(checkNotNull(closed.asked).extras, mapOf(SYSTEM to true, Intent.EXTRA_ALLOW_MULTIPLE to false, FIELDS to arrayListOf("name")))
    check(runCatching { Pick(emptyList()).people() }.isFailure) { "a pick without a property opened" }

    val postal = Cursor(
        DATA + listOf("data4", "data7"),
        listOf("a", "Ada", "address", null, "Main St", "Springfield"),
        listOf("a", "Ada", "address", "Oak St", "Oak St", null),
        listOf("a", "Ada", "address", "3 Elm St\nShelbyville", null, null),
        listOf("a", "Ada", "address", null, null, null),
    )
    val addresses = Pick(listOf("address"), rows = postal)
    same(
        addresses.people().single(),
        Person(
            emptyList(), emptyList(), emptyList(),
            listOf(
                listOf(listOf("Main St"), "Springfield", "", "", "", ""),
                listOf(listOf("Oak St"), "", "", "", "", ""),
                // Without parts, the whole address is its lines. A row without text is no address.
                listOf(listOf("3 Elm St", "Shelbyville"), "", "", "", "", ""),
            ),
        ),
    )
    same(addresses.asked?.action, "android.provider.action.PICK_CONTACTS")
    same(addresses.asked?.extras?.get(FIELDS), arrayListOf("address"))

    Build.VERSION.SDK_INT = 36
    for ((properties, rows) in mapOf(
        listOf("name", "email", "tel") to "phones", listOf("name", "email") to "emails", listOf("name") to "contacts",
    )) {
        val pick = Pick(properties, true)
        same(pick.people(), emptyList<Person>())
        same(pick.asked?.action to pick.asked?.data, Intent.ACTION_PICK to Uri(rows))
    }
    val home = Cursor(
        DATA + listOf("data4", "data5", "data6", "data7", "data8", "data9", "data10"),
        listOf("a", "Ada", "address", "1 Main St", "1 Main St\nApt 2", "PO Box 3", null, "Springfield", "IL", "62701", "US"),
    )
    val sent = Pick(listOf("address"), rows = home)
    same(
        sent.people(),
        listOf(
            Person(
                emptyList(), emptyList(), emptyList(),
                listOf(listOf(listOf("1 Main St", "Apt 2", "PO Box 3"), "Springfield", "US", "", "62701", "IL")),
            ),
        ),
    )
    same(sent.asked?.data, Uri("addresses"))
    val name = Cursor(listOf("lookup", "display_name"), listOf("a", "Ada"))
    same(Pick(listOf("name"), rows = name).people(), listOf(Person(listOf("Ada"), emptyList(), emptyList())))
}

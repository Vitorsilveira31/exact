package exact.modules.exact_contacts

import android.app.Activity
import android.content.ContentResolver
import android.content.Intent
import android.database.Cursor
import android.net.Uri
import android.os.Build
import android.provider.ContactsContract.CommonDataKinds.Email
import android.provider.ContactsContract.CommonDataKinds.Phone
import android.provider.ContactsContract.CommonDataKinds.StructuredName
import android.provider.ContactsContract.CommonDataKinds.StructuredPostal
import android.provider.ContactsContract.Contacts
import android.provider.ContactsContract.Data
import exact.android.ExactModuleContext
import kotlin.coroutines.suspendCoroutine

// ContactsPickerSessionContract, from API 37.
private const val PICK_CONTACTS = "android.provider.action.PICK_CONTACTS"
private const val SYSTEM_PICKER = "android.intent.extra.USE_SYSTEM_CONTACTS_PICKER"
private const val DATA_FIELDS = "android.provider.extra.PICK_CONTACTS_REQUESTED_DATA_FIELDS"

private val kinds = mapOf(
    "tel" to Phone.CONTENT_ITEM_TYPE,
    "email" to Email.CONTENT_ITEM_TYPE,
    "address" to StructuredPostal.CONTENT_ITEM_TYPE,
    "name" to StructuredName.CONTENT_ITEM_TYPE,
)

internal suspend fun selectContacts(context: ExactModuleContext, properties: List<String>, multiple: Boolean?): List<ContactInfo> {
    require(properties.isNotEmpty()) { "Name at least one of name, email, tel and address" }
    val picked = context.present(request(properties, multiple == true))
    val uri = picked.data?.data
    if (picked.resultCode != Activity.RESULT_OK || uri == null) return emptyList()
    val resolver = checkNotNull(context.androidContext).contentResolver
    return suspendCoroutine { reply ->
        Thread { reply.resumeWith(runCatching { read(resolver, uri, properties) }) }.start()
    }
}

private fun request(properties: List<String>, multiple: Boolean): Intent {
    if (Build.VERSION.SDK_INT >= 37) {
        // The picker offers only contacts with one of these fields, and it always tells the name.
        val fields = properties.filter { it != "name" }.ifEmpty { properties }.map(kinds::getValue)
        return Intent(PICK_CONTACTS)
            // Without this, an app that targets API 36 gets a list of apps instead of the picker.
            .putExtra(SYSTEM_PICKER, true)
            .putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multiple)
            .putStringArrayListExtra(DATA_FIELDS, ArrayList(fields.distinct()))
    }
    // Without READ_CONTACTS the app can read the picked row and no other data of its contact.
    val rows = when {
        "tel" in properties -> Phone.CONTENT_URI
        "email" in properties -> Email.CONTENT_URI
        "address" in properties -> StructuredPostal.CONTENT_URI
        else -> Contacts.CONTENT_URI
    }
    return Intent(Intent.ACTION_PICK, rows)
}

private fun Cursor.text(index: Int) = if (index < 0) null else getString(index)

/** A row without parts can still have the whole address as text. One without either is no address. */
private fun address(rows: Cursor): ContactAddress? {
    fun part(column: String) = rows.text(rows.getColumnIndex(column)).orEmpty()
    fun lines(vararg columns: String) = columns.flatMap { part(it).lines() }.filter(String::isNotBlank)
    val address = ContactAddress(
        addressLine = lines(StructuredPostal.STREET, StructuredPostal.POBOX),
        dependentLocality = part(StructuredPostal.NEIGHBORHOOD),
        city = part(StructuredPostal.CITY),
        region = part(StructuredPostal.REGION),
        postalCode = part(StructuredPostal.POSTCODE),
        country = part(StructuredPostal.COUNTRY),
    )
    if (address != ContactAddress(emptyList(), "", "", "", "", "")) return address
    return lines(StructuredPostal.FORMATTED_ADDRESS).ifEmpty { null }?.let { address.copy(addressLine = it) }
}

/** The rows have the columns of [Data], or those of [Contacts] for a picked name. */
private fun read(resolver: ContentResolver, uri: Uri, properties: List<String>): List<ContactInfo> {
    val people = LinkedHashMap<String, ContactInfo>()
    checkNotNull(resolver.query(uri, null, null, null, null)) { "The contacts provider is unavailable" }.use { rows ->
        val key = rows.getColumnIndexOrThrow(Contacts.LOOKUP_KEY)
        val name = rows.getColumnIndexOrThrow(Contacts.DISPLAY_NAME_PRIMARY)
        val kind = rows.getColumnIndex(Data.MIMETYPE)
        val value = rows.getColumnIndex(Data.DATA1)
        while (rows.moveToNext()) {
            val id = rows.getString(key) ?: continue
            val person = people.getOrPut(id) {
                val names = if ("name" in properties) listOfNotNull(rows.getString(name)) else emptyList()
                ContactInfo(name = names, email = emptyList(), tel = emptyList(), address = emptyList())
            }
            val mime = rows.text(kind) ?: continue
            people[id] = when (properties.find { kinds[it] == mime }) {
                "email" -> person.copy(email = person.email + (rows.text(value) ?: continue))
                "tel" -> person.copy(tel = person.tel + (rows.text(value) ?: continue))
                "address" -> person.copy(address = person.address + listOfNotNull(address(rows)))
                else -> person
            }
        }
    }
    return people.values.toList()
}

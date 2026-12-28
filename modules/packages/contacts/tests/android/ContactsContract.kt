package android.provider

import android.net.Uri

object ContactsContract {
    object Contacts {
        @JvmField val CONTENT_URI = Uri("contacts")
        const val LOOKUP_KEY = "lookup"
        const val DISPLAY_NAME_PRIMARY = "display_name"
    }

    object Data {
        const val MIMETYPE = "mimetype"
        const val DATA1 = "data1"
    }

    object CommonDataKinds {
        object StructuredName { const val CONTENT_ITEM_TYPE = "name" }
        object Phone {
            @JvmField val CONTENT_URI = Uri("phones")
            const val CONTENT_ITEM_TYPE = "phone"
        }
        object StructuredPostal {
            @JvmField val CONTENT_URI = Uri("addresses")
            const val CONTENT_ITEM_TYPE = "address"
            const val FORMATTED_ADDRESS = "data1"
            const val STREET = "data4"
            const val POBOX = "data5"
            const val NEIGHBORHOOD = "data6"
            const val CITY = "data7"
            const val REGION = "data8"
            const val POSTCODE = "data9"
            const val COUNTRY = "data10"
        }
        object Email {
            @JvmField val CONTENT_URI = Uri("emails")
            const val CONTENT_ITEM_TYPE = "email"
        }
    }
}

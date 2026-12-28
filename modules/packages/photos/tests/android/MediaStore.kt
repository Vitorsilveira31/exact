package android.provider

object OpenableColumns { const val SIZE = "size" }

object MediaStore {
    object Images {
        object Media {
            const val _ID = "_id"
            const val DATE_TAKEN = "datetaken"
            val EXTERNAL_CONTENT_URI = android.net.Uri("content://media/external/images/media")
        }
    }
    const val ACTION_PICK_IMAGES = "android.provider.action.PICK_IMAGES"
    const val EXTRA_PICK_IMAGES_MAX = "max"
    fun getPickImagesMaxLimit() = 100
}

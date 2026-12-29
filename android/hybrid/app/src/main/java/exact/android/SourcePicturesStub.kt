@file:Suppress("UNUSED_PARAMETER")

package exact.android.images

import exact.android.ExactActivity
import exact.android.FileInputActivity
import exact.android.HttpReply

// SOURCE_PICTURES guards each call.
internal const val SOURCE_PICTURES = false
typealias SourcePictureActivity = FileInputActivity
internal typealias SourcePictures = Any

internal fun SourcePictures.bytes(url: String): ByteArray? = null
internal fun ExactActivity.showSourcePictures(images: ImageStore) {}
internal fun ExactActivity.readPicture(id: Long): ((HttpReply, (HttpReply) -> Unit) -> Unit)? = null
internal fun ExactActivity.releasePicture(id: Long) {}
internal fun ExactActivity.forgetPictures() {}

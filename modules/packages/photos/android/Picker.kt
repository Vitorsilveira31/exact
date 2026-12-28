package exact.modules.exact_photos

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.ext.SdkExtensions
import android.provider.MediaStore
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext

internal suspend fun pickMedia(context: ExactModuleContext): List<PhotoAsset> {
    val policy = ExactPhotoPickPolicy()
    val app = checkNotNull(context.androidContext)
    val choice = context.present(request(app, policy.boundedMaxCount))
    val data = choice.data
    if (choice.resultCode != Activity.RESULT_OK || data == null) throw cancelled()
    val clip = data.clipData
    val uris = if (clip != null) {
        require(clip.itemCount <= policy.boundedMaxCount) { "Too many items" }
        List(clip.itemCount) { requireNotNull(clip.getItemAt(it).uri) }
    } else {
        listOfNotNull(data.data)
    }
    if (uris.isEmpty()) throw cancelled()
    return photoFiles(context).copy(context, app, policy, uris)
}

private fun request(context: Context, limit: Int): Intent {
    if (Build.VERSION.SDK_INT >= 33 ||
        Build.VERSION.SDK_INT >= 30 && SdkExtensions.getExtensionVersion(30) >= 2
    ) {
        val picker = Intent(MediaStore.ACTION_PICK_IMAGES)
        if (picker.resolveActivity(context.packageManager) != null) {
            val count = minOf(limit, MediaStore.getPickImagesMaxLimit())
            if (count > 1) picker.putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX, count)
            return picker
        }
    }
    // Older galleries can return one MediaStore item. Apply the same URI checks to both paths.
    val gallery = Intent(Intent.ACTION_PICK).setType("*/*")
        .putExtra(Intent.EXTRA_MIME_TYPES, arrayOf("image/*", "video/*"))
    if (gallery.resolveActivity(context.packageManager) != null) return gallery
    throw ExactCallFailure("Unavailable", "No photo picker or gallery is installed.")
}

package exact.modules.exact_photos

import android.Manifest.permission.READ_EXTERNAL_STORAGE
import android.Manifest.permission.READ_MEDIA_IMAGES
import android.Manifest.permission.READ_MEDIA_VISUAL_USER_SELECTED
import android.content.ContentResolver
import android.content.ContentUris
import android.content.Context
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.os.Build
import android.os.Bundle
import android.provider.MediaStore.Images.Media
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext

/** What the app may read now, or null if it has to ask. */
private fun access(context: Context): String? {
    fun has(name: String) = context.checkSelfPermission(name) == PERMISSION_GRANTED
    return when {
        Build.VERSION.SDK_INT < 33 -> if (has(READ_EXTERNAL_STORAGE)) "granted" else null
        has(READ_MEDIA_IMAGES) -> "granted"
        Build.VERSION.SDK_INT >= 34 && has(READ_MEDIA_VISUAL_USER_SELECTED) -> "limited"
        else -> null
    }
}

internal suspend fun queryLibrary(context: ExactModuleContext, takenAfter: Double?, takenBefore: Double?, limit: Long?): PhotoLibrary {
    val count = limit ?: 50
    if (count !in 1L..500L) throw ExactCallFailure("InvalidArgument", "Use a photo limit from 1 to 500.")
    val app = checkNotNull(context.androidContext)
    var status = access(app)
    if (status == null) {
        val name = if (Build.VERSION.SDK_INT < 33) READ_EXTERNAL_STORAGE else READ_MEDIA_IMAGES
        try {
            context.requestPermission(name)
        } catch (_: SecurityException) {
            return PhotoLibrary(photos = emptyList(), status = "prompt")
        }
        // The answer is false when the person shares only some photos.
        status = access(app) ?: return PhotoLibrary(photos = emptyList(), status = "denied")
    }
    val photos = photoFiles(context).run(context) { current ->
        find(app.contentResolver, count.toInt(), takenAfter, takenBefore, current)
    }
    return PhotoLibrary(photos = photos, status = status)
}

private fun find(
    resolver: ContentResolver,
    limit: Int,
    takenAfter: Double?,
    takenBefore: Double?,
    current: () -> Boolean,
): List<LibraryPhoto> {
    // A photo without a capture time matches neither bound, because NULL compares as false.
    val bounds = listOfNotNull(
        takenAfter?.let { "${Media.DATE_TAKEN} >= ?" to it },
        takenBefore?.let { "${Media.DATE_TAKEN} < ?" to it },
    )
    val query = Bundle().apply {
        putString(ContentResolver.QUERY_ARG_SQL_SELECTION, bounds.joinToString(" AND ") { it.first })
        // Whole milliseconds compare like the bound itself after rounding up.
        putStringArray(
            ContentResolver.QUERY_ARG_SQL_SELECTION_ARGS,
            bounds.map { Math.ceil(it.second).toString() }.toTypedArray(),
        )
        putString(ContentResolver.QUERY_ARG_SQL_SORT_ORDER, "${Media.DATE_TAKEN} DESC, ${Media._ID} DESC")
        // Android 10 ignores it, so the loop counts too.
        putInt(ContentResolver.QUERY_ARG_LIMIT, limit)
    }
    val columns = arrayOf(Media._ID, Media.DATE_TAKEN)
    val rows = resolver.query(Media.EXTERNAL_CONTENT_URI, columns, query, null)
        ?: throw ExactCallFailure("Unavailable", "Android did not open the photo library.")
    return rows.use {
        buildList {
            while (size < limit && it.moveToNext()) {
                if (!current()) throw cancelled()
                add(LibraryPhoto(id = it.getLong(0).toString(), takenAt = if (it.isNull(1)) null else it.getLong(1).toDouble()))
            }
        }
    }
}

internal suspend fun openPhoto(context: ExactModuleContext, id: String): PhotoAsset {
    val app = checkNotNull(context.androidContext)
    access(app) ?: throw ExactCallFailure("PermissionDenied", "The app cannot read the photo library.")
    val number = id.toLongOrNull()?.takeIf { it >= 0 } ?: throw missingPhoto()
    val uri = ContentUris.withAppendedId(Media.EXTERNAL_CONTENT_URI, number)
    return photoFiles(context).copy(context, app, ExactPhotoPickPolicy(allowVideos = false), listOf(uri)).single()
}

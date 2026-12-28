package exact.android

import android.content.Context
import exact.android.images.AppFiles
import java.nio.ByteBuffer

internal const val APP_UPLOAD = true

internal fun appUploadClient(context: Context): AppHttpClient = AppUploadClient(context)

/** Also takes the step `File`, for `exactBodyFrom` (LLP 1185.002 D4). */
private class AppUploadClient(private val context: Context) : AppHttpClient() {
    override fun step(step: Int, id: Long, data: ByteBuffer): ByteArray? {
        if (step != 5) return super.step(step, id, data)
        val files = AppFiles.forApp(context.filesDir, context.cacheDir)
        return files.path(Charsets.UTF_8.decode(data).toString())?.toString()?.toByteArray()
    }
}

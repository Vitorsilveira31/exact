package exact.android

import android.content.Context
import java.io.File
import java.nio.ByteBuffer

internal const val APP_DOWNLOAD = true

internal fun appDownloadClient(context: Context, client: AppHttpClient): AppHttpClient =
    AppDownloadClient(context, client)

/** Also takes the step `Data`, for `exactBodyTo` (LLP 1185.002 D4). `AppFiles` names the same folder. */
private class AppDownloadClient(private val context: Context, private val client: AppHttpClient) : AppHttpClient() {
    override fun step(step: Int, id: Long, data: ByteBuffer): ByteArray? =
        if (step == 6) File(context.filesDir, "data").path.toByteArray() else client.step(step, id, data)
}

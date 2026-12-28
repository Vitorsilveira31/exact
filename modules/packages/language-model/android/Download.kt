package exact.modules.exact_language_model

import com.google.mlkit.genai.common.DownloadStatus
import com.google.mlkit.genai.common.FeatureStatus
import exact.android.ExactModuleContext
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.flow.firstOrNull

internal suspend fun downloadModel(context: ExactModuleContext): Boolean = try {
    withModel(context) { client ->
        when (client.checkStatus()) {
            FeatureStatus.AVAILABLE -> true
            FeatureStatus.DOWNLOADABLE -> {
                val result = client.download().firstOrNull {
                    it is DownloadStatus.DownloadCompleted || it is DownloadStatus.DownloadFailed
                }
                result is DownloadStatus.DownloadCompleted
            }
            else -> false
        }
    }
} catch (e: CancellationException) {
    throw e
} catch (_: Exception) {
    false
}

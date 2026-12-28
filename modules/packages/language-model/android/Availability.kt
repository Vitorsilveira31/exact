package exact.modules.exact_language_model

import com.google.mlkit.genai.common.FeatureStatus
import com.google.mlkit.genai.common.GenAiException
import exact.android.ExactModuleContext
import kotlinx.coroutines.CancellationException

internal suspend fun availability(context: ExactModuleContext): LanguageModelAvailability {
    fun status(name: String, reason: String?) = LanguageModelAvailability(name, reason, false)
    return try {
        when (withModel(context) { it.checkStatus() }) {
            FeatureStatus.AVAILABLE -> status("available", null)
            FeatureStatus.DOWNLOADABLE -> status("downloadable", "model-not-ready")
            FeatureStatus.DOWNLOADING -> status("downloading", "model-not-ready")
            FeatureStatus.UNAVAILABLE -> status("unavailable", "device-not-eligible")
            else -> status("unavailable", "not-supported")
        }
    } catch (e: CancellationException) {
        throw e
    } catch (e: GenAiException) {
        val reason = when (e.errorCode) {
            GenAiException.ErrorCode.NEEDS_SYSTEM_UPDATE -> "os"
            GenAiException.ErrorCode.NOT_AVAILABLE, GenAiException.ErrorCode.FEATURE_NOT_FOUND -> "device-not-eligible"
            else -> "not-supported"
        }
        status("unavailable", reason)
    } catch (_: Exception) {
        status("unavailable", "not-supported")
    }
}

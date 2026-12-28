package exact.modules.exact_language_model

import android.app.Activity
import android.app.Application
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import com.google.mlkit.genai.common.FeatureStatus
import com.google.mlkit.genai.prompt.Candidate
import com.google.mlkit.genai.prompt.Feature
import com.google.mlkit.genai.prompt.GenerateContentRequest
import com.google.mlkit.genai.prompt.SystemInstruction
import com.google.mlkit.genai.prompt.TextPart
import exact.android.ExactModuleContext
import java.util.concurrent.Executor
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Job
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.job
import kotlinx.coroutines.withContext

internal suspend fun promptStreaming(
    context: ExactModuleContext,
    instructions: String,
    prompt: String,
    emit: suspend (LanguageModelResponse) -> Unit,
): LanguageModelResponse {
    val text = StringBuilder()
    fun answer(state: String) = LanguageModelResponse(state, text.toString())
    val main = Handler(Looper.getMainLooper())
    var ready = false
    return try {
        withContext(Executor { main.post(it) }.asCoroutineDispatcher()) {
            val activity = context.androidContext as? Activity
            if (activity == null || !context.resumed) {
                return@withContext answer("aborted")
            }
            val lifetime = ForegroundRequest(coroutineContext.job)
            activity.registerActivityLifecycleCallbacks(lifetime)
            try {
                withModel(context) { client ->
                    if (client.checkStatus() != FeatureStatus.AVAILABLE) return@withModel answer("unavailable")
                    ready = true
                    val separate = instructions.isNotEmpty() && Feature.SYSTEM_PROMPT in client.getAvailableFeatures()
                    val input = if (separate || instructions.isEmpty()) prompt else "$instructions\n\n$prompt"
                    val request = GenerateContentRequest.Builder(TextPart(input))
                    if (separate) request.systemInstruction = SystemInstruction(instructions)
                    client.generateContentStream(request.build()).collect { part ->
                        currentCoroutineContext().ensureActive()
                        val candidate = part.candidates.firstOrNull() ?: return@collect
                        val delta = candidate.text
                        if (!delta.isNullOrEmpty()) {
                            text.append(delta)
                            emit(answer("generating"))
                        }
                        val finish = candidate.finishReason
                        check(finish == null || finish == Candidate.FinishReason.STOP)
                    }
                    answer(if (text.isEmpty()) "failed" else "complete")
                }
            } finally {
                activity.unregisterActivityLifecycleCallbacks(lifetime)
            }
        }
    } catch (_: CancellationException) {
        answer("aborted")
    } catch (_: Exception) {
        answer(if (ready) "failed" else "unavailable")
    }
}

private class ForegroundRequest(private val request: Job) : Application.ActivityLifecycleCallbacks {
    override fun onActivityPaused(activity: Activity) = request.cancel()
    override fun onActivityStopped(activity: Activity) = request.cancel()
    override fun onActivityDestroyed(activity: Activity) = request.cancel()
    override fun onActivityCreated(activity: Activity, state: Bundle?) {}
    override fun onActivityResumed(activity: Activity) {}
    override fun onActivityStarted(activity: Activity) {}
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) {}
}

package exact.modules.exact_language_model

import com.google.mlkit.genai.prompt.Generation
import com.google.mlkit.genai.prompt.GenerativeModel
import exact.android.ExactModuleContext
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.job

/** The host starts a suspend function without a Job. Give the SDK one that retires with the reader. */
internal suspend fun <T> withModel(context: ExactModuleContext, body: suspend (GenerativeModel) -> T): T =
    coroutineScope {
        val request = coroutineContext.job
        context.onStop { request.cancel() }
        ensureActive()
        val client = Generation.getClient()
        try {
            body(client)
        } finally {
            client.close()
        }
    }

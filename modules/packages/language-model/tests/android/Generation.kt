package com.google.mlkit.genai.prompt

import com.google.mlkit.genai.common.*
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.flow.flow

object Generation {
    var downloads = 0
    var prompts = 0
    var finish: DownloadStatus? = null
    var open = 0
    var status = FeatureStatus.UNAVAILABLE
    var failure: Exception? = null
    var separate = true
    fun getClient() = GenerativeModel().also { open++ }
}

class GenerativeModel {
    suspend fun checkStatus(): Int {
        Generation.failure?.let { throw it }
        return Generation.status
    }

    suspend fun getAvailableFeatures() = if (Generation.separate) listOf(Feature.SYSTEM_PROMPT) else emptyList()
    fun close() { Generation.open-- }

    fun download() = flow {
        Generation.downloads++
        emit(DownloadStatus.DownloadProgress(100))
        val end = Generation.finish ?: awaitCancellation()
        if (end == DownloadStatus.DownloadCompleted) Generation.status = FeatureStatus.AVAILABLE
        emit(end)
    }

    fun generateContentStream(request: GenerateContentRequest) = flow {
        Generation.prompts++
        check(Generation.status == FeatureStatus.AVAILABLE)
        val prompt = request.text.textString
        if (Generation.separate) {
            check(request.systemInstruction?.textString == "Briefly")
        } else {
            check(request.systemInstruction == null && prompt.startsWith("Briefly\n\n"))
        }
        if (prompt == "empty") return@flow
        emit(Sample("First"))
        when (prompt.substringAfterLast('\n')) {
            "wait" -> awaitCancellation()
            "fail" -> error("Generation failed")
            "finish" -> emit(Sample(" second", Candidate.FinishReason.STOP))
            "limit" -> emit(Sample("", Candidate.FinishReason.MAX_TOKENS))
            else -> error("Unexpected prompt")
        }
    }
}

class Sample(val text: String, val finishReason: Int? = null) {
    val candidates get() = listOf(this)
}

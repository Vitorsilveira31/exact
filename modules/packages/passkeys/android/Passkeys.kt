package exact.modules.exact_passkeys

import android.app.Activity
import android.credentials.CreateCredentialException
import android.credentials.CreateCredentialRequest
import android.credentials.CreateCredentialResponse
import android.credentials.GetCredentialException
import android.credentials.GetCredentialResponse
import android.os.Bundle
import android.os.CancellationSignal
import android.os.OutcomeReceiver
import exact.android.ExactModuleContext
import kotlin.coroutines.Continuation
import kotlin.coroutines.suspendCoroutine
import org.json.JSONObject

// `getString` reads a null member as the text "null".
private fun JSONObject.text(name: String) = (opt(name) as? String)?.ifEmpty { null }
private fun JSONObject.required(name: String) = requireNotNull(text(name)) { "$name is missing" }

internal suspend fun create(context: ExactModuleContext, options: String): PasskeyResult {
    val json = JSONObject(options)
    json.getJSONObject("rp").required("id")
    val user = json.getJSONObject("user")
    val shown = Bundle().apply {
        putCharSequence("${KEY}_USER_ID", user.required("name"))
        putCharSequence("${KEY}_USER_DISPLAY_NAME", user.text("displayName"))
    }
    val prf = json.optJSONObject("extensions")?.optJSONObject("prf")
    require(prf == null || prf.isNull("evalByCredential")) { "evalByCredential works in get" }
    val manager = manager(context) ?: return ended("unsupported")
    val query = bundle("CREATE_PUBLIC_KEY_CREDENTIAL_REQUEST", options)
    val data = Bundle(query).apply { putBundle("${KEY}_REQUEST_DISPLAY_INFO", shown) }
    val request = CreateCredentialRequest.Builder(PASSKEY, data, query)
        .setAlwaysSendAppInfoToProvider(true)
        .build()
    return ceremony<CreateCredentialResponse, CreateCredentialException>(
        context, prf != null, { it.data.getString("${KEY}_REGISTRATION_RESPONSE_JSON") },
    ) { activity, signal, reply -> manager.createCredential(activity, request, signal, activity.mainExecutor, reply) }
}

internal suspend fun get(
    context: ExactModuleContext, options: String, preferImmediatelyAvailableCredentials: Boolean?,
): PasskeyResult {
    val json = JSONObject(options)
    json.required("rpId")
    val prf = json.optJSONObject("extensions")?.optJSONObject("prf")
    val asked = prf != null && (!prf.isNull("eval") || (prf.optJSONObject("evalByCredential")?.length() ?: 0) > 0)
    val manager = manager(context) ?: return ended("unsupported")
    val request = if (preferImmediatelyAvailableCredentials == true) {
        immediateRequest(options) ?: return ended("unsupported")
    } else requestOptions(options)
    return ceremony<GetCredentialResponse, GetCredentialException>(
        context, asked, { it.credential.data.getString("${KEY}_AUTHENTICATION_RESPONSE_JSON") },
    ) { activity, signal, reply -> manager.getCredential(activity, request, signal, activity.mainExecutor, reply) }
}

/** Everything here runs on the main thread, so a call gets one reply. */
private suspend fun <Answer, Refusal : Exception> ceremony(
    context: ExactModuleContext,
    asked: Boolean,
    json: (Answer) -> String?,
    open: (Activity, CancellationSignal, OutcomeReceiver<Answer, Refusal>) -> Unit,
): PasskeyResult = suspendCoroutine { continuation ->
    var waiting: Continuation<PasskeyResult>? = continuation
    fun finish(result: Result<PasskeyResult>) {
        val reply = waiting ?: return
        waiting = null
        reply.resumeWith(result)
    }
    val signal = CancellationSignal()
    context.onStop {
        signal.cancel()
        finish(Result.failure(IllegalStateException("Cancelled")))
    }
    val receiver = object : OutcomeReceiver<Answer, Refusal> {
        override fun onResult(result: Answer) =
            finish(runCatching { completed(checkNotNull(json(result)), asked) })
        override fun onError(error: Refusal) = finish(runCatching { ended(error) })
    }
    // A call retired before this ran has its reply already.
    if (waiting != null) {
        runCatching { open(checkNotNull(context.androidContext) as Activity, signal, receiver) }
            .onFailure { finish(Result.failure(it)) }
    }
}

private fun completed(text: String, asked: Boolean): PasskeyResult {
    val credential = JSONObject(text)
    val extensions = credential.optJSONObject("clientExtensionResults")
    val prf = extensions?.optJSONObject("prf")
    // The app posts the credential to its server, which must not learn the outputs (WebAuthn 10.1.4).
    val enabled = prf?.opt("enabled") as? Boolean
    if (prf != null) {
        extensions.put("prf", JSONObject().apply { if (enabled != null) put("enabled", enabled) })
    }
    val outputs = prf?.optJSONObject("results")
    return PasskeyResult(
        status = "completed",
        credential = credential.toString(),
        prf = if (!asked) null else PasskeyPrf(
            enabled = enabled ?: (outputs != null),
            first = outputs?.text("first"),
            second = outputs?.text("second"),
        ),
        message = null,
        failure = null,
    )
}

private fun ended(status: String, code: String? = null) =
    PasskeyResult(status = status, credential = null, prf = null, message = null, failure = code?.let(::PasskeyFailure))

private fun ended(error: Exception): PasskeyResult {
    val type = when (error) {
        is CreateCredentialException -> error.type
        is GetCredentialException -> error.type
        else -> return ended("unknown")
    }
    // A provider can put arbitrary text in its type. Keep only complete, documented values.
    val status = when (type) {
        GetCredentialException.TYPE_USER_CANCELED, CreateCredentialException.TYPE_USER_CANCELED -> "cancelled"
        GetCredentialException.TYPE_INTERRUPTED, CreateCredentialException.TYPE_INTERRUPTED -> "interrupted"
        GetCredentialException.TYPE_NO_CREDENTIAL -> "missing"
        CreateCredentialException.TYPE_NO_CREATE_OPTIONS -> "unsupported"
        GetCredentialException.TYPE_UNKNOWN, CreateCredentialException.TYPE_UNKNOWN -> "unknown"
        else -> {
            val method = if (error is CreateCredentialException) "CREATE" else "GET"
            val prefix = "$FORMAT.TYPE_${method}_PUBLIC_KEY_CREDENTIAL_DOM_EXCEPTION/$FORMAT.TYPE_"
            if (!type.startsWith(prefix)) return ended("unknown")
            when (type.removePrefix(prefix)) {
                "NOT_ALLOWED_ERROR", "ABORT_ERROR" -> "cancelled"
                "INVALID_STATE_ERROR" -> "exists"
                "NOT_SUPPORTED_ERROR", "CONSTRAINT_ERROR" -> "unsupported"
                "SECURITY_ERROR" -> "refused"
                "DATA_ERROR", "ENCODING_ERROR", "NETWORK_ERROR", "NOT_READABLE_ERROR",
                "OPERATION_ERROR", "SYNTAX_ERROR", "TIMEOUT_ERROR", "UNKNOWN_ERROR" -> "unknown"
                else -> return ended("unknown")
            }
        }
    }
    return ended(status, type)
}

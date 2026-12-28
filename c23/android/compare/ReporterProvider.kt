package exact.android.app

import exact.android.ExactCommand
import exact.android.ExactModuleContext
import exact.android.ExactOperationEntry

/**
 * Test endpoint for the checkout worker's single initialization call.
 * ExactLocalCalls loads this class by name. No reporting SDK or transport is linked.
 */
class GeneratedLocalCalls : ExactOperationEntry {
    private var initialized = false

    override fun presentation(packageId: String, operation: String): Set<String>? = null

    override suspend fun invoke(
        context: ExactModuleContext,
        packageId: String,
        operation: String,
        arguments: ByteArray,
        command: ExactCommand,
    ): ByteArray {
        check(!initialized && packageId == "local/reporter" && operation == "initialize") {
            "Unexpected reporter operation $packageId/$operation"
        }
        val args = Arguments(arguments)
        args.start(1)
        args.record(45) { args.verifyDeployment() }
        args.end()
        initialized = true
        return Answer().apply { unit(Unit) }.finish()
    }

    private fun Arguments.absent(field: String) {
        option<Unit> { error("Unexpected value for $field") }
    }

    private fun Arguments.flag(field: String, expected: Boolean) {
        check(boolean() == expected) { "Unexpected reporter flag $field" }
    }

    // Record keys are implicit on this wire. Read ReportDeployment in the
    // canonical field order used by android/tool/src/native_views.rs.
    private fun Arguments.verifyDeployment() {
        absent("androidAnr")
        absent("appHangTimeoutInterval")
        flag("appleMetricKit", false)
        flag("attachAllThreads", false)
        flag("attachThreads", false)
        list<Unit>(0) { error("Unexpected reporter context") }
        absent("dist")
        check(text() == "http://public@127.0.0.1:48761/1")
        flag("enableAnrFingerprinting", true)
        flag("enableAppHangTracking", true)
        flag("enableAppLifecycleBreadcrumbs", false)
        flag("enableAppStartTracking", false)
        flag("enableHistoricalTombstoneReporting", false)
        flag("enableLogs", true)
        flag("enableMemoryIntrospection", false)
        flag("enableMetricKitRawPayload", false)
        flag("enableMetrics", true)
        flag("enableNativeCrashHandling", true)
        flag("enablePreWarmedAppStartTracing", false)
        flag("enableTombstone", true)
        flag("enableWatchdogTerminationTracking", true)
        check(text() == "development")
        check(number() == 1.0) // errorSampleRate
        flag("iosScreenshots", false)
        flag("manualProfiling", false)
        check(integer() == 100L) // maxBreadcrumbs
        absent("maxCacheItems")
        absent("maxQueueSize")
        absent("metricKitHangReportingMode")
        absent("mobileReplay")
        flag("mobileViewHierarchy", false)
        check(number() == 0.0) // nativeProfileSampleRate
        check(option { text() } == "dev.exact.sentrysample@local")
        absent("replaysSessionQuality")
        flag("reportAccessibilityIdentifier", false)
        flag("sendClientReports", true)
        absent("sessionTrackingIntervalMillis")
        check(integer() == 2000L) // shutdownTimeout
        val tags = list(1) { record(2) { text() to text() } }
        check(tags == listOf("example" to "checkout"))
        check(number() == 1.0) // tracesSampleRate
        flag("trackSessions", false)
        flag("webInteractions", false)
        flag("webOfflineCache", true)
        absent("webProfile")
        absent("webReplay")
    }
}

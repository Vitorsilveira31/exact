package dev.exact.canvas

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.os.Build
import android.os.Looper
import android.service.notification.StatusBarNotification
import org.json.JSONArray
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.*
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import java.io.File
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit

/** What a live activity posts (LLP 1126 D13) on Android 14 and 15, including rich fields, dismissal, and FCM pushes. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34, 35], manifest = Config.NONE, shadows = [ActivitiesTest.Host::class])
class ActivitiesTest {
    @Implements(Native::class, isInAndroidSdk = false)
    class Host {
        companion object {
            val reports = ArrayList<JSONObject>()
            @JvmStatic @Implementation fun __staticInitializer__() {}
            @JvmStatic @Implementation fun activities(report: String) { reports += JSONObject(report) }
            @JvmStatic @Implementation fun assetRoot(): String? = null
        }
    }

    private val context = RuntimeEnvironment.getApplication()
    private val manager = context.getSystemService(NotificationManager::class.java)
    private var tickets = 0L

    @Before fun setUp() {
        Host.reports.clear()
        Exact.live = false
        manager.cancelAll()
        manager.createNotificationChannel(NotificationChannel("trips", "Trips", NotificationManager.IMPORTANCE_DEFAULT))
        Activities.application = context
        Activities.rows = mapOf("departure" to Activities.Row("departure", "trips", "label", "detail", "done", null, "at"))
    }

    @After fun tearDown() {
        Exact.live = false
        manager.cancelAll()
        Activities.rows = null
    }

    private fun state(label: String, done: Double) = JSONObject().put("label", label).put("detail", "Platform 2").put("done", done).put("at", System.currentTimeMillis() + 600_000)

    /** Send [command], let the shade settle, and return its answer. */
    private fun send(command: String, vararg args: Any): JSONObject {
        val ticket = ++tickets
        Activities.request(JSONObject().put("ticket", ticket).put("command", command).put("args", JSONArray(args.toList())).toString())
        shadowOf(Looper.getMainLooper()).idle()
        return Host.reports.single { it.optLong("ticket") == ticket }
    }

    private fun start(label: String) = send("startActivity", "departure", state(label, 0.25)).getJSONObject("body").getString("id")

    private fun posts(id: String) = manager.activeNotifications.filter { it.tag == id }
    private fun StatusBarNotification.summary() = notification.flags and Notification.FLAG_GROUP_SUMMARY != 0
    private fun StatusBarNotification.ongoing() = notification.flags and Notification.FLAG_ONGOING_EVENT != 0
    private fun listed() = Host.reports.last { it.has("activities") }.getJSONArray("activities").length()

    @Test fun eachActivityIsAGroupOfItsOwnWhoseSummaryNeverAlertsNorAsksForPromotion() {
        val ids = listOf(start("Departure 1"), start("Departure 2"), start("Departure 3"))
        for (id in ids) {
            val (summary, child) = posts(id).partition { it.summary() }.let { it.first.single() to it.second.single() }
            assertEquals(id, child.notification.group)
            assertEquals(id, summary.notification.group)
            assertTrue(child.ongoing() && summary.ongoing())
            assertTrue(child.notification.extras.getBoolean(Notification.EXTRA_REQUEST_PROMOTED_ONGOING))
            assertFalse(summary.notification.extras.getBoolean(Notification.EXTRA_REQUEST_PROMOTED_ONGOING))
            assertEquals(Notification.GROUP_ALERT_CHILDREN, summary.notification.groupAlertBehavior)
            assertEquals(child.notification.channelId, summary.notification.channelId)
        }
        assertEquals(6, manager.activeNotifications.size)
        assertEquals(3, listed())
    }

    @Test fun anUpdateReplacesTheActivitysPostAndLeavesItsSummary() {
        val id = start("Departure 1")
        val summary = posts(id).single { it.summary() }.notification
        send("updateActivity", id, state("Departure delayed", 0.5), JSONObject.NULL, JSONObject.NULL)
        val after = posts(id)
        assertEquals(2, after.size)
        assertEquals("Departure delayed", after.single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))
        assertSame(summary, after.single { it.summary() }.notification)
    }

    @Test fun aKeptEndTimesOutWithItsSummaryAndAnImmediateEndTakesBoth() {
        val kept = start("Departure 1")
        val gone = start("Departure 2")
        send("endActivity", kept, state("Arrived", 1.0), "default")
        val ended = posts(kept)
        assertEquals(2, ended.size)
        assertTrue(ended.none { it.ongoing() })
        assertEquals(1, ended.map { it.notification.timeoutAfter }.toSet().size)
        assertTrue(ended[0].notification.timeoutAfter > 0)
        send("endActivity", gone, state("Arrived", 1.0), "immediate")
        assertTrue(posts(gone).isEmpty())
        assertEquals(1, listed())
    }

    /** Android sheds an app's updates past five a second, but not one that completes a progress: a kept end's summary
     * update may be shed while the activity's is not. The next list ends the summary as the activity is. */
    @Test fun aKeptEndsSummaryThatStayedOngoingEndsAtTheNextList() {
        val id = start("Departure 1")
        send("endActivity", id, state("Arrived", 1.0), "default")
        val summary = posts(id).single { it.summary() }
        manager.notify(id, summary.id, Notification.Builder(context, "trips").setSmallIcon(android.R.drawable.ic_dialog_info)
            .setGroup(id).setGroupSummary(true).setOngoing(true).build())
        Activities.resumed()
        val after = posts(id).single { it.summary() }.notification
        assertEquals(0, after.flags and Notification.FLAG_ONGOING_EVENT)
        assertTrue(after.timeoutAfter > 0)
    }

    /** A vendor's shade may leave the summary when the person dismisses the activity: the next list cancels it. */
    @Test fun aSummaryWhoseActivityIsGoneIsCancelled() {
        val id = start("Departure 1")
        val child = posts(id).single { !it.summary() }
        manager.cancel(id, child.id)
        Activities.resumed()
        assertTrue(posts(id).isEmpty())
        assertEquals(0, listed())
    }

    @Test fun richLiveUpdateAppliesCountdownSubTextCategoryVisibilityActionsAndDeepLinks() {
        Activities.rows = mapOf(
            "delivery" to Activities.Row(
                kind = "delivery",
                channel = "trips",
                title = "title",
                text = "detail",
                subText = "sub",
                progress = "progress",
                indeterminate = "busy",
                time = "eta",
                url = "href",
                category = "transport",
                chronometer = "auto",
                visibility = "public",
                actions = listOf(
                    Activities.Action(title = "Track", urlField = "href"),
                    Activities.Action(title = "Dismiss", dismiss = true),
                ),
            ),
        )
        val future = System.currentTimeMillis() + 300_000L
        val payload = JSONObject()
            .put("title", "Order #42")
            .put("detail", "Arriving soon")
            .put("sub", "Courier")
            .put("progress", 0.6)
            .put("busy", false)
            .put("eta", future)
            .put("href", "/orders/42")
        val id = send("startActivity", "delivery", payload).getJSONObject("body").getString("id")
        val child = posts(id).single { !it.summary() }.notification
        assertEquals("Courier", child.extras.getCharSequence(Notification.EXTRA_SUB_TEXT))
        assertEquals(Notification.CATEGORY_TRANSPORT, child.category)
        assertEquals(Notification.VISIBILITY_PUBLIC, child.visibility)
        assertTrue(child.extras.getBoolean(Notification.EXTRA_SHOW_CHRONOMETER))
        assertTrue(child.extras.getBoolean(Notification.EXTRA_CHRONOMETER_COUNT_DOWN))
        assertNotNull(child.deleteIntent)
        assertEquals(2, child.actions?.size)
        assertEquals("Track", child.actions[0].title)
        assertEquals("Dismiss", child.actions[1].title)

        // Tap intent routes through Activations.ALIAS to the deep-link URL.
        val tapIntent = shadowOf(child.contentIntent).savedIntent
        assertEquals(Activations.ALIAS, tapIntent.component?.className)
        assertEquals("/orders/42", tapIntent.dataString)

        // Report includes canPostPromotedNotifications fact.
        val lastReport = Host.reports.last { it.has("activities") }
        assertTrue(lastReport.has("canPostPromotedNotifications"))
    }

    @Test fun metricsFallbackFormatsLabelValuePairsOnPre37AndDismissReceiverCleansUp() {
        Activities.rows = mapOf(
            "workout" to Activities.Row(
                kind = "workout",
                channel = "trips",
                title = "title",
                text = "detail",
                metrics = "metrics",
                category = "workout",
            ),
        )
        val payload = JSONObject()
            .put("title", "Morning Run")
            .put("detail", "Outdoor")
            .put("metrics", JSONArray()
                .put(JSONObject().put("label", "Pace").put("value", "4:52/km"))
                .put(JSONObject().put("label", "HR").put("value", "158 bpm")))
        val id = send("startActivity", "workout", payload).getJSONObject("body").getString("id")
        val child = posts(id).single { !it.summary() }.notification
        val bigText = child.extras.getCharSequence(Notification.EXTRA_BIG_TEXT).toString()
        assertTrue("bigText contains metrics: $bigText", bigText.contains("Pace: 4:52/km · HR: 158 bpm"))

        // Firing DismissReceiver with ACTION_DISMISS cancels both child and summary and reports clean foreground state.
        Exact.live = true
        Host.reports.clear()
        val dismissIntent = shadowOf(child.deleteIntent).savedIntent
        dismissIntent.action = "dev.exact.activity.DISMISS"
        Activities.DismissReceiver().onReceive(context, dismissIntent)
        shadowOf(Looper.getMainLooper()).idle()
        assertTrue(posts(id).isEmpty())
        assertEquals(0, listed())
    }

    @Test fun chronometerNoneWithoutWhenAndNullMetricFieldsAndProgressStyleClamping() {
        Activities.rows = mapOf(
            "metricsKind" to Activities.Row(
                kind = "metricsKind",
                channel = "trips",
                title = "title",
                metrics = "metrics",
                chronometer = "none",
            ),
            "progressKind" to Activities.Row(
                kind = "progressKind",
                channel = "trips",
                title = "title",
                progress = "progress",
                segments = "segments",
                points = "points",
                chip = "chip",
            ),
        )
        val metricsPayload = JSONObject()
            .put("title", "Stats")
            .put(
                "metrics",
                JSONArray()
                    .put(JSONObject().put("label", "Pace").put("value", "5:00/km"))
                    .put(JSONObject().put("label", "HR").put("value", JSONObject.NULL)),
            )
        val mId = send("startActivity", "metricsKind", metricsPayload).getJSONObject("body").getString("id")
        val mChild = posts(mId).single { !it.summary() }.notification
        assertFalse("chronometer=none hides timestamp even without when", mChild.extras.getBoolean(Notification.EXTRA_SHOW_WHEN, true))
        val mText = mChild.extras.getCharSequence(Notification.EXTRA_BIG_TEXT).toString()
        assertEquals("Pace: 5:00/km", mText)

        // Segments with huge values clamp safely without Int overflow, and points use 0..1 fraction.
        val progressPayload = JSONObject()
            .put("title", "Delivery")
            .put("progress", 0.5)
            .put("chip", "4 min")
            .put(
                "segments",
                JSONArray()
                    .put(JSONObject().put("length", 2_000_000_000.0).put("color", "#2563EB"))
                    .put(JSONObject().put("length", 2_000_000_000.0).put("color", JSONObject.NULL)),
            )
            .put(
                "points",
                JSONArray()
                    .put(JSONObject().put("position", 0.5).put("color", "#10B981"))
                    .put(JSONObject().put("position", 1.0).put("color", JSONObject.NULL)),
            )
        val pId = send("startActivity", "progressKind", progressPayload).getJSONObject("body").getString("id")
        val pChild = posts(pId).single { !it.summary() }.notification
        assertEquals("Delivery", pChild.extras.getString(Notification.EXTRA_TITLE))
        if (Build.VERSION.SDK_INT >= 36) {
            assertEquals("4 min", pChild.shortCriticalText)
        }
    }

    @Test fun fcmPushRunsSafelyFromBackgroundThreadBlocksHijackAndValidatesShapeAndSchema() {
        Activities.rows = mapOf(
            "remote" to Activities.Row(kind = "remote", channel = "trips", title = "title", text = "detail", push = true),
            "localOnly" to Activities.Row(kind = "localOnly", channel = "trips", title = "title", push = false),
        )
        // Start a non-push activity locally and verify FCM cannot hijack its ID.
        val localId = send("startActivity", "localOnly", JSONObject().put("title", "Private Local")).getJSONObject("body").getString("id")
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to localId,
            "state" to """{"title":"Hijacked","detail":"Bad"}""",
        )))
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals("Private Local", posts(localId).single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

        // Materialize shape registry + state schema into AssetRoot and verify shape & schema validation.
        AssetRoot.prepare(context)
        val root = AssetRoot.of(context)
        File(root, "plans").mkdirs()
        File(root, "activities").mkdirs()
        val digest = "a".repeat(64)
        File(root, "plans/activities.json").writeText("""[{"kind":"remote","shape":"$digest"}]""")
        File(root, "activities/remote.schema.json").writeText(
            """{"type":"object","properties":{"title":{"type":"string"},"detail":{"anyOf":[{"type":"string"},{"type":"null"}]}},"required":["title","detail"],"additionalProperties":false}""",
        )

        // Wrong shape digest is refused.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "shape-bad",
            "shape" to "b".repeat(64),
            "state" to """{"title":"Old","detail":null}""",
        )))
        assertTrue(posts("shape-bad").isEmpty())

        // Extra undeclared field is refused by schema.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "schema-bad",
            "shape" to digest,
            "state" to """{"title":"Bad","detail":null,"extra":1}""",
        )))
        assertTrue(posts("schema-bad").isEmpty())

        // Oversized (>4096 bytes) state and bad IDs are refused.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "bad id with spaces",
            "state" to """{"title":"Bad","detail":null}""",
        )))
        assertTrue(posts("bad id with spaces").isEmpty())
        val huge = "x".repeat(4100)
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "huge-state",
            "state" to """{"title":"$huge","detail":null}""",
        )))
        assertTrue(posts("huge-state").isEmpty())

        // Background-thread FCM delivery hands off to main thread, settles pending, and reports live.
        Exact.live = true
        Host.reports.clear()
        val executor = Executors.newSingleThreadExecutor()
        try {
            val future = executor.submit<Boolean> {
                Activities.handlePush(context, mapOf(
                    "exact_activity" to "start",
                    "kind" to "remote",
                    "id" to "bg-push-1",
                    "shape" to digest,
                    "state" to """{"title":"Gate Open","detail":"B12"}""",
                ))
            }
            val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
            while (!future.isDone && System.nanoTime() < deadline) {
                shadowOf(Looper.getMainLooper()).idle()
                Thread.sleep(10)
            }
            assertTrue(future.get(5, TimeUnit.SECONDS))
            shadowOf(Looper.getMainLooper()).idle()
            assertEquals("Gate Open", posts("bg-push-1").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))
            assertTrue("foreground report emitted after background push settled", Host.reports.any { it.has("activities") })

            // Stateless immediate end cancels without requiring `state`.
            val endFuture = executor.submit<Boolean> {
                Activities.handlePush(context, mapOf(
                    "exact_activity" to "end",
                    "id" to "bg-push-1",
                    "policy" to "immediate",
                ))
            }
            val endDeadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
            while (!endFuture.isDone && System.nanoTime() < endDeadline) {
                shadowOf(Looper.getMainLooper()).idle()
                Thread.sleep(10)
            }
            assertTrue(endFuture.get(5, TimeUnit.SECONDS))
            shadowOf(Looper.getMainLooper()).idle()
            assertTrue(posts("bg-push-1").isEmpty())
        } finally {
            executor.shutdownNow()
            File(root, "plans/activities.json").delete()
            File(root, "activities/remote.schema.json").delete()
        }
    }

    @Test fun fcmPushStartsUpdatesAndEndsPushEnabledActivitiesAndIgnoresNonPushOnes() {
        Activities.rows = mapOf(
            "remote" to Activities.Row(kind = "remote", channel = "trips", title = "title", text = "detail", push = true),
            "localOnly" to Activities.Row(kind = "localOnly", channel = "trips", title = "title", push = false),
        )
        // Non-activity FCM payload is not consumed.
        assertFalse(Activities.handlePush(context, mapOf("foo" to "bar")))

        // Non-push activity is consumed (no crash) but refused from posting.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "localOnly",
            "id" to "local-1",
            "state" to """{"title":"Nope"}""",
        )))
        assertTrue(posts("local-1").isEmpty())

        // Push-enabled activity starts, updates, and ends directly from FCM data map.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "push-1",
            "state" to """{"title":"Flight Boarding","detail":"Gate B12"}""",
        )))
        assertEquals("Flight Boarding", posts("push-1").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "update",
            "id" to "push-1",
            "state" to """{"title":"Final Call","detail":"Gate B12"}""",
        )))
        assertEquals("Final Call", posts("push-1").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "end",
            "id" to "push-1",
            "policy" to "immediate",
            "state" to """{"title":"Departed","detail":"Gate B12"}""",
        )))
        assertTrue(posts("push-1").isEmpty())
    }

    @Test fun coldFcmPushUsesBlessedOtaGenerationAndFailsClosedOnUnblessedOtaOrCorruptSchema() {
        Activities.rows = mapOf(
            "remote" to Activities.Row(kind = "remote", channel = "trips", title = "title", text = "detail", push = true),
        )
        Exact.live = false
        AssetRoot.prepare(context)
        val apkRoot = AssetRoot.of(context)
        File(apkRoot, "plans").mkdirs()
        File(apkRoot, "activities").mkdirs()
        val apkDigest = "1".repeat(64)
        val otaDigest = "2".repeat(64)
        File(apkRoot, "plans/activities.json").writeText("""[{"kind":"remote","shape":"$apkDigest"}]""")
        File(apkRoot, "activities/remote.schema.json").writeText(
            """{"type":"object","properties":{"title":{"type":"string"},"detail":{"type":"string"}},"required":["title","detail"],"additionalProperties":false}""",
        )

        val updateDir = File(context.noBackupFilesDir, "exact/demo/update")
        val otaAssets = File(updateDir, "entries/ota_gen_1/assets")
        File(otaAssets, "plans").mkdirs()
        File(otaAssets, "activities").mkdirs()
        File(otaAssets, "plans/activities.json").writeText("""[{"kind":"remote","shape":"$otaDigest"}]""")
        File(otaAssets, "activities/remote.schema.json").writeText(
            """{"type":"object","properties":{"title":{"type":"string"},"detail":{"type":"string"},"gate":{"type":"string"}},"required":["title","detail","gate"],"additionalProperties":false}""",
        )
        File(updateDir, "record.json").writeText("""{"selected":"ota_gen_1"}""")

        try {
            // 1. Unblessed OTA selected on disk (recordActiveRoot not called yet): fails closed, never falls back to APK!
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-unblessed",
                "shape" to apkDigest,
                "state" to """{"title":"Stale APK","detail":"Should fail"}""",
            )))
            assertTrue("unblessed OTA must fail closed", posts("cold-unblessed").isEmpty())

            // 2. Once OTA generation is blessed, cold FCM push resolves OTA (not APK), accepting OTA schema & rejecting APK shape.
            AssetRoot.recordActiveRoot(context, otaAssets.path)
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-apk-shape",
                "shape" to apkDigest,
                "state" to """{"title":"Wrong","detail":"Old","gate":"A1"}""",
            )))
            assertTrue("old APK shape must be rejected under active OTA", posts("cold-apk-shape").isEmpty())

            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-ota-ok",
                "shape" to otaDigest,
                "state" to """{"title":"OTA Boarding","detail":"Now","gate":"C4"}""",
            )))
            assertEquals("OTA Boarding", posts("cold-ota-ok").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

            // 3. Blessed A continues serving cold pushes while a newer OTA B waits for next launch (selected=B, lastGood=A).
            val otaAssets2 = File(updateDir, "entries/ota_gen_2/assets")
            File(otaAssets2, "plans").mkdirs()
            File(updateDir, "record.json").writeText("""{"selected":"ota_gen_2","lastGood":"ota_gen_1"}""")
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "update",
                "id" to "cold-ota-ok",
                "shape" to otaDigest,
                "state" to """{"title":"OTA Updated","detail":"Soon","gate":"C4"}""",
            )))
            assertEquals("OTA Updated", posts("cold-ota-ok").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

            // 4. Stateless immediate end succeeds even when root becomes Unknown (e.g. corrupt record.json).
            File(updateDir, "record.json").writeText("{corrupt")
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "end",
                "id" to "cold-ota-ok",
                "policy" to "immediate",
            )))
            assertTrue("stateless immediate end must cancel even when root is Unknown", posts("cold-ota-ok").isEmpty())

            // 5. Recorded entry zero fails closed when record.json has a non-null lastGood OTA.
            AssetRoot.recordActiveRoot(context, null)
            File(updateDir, "record.json").writeText("""{"selected":"ota_gen_2","lastGood":"ota_gen_1"}""")
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-apk-blocked-by-lastgood",
                "shape" to apkDigest,
                "state" to """{"title":"Should Fail","detail":"Blocked"}""",
            )))
            assertTrue("recorded null root must fail closed when lastGood is non-null", posts("cold-apk-blocked-by-lastgood").isEmpty())

            // 6. Blessed entry zero continues serving cold pushes while first OTA waits for next launch (selected=B, lastGood=null).
            File(updateDir, "record.json").writeText("""{"selected":"ota_gen_2","lastGood":null}""")
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-apk-blessed",
                "shape" to apkDigest,
                "state" to """{"title":"Entry Zero Live","detail":"Active"}""",
            )))
            assertEquals("Entry Zero Live", posts("cold-apk-blessed").single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))

            // 7. Corrupted schema JSON fails closed instead of bypassing validation.
            AssetRoot.recordActiveRoot(context, otaAssets.path)
            File(updateDir, "record.json").writeText("""{"selected":"ota_gen_1"}""")
            File(otaAssets, "activities/remote.schema.json").writeText("{not-json")
            assertTrue(Activities.handlePush(context, mapOf(
                "exact_activity" to "start",
                "kind" to "remote",
                "id" to "cold-corrupt",
                "shape" to otaDigest,
                "state" to """{"title":"Should Fail","detail":"Now","gate":"C4"}""",
            )))
            assertTrue("corrupt schema must fail closed", posts("cold-corrupt").isEmpty())
        } finally {
            context.getSharedPreferences("exact.asset_root", android.content.Context.MODE_PRIVATE).edit().clear().apply()
            File(context.noBackupFilesDir, "exact").deleteRecursively()
            File(apkRoot, "plans/activities.json").delete()
            File(apkRoot, "activities/remote.schema.json").delete()
        }
    }

    @Test fun staleDismissedBroadcastDoesNotCorruptRestartedActivityWithSameId() {
        Activities.rows = mapOf(
            "remote" to Activities.Row(kind = "remote", channel = "trips", title = "title", text = "detail", push = true),
        )
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "reuse-1",
            "state" to """{"title":"First Run","detail":"A"}""",
        )))
        val oldDeleteIntent = android.content.Intent(shadowOf(posts("reuse-1").single { !it.summary() }.notification.deleteIntent).savedIntent)

        // Simulate user swiping away (shade removes notification before deleteIntent broadcast arrives).
        manager.cancelAll()
        Thread.sleep(5)

        // New FCM start reuses explicit id `reuse-1` with a newer STARTED timestamp.
        assertTrue(Activities.handlePush(context, mapOf(
            "exact_activity" to "start",
            "kind" to "remote",
            "id" to "reuse-1",
            "state" to """{"title":"Second Run","detail":"B"}""",
        )))
        assertEquals(2, posts("reuse-1").size)

        // Delayed ACTION_DISMISSED from First Run arrives now — must NOT cancel Second Run's summary or erase its state.
        Activities.DismissReceiver().onReceive(context, oldDeleteIntent)
        shadowOf(Looper.getMainLooper()).idle()
        val remaining = posts("reuse-1")
        assertEquals("both child and summary must survive stale ACTION_DISMISSED", 2, remaining.size)
        assertEquals("Second Run", remaining.single { !it.summary() }.notification.extras.getString(Notification.EXTRA_TITLE))
        val savedState = context.getSharedPreferences("exact.activities", android.content.Context.MODE_PRIVATE).getString("reuse-1", null)
        assertNotNull("saved state must survive stale ACTION_DISMISSED", savedState)
        assertTrue(savedState!!.contains("Second Run"))
    }
}

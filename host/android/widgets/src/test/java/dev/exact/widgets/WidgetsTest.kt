package dev.exact.widgets

import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.util.SizeF
import java.io.File
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class WidgetsTest {
    private val context: Context = RuntimeEnvironment.getApplication()
    private val storeDir = File(context.noBackupFilesDir, "exact-widgets")

    @After
    fun tearDown() {
        storeDir.deleteRecursively()
    }

    @Test
    fun a_far_countdown_is_approached_by_halves_and_a_near_one_alarmed_at_its_instant() {
        val instant = 15 * 60_000.0
        // Each alarm runs on time, or as late as Android allows an inexact one: three quarters of its lead.
        for (late in listOf(0.0, 0.75)) {
            var now = 0.0
            var wakes = 0
            while (true) {
                val at = Widgets.approach(instant, now)
                if (at == instant) break
                now = at + late * (at - now)
                assertTrue("still before the instant", now < instant)
                wakes++
            }
            assertTrue("the last alarm's lead is a minute or less", instant - now <= 60_000.0)
            assertTrue("$wakes wakes", wakes in 1..4)
        }
        assertEquals(instant, Widgets.approach(instant, instant - 30_000.0), 0.0)
        assertEquals(Double.POSITIVE_INFINITY, Widgets.approach(Double.POSITIVE_INFINITY, 0.0), 0.0)
    }

    @Test
    fun restore_remaps_overlapping_shifts_cycles_and_unconfigured_slots_in_parallel() {
        val provider = Provider()

        // Overlapping shift: [2, 3] -> [3, 4] must not overwrite 3 or chain 2 into 4.
        Store.configure(context, 2, JSONObject("""{"station":"Palo Alto"}"""))
        Store.configure(context, 3, JSONObject("""{"station":"San Jose"}"""))
        provider.onRestored(context, intArrayOf(2, 3), intArrayOf(3, 4))
        assertNull(Store.configuration(context, 2))
        assertEquals("""{"station":"Palo Alto"}""", Store.configuration(context, 3))
        assertEquals("""{"station":"San Jose"}""", Store.configuration(context, 4))
        assertTrue(storeDir.listFiles().orEmpty().none { it.name.endsWith(".tmp") })

        // Cycle: [3, 4] -> [4, 3] swaps configurations without clobbering either side.
        provider.onRestored(context, intArrayOf(3, 4), intArrayOf(4, 3))
        assertEquals("""{"station":"San Jose"}""", Store.configuration(context, 3))
        assertEquals("""{"station":"Palo Alto"}""", Store.configuration(context, 4))

        // Unconfigured source in an overlapping shift clears any stale file at its target and never chains.
        storeDir.deleteRecursively()
        Store.configure(context, 2, JSONObject("""{"station":"Sunnyvale"}"""))
        Store.configure(context, 4, JSONObject("""{"station":"Stale"}"""))
        provider.onRestored(context, intArrayOf(2, 3), intArrayOf(3, 4))
        assertNull(Store.configuration(context, 2))
        assertEquals("""{"station":"Sunnyvale"}""", Store.configuration(context, 3))
        assertNull(Store.configuration(context, 4))

        // Three-cycle with an unconfigured slot and a preserved identity entry.
        storeDir.deleteRecursively()
        Store.configure(context, 1, JSONObject("""{"station":"A"}"""))
        Store.configure(context, 3, JSONObject("""{"station":"C"}"""))
        Store.configure(context, 9, JSONObject("""{"station":"Keep"}"""))
        provider.onRestored(context, intArrayOf(1, 2, 3, 9), intArrayOf(2, 3, 1, 9))
        assertEquals("""{"station":"C"}""", Store.configuration(context, 1))
        assertEquals("""{"station":"A"}""", Store.configuration(context, 2))
        assertNull(Store.configuration(context, 3))
        assertEquals("""{"station":"Keep"}""", Store.configuration(context, 9))
        assertTrue(storeDir.listFiles().orEmpty().none { it.name.endsWith(".tmp") })
    }

    @Test
    fun changes_schedules_wakes_for_interval_progress() {
        val node = Node.parse(JSONObject("""{"x":0,"y":0,"w":120,"h":12,"progress":{
            "value":0,"max":1,"start":100000,"end":1100000,"color":{"m":0,"a":100}}}"""))
        // Before start: wakes right at start.
        assertEquals(100_000.0, Widgets.changes(node, 50_000.0)!!, 0.0)
        // Mid-interval (1000s span => 50s step): wakes 50s ahead.
        assertEquals(250_000.0, Widgets.changes(node, 200_000.0)!!, 0.0)
        // Near end: clamps to exact end instant.
        assertEquals(1_100_000.0, Widgets.changes(node, 1_080_000.0)!!, 0.0)
        // Past end: no further alarms.
        assertNull(Widgets.changes(node, 1_200_000.0))
    }

    @Test
    fun inflate_within_budget_steps_down_bitmap_scale_when_parcel_exceeds_limit() {
        val links = object : Links {
            private fun intent(code: Int) = PendingIntent.getActivity(context, code, Intent(Intent.ACTION_MAIN), PendingIntent.FLAG_IMMUTABLE)
            override fun open() = intent(0)
            override fun link(href: String, index: Int) = intent(1 + index)
        }
        val grad = """{"kind":"linear","x0":0,"y0":0,"x1":200,"y1":200,"repeat":false,"stops":[
            {"at":0,"color":{"l":-16776961,"d":-16776961}},{"at":1,"color":{"l":-65536,"d":-65536}}]}"""
        val root = Node.parse(JSONObject("""{"x":0,"y":0,"w":200,"h":200,"gradients":[$grad]}"""))
        val full = Inflater(context, links, 0.0, 0L, bitmapScale = 2f).widget(root, Widgets.INSET)
        val fullBytes = Widgets.parcelBytes(full)
        val small = Inflater(context, links, 0.0, 0L, bitmapScale = 0.5f).widget(root, Widgets.INSET)
        val smallBytes = Widgets.parcelBytes(small)
        assertTrue("smaller scale reduces parcel ($smallBytes < $fullBytes)", smallBytes < fullBytes)
        val fitted = Widgets.inflateWithinBudget(
            context, links, 0.0, 0L, null, listOf(SizeF(232f, 232f)), listOf(root), maxBytes = smallBytes + 128,
        )
        assertNotNull(fitted)
        assertTrue(Widgets.parcelBytes(fitted!!) <= smallBytes + 128)

        // Multi-size bitmap budget shares one byte cap across all variants even when parcel bytes are huge-limit.
        val multiSizes = listOf(SizeF(232f, 232f), SizeF(332f, 232f), SizeF(232f, 332f))
        val multiRoots = List(3) { root }
        val bounded = Widgets.inflateWithinBudget(
            context, links, 0.0, 0L, null, multiSizes, multiRoots, maxBytes = Int.MAX_VALUE, maxBitmapBytes = 160_000L,
        )
        assertNotNull(bounded)
    }

    @Test
    fun store_caches_timelines_per_config_evicts_past_eight_and_expires_on_store_write() {
        val store = Store(context, "next-trains")
        val genKey = Store.generationKey(null)
        val t1 = Timeline.admit("""[{"date":1000,"props":{"s":"a"}}]""")
        val t2 = Timeline.admit("""[{"date":2000,"props":{"s":"b"}}]""")

        val k1 = Store.configKey("""{"station":"SF"}""")
        val k2 = Store.configKey("""{"station":"SJ"}""")
        store.keep(k1, genKey, 0L, t1, 10_000.0)
        store.keep(k2, genKey, 0L, t2, 20_000.0)
        assertEquals("a", JSONObject(store.timeline(k1, genKey, 0L)!!.current(1000.0).props).getString("s"))
        assertEquals("b", JSONObject(store.timeline(k2, genKey, 0L)!!.current(2000.0).props).getString("s"))

        // Advancing store-generation immediately expires and deletes older timelines.
        File(storeDir, "store-generation").writeText("1")
        assertEquals(1L, Store.storeGeneration(context))
        assertNull(store.timeline(k1, genKey, 1L))
        assertNull(store.timeline(k2, genKey, 1L))

        // Corrupt store-generation returns null and refuses cached reuse.
        store.keep(k1, genKey, 1L, t1, 10_000.0)
        File(storeDir, "store-generation").writeText("corrupt")
        assertNull(Store.storeGeneration(context))
        assertNull(store.timeline(k1, genKey, null))

        // Bounded LRU eviction: storing 10 distinct configs retains at most MAX_CONFIGS (8).
        File(storeDir, "store-generation").writeText("2")
        for (i in 0 until 10) {
            val k = Store.configKey("""{"slot":$i}""")
            store.keep(k, genKey, 2L, Timeline.admit("""[{"date":${1000 + i},"props":{"i":$i}}]"""), 50_000.0)
            Thread.sleep(2)
        }
        val kept = (0 until 10).count { i -> store.timeline(Store.configKey("""{"slot":$i}"""), genKey, 2L) != null }
        assertEquals(Store.MAX_CONFIGS, kept)
        // Failure-only retry stub does not evict existing valid cached configs.
        store.retry(Store.configKey("""{"slot":99}"""), genKey, 2L, 60_000.0)
        assertNotNull(store.timeline(Store.configKey("""{"slot":9}"""), genKey, 2L))

        // Counter reset below a saved generation deletes the mismatched entry so it cannot resurrect later.
        assertNull(store.timeline(Store.configKey("""{"slot":9}"""), genKey, 1L))
        assertNull(store.timeline(Store.configKey("""{"slot":9}"""), genKey, 2L))
    }

    @Test
    fun delivered_generation_requires_matching_apk_cohort_and_no_backup_confinement() {
        val outsideDir = File(context.cacheDir, "ota-gen-outside").apply { mkdirs() }
        val genDir = File(context.noBackupFilesDir, "updates/gen-test").apply { mkdirs() }
        try {
            val genFile = File(storeDir, "generation.json").apply { parentFile?.mkdirs() }
            genFile.writeText(JSONObject().put("dir", genDir.absolutePath).put("apk", "stale-apk").toString())
            assertNull(Store.deliveredGeneration(context))

            // Directory outside noBackupFilesDir must be rejected even with matching cohort.
            genFile.writeText(JSONObject().put("dir", outsideDir.absolutePath).put("apk", Store.cohort(context)).toString())
            assertNull(Store.deliveredGeneration(context))

            genFile.writeText(JSONObject().put("dir", genDir.absolutePath).put("apk", Store.cohort(context)).toString())
            assertEquals(genDir.canonicalPath, Store.deliveredGeneration(context)?.canonicalPath)

            genDir.deleteRecursively()
            assertNull(Store.deliveredGeneration(context))
        } finally {
            outsideDir.deleteRecursively()
            genDir.deleteRecursively()
        }
    }

    @Test
    fun links_assign_unique_identifiers_and_dispatch_refresh_and_configure_actions() {
        val links = Widgets.links(context, "next-trains", "dev.exact.app.ExactWidget_78", 7)
        val open = links.open()
        val deep1 = links.link("/trains/1", 0)
        val deep2 = links.link("/trains/2", 1)
        val refresh = links.link("exact-widget:refresh", 2)
        val configure = links.link("exact-widget:configure", 3)
        assertEquals(5, setOf(open, deep1, deep2, refresh, configure).size)
    }
}

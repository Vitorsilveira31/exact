package dev.exact.widgets

import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.text.Spanned
import android.text.style.StrikethroughSpan
import android.text.style.UnderlineSpan
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.Chronometer
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.ProgressBar
import android.widget.TextView
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import java.io.File
import java.nio.file.Files

/** Snapshot trees, in the shape `host/painted/src/snapshot/tree.rs` writes, inflated and applied as a launcher does. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class InflaterTest {
    private val context: Context = RuntimeEnvironment.getApplication()
    private val now = 1_000_000.0
    private val elapsed = 50_000L

    /** The links asked for, by URL. */
    private val asked = mutableListOf<String>()
    private val links = object : Links {
        private fun intent(code: Int, data: String?) = PendingIntent.getActivity(context, code,
            Intent(Intent.ACTION_VIEW).also { if (data != null) it.data = android.net.Uri.parse(data) }, PendingIntent.FLAG_IMMUTABLE)
        override fun open() = intent(0, null)
        override fun link(href: String, index: Int) = intent(1 + index, href).also { asked.add(href) }
    }

    private fun line(text: String, baseline: Float = 14f, color: String = """{"m":4,"a":100}""", extra: String = "") =
        """{"text":"$text","x":0,"top":0,"height":18,"baseline":$baseline,"width":${text.length * 8},"rtl":false,
            "runs":[{"start":0,"end":${text.length},"x":0,"width":${text.length * 8},"size":16,"weight":400,"color":$color$extra}]}"""

    private fun box(y: Float, more: String) = """{"x":0,"y":$y,"w":126,"h":18,$more}"""

    private fun root(children: String, more: String = "") =
        Node.parse(JSONObject("""{"x":0,"y":0,"w":126,"h":126,"background":{"m":3,"a":100}$more,"children":[$children]}"""))

    private fun apply(node: Node, appId: String? = null): View =
        Inflater(context, links, now, elapsed, appId = appId).widget(node, Widgets.INSET).apply(context, FrameLayout(context))

    private fun all(view: View): List<View> =
        listOf(view) + if (view is ViewGroup) (0 until view.childCount).flatMap { all(view.getChildAt(it)) } else emptyList()

    private fun texts(view: View) = all(view).filterIsInstance<TextView>().filter { it !is Chronometer }.map { it.text.toString() }

    @Test
    fun each_line_is_a_text_view_placed_at_its_box_inside_the_content_margin() {
        val view = apply(root(box(0f, """"heading":2,"lines":[${line("On your shelf")}]""") + "," +
            box(30f, """"lines":[${line("3", extra = ""","tabular":true""")}]""")))
        assertEquals(listOf("On your shelf", "3"), texts(view))
        val three = all(view).filterIsInstance<TextView>().single { it.text.toString() == "3" }
        val density = context.resources.displayMetrics.density
        val margins = three.layoutParams as ViewGroup.MarginLayoutParams
        assertEquals(Math.round(Widgets.INSET * density), margins.leftMargin)
        val heading = all(view).filterIsInstance<TextView>().single { it.text.toString() == "On your shelf" }
        val above = heading.layoutParams as ViewGroup.MarginLayoutParams
        assertEquals("the kernel's 30 dp between the lines", Math.round(30 * density).toFloat(), (margins.topMargin - above.topMargin).toFloat(), 1f)
        assertTrue(heading.isAccessibilityHeading)
    }

    @Test
    fun a_widget_without_a_link_opens_the_app_and_a_root_link_takes_the_whole_tap() {
        val plain = apply(root(box(0f, """"lines":[${line("7")}]""")))
        assertTrue(plain.findViewById<View>(android.R.id.background).hasOnClickListeners())
        assertTrue(asked.isEmpty())
        apply(root(box(0f, """"lines":[${line("7")}]"""), more = ""","href":"/stats""""))
        assertEquals(listOf("/stats"), asked)
    }

    @Test
    fun a_link_inside_is_its_own_tap_target() {
        val view = apply(root(box(40f, """"href":"/book/1","children":[${box(0f, """"lines":[${line("Kindred")}]""")}]""")))
        assertEquals(listOf("/book/1"), asked)
        val clickable = all(view).filter { it.hasOnClickListeners() && it.id != android.R.id.background }
        assertEquals(1, clickable.size)
        assertEquals("Kindred", texts(clickable.single()).single())
    }

    @Test
    fun an_update_reapplied_to_the_views_the_launcher_has_replaces_the_content() {
        val inflater = Inflater(context, links, now, elapsed)
        val views = inflater.widget(root(box(0f, """"lines":[${line("4")}]""")), Widgets.INSET)
        val view = views.apply(context, FrameLayout(context))
        Inflater(context, links, now, elapsed).widget(root(box(0f, """"lines":[${line("5")}]""")), Widgets.INSET).reapply(context, view)
        assertEquals(listOf("5"), texts(view))
    }

    @Test
    fun a_countdown_ticks_while_its_instant_is_ahead_and_shows_the_kernels_text_after() {
        val ahead = apply(root(box(0f, """"time":{"datetime":${now + 300_000},"format":"countdown","align":"center"},"lines":[${line("5:00", extra = ""","weight":700,"letterSpacing":1.6""")}]""")))
        val clock = all(ahead).filterIsInstance<Chronometer>().single()
        assertTrue(clock.isCountDown)
        assertEquals(elapsed + 300_000, clock.base)
        assertEquals(Gravity.CENTER_HORIZONTAL or Gravity.TOP, clock.gravity)
        assertEquals(0.1f, clock.letterSpacing, 0.01f)
        val passed = apply(root(box(0f, """"time":{"datetime":${now - 1_000},"format":"countdown"},"lines":[${line("0:00")}]""")))
        assertTrue(all(passed).none { it is Chronometer })
        assertEquals(listOf("0:00"), texts(passed))
        // A timer is a duration: it counts up once its instant has passed.
        val timer = apply(root(box(0f, """"time":{"datetime":${now - 60_000},"format":"timer"},"lines":[${line("1:00")}]""")))
        assertFalse(all(timer).filterIsInstance<Chronometer>().single().isCountDown)
    }

    @Test
    fun a_role_is_the_modules_colour_resource_and_a_fixed_colour_its_light_value_by_day() {
        val view = apply(root(box(0f, """"lines":[${line("role")}]""") + "," +
            box(30f, """"lines":[${line("fixed", color = """{"l":-65536,"d":-16711936}""")}]""")))
        val role = all(view).filterIsInstance<TextView>().single { it.text.toString() == "role" }
        val expected = context.getColorStateList(R.color.exact_widget_role_4).defaultColor
        assertEquals(expected, role.currentTextColor)
        val fixed = all(view).filterIsInstance<TextView>().single { it.text.toString() == "fixed" }
        assertEquals(0xffff0000.toInt(), fixed.currentTextColor)
    }

    /** On Android 12 and 13 each role is a colour state list over the device's tonal palettes (`color-v31`), which
     * aapt does not check against the framework as it checks Android 14's aliases (`values-v34`). */
    @Test
    @Config(sdk = [31, 33])
    fun every_role_resolves_on_android_12_and_13_by_day_and_by_night() {
        for (night in listOf(false, true)) {
            val configuration = android.content.res.Configuration(context.resources.configuration)
            configuration.uiMode = (configuration.uiMode and android.content.res.Configuration.UI_MODE_NIGHT_MASK.inv()) or
                if (night) android.content.res.Configuration.UI_MODE_NIGHT_YES else android.content.res.Configuration.UI_MODE_NIGHT_NO
            val themed = context.createConfigurationContext(configuration)
            for (i in 0 until 36) {
                val id = themed.resources.getIdentifier("exact_widget_role_$i", "color", context.packageName)
                assertTrue("role $i", id != 0)
                assertTrue("role $i opaque", (themed.getColorStateList(id).defaultColor ushr 24) == 0xff)
            }
        }
    }

    @Test
    fun gradients_render_on_boxes_and_widget_root() {
        val linear = """{"kind":"linear","x0":0,"y0":0,"x1":126,"y1":18,"repeat":false,"stops":[
            {"at":0,"color":{"m":0,"a":100}},{"at":1,"color":{"m":12,"a":100}}]}"""
        val radial = """{"kind":"radial","cx":63,"cy":9,"rx":60,"ry":20,"stops":[
            {"at":0,"color":{"l":-65536,"d":-65536}},{"at":1,"color":{"l":0,"d":0}}]}"""
        val conic = """{"kind":"conic","cx":63,"cy":9,"from":45,"stops":[
            {"at":0,"color":{"l":-16776961,"d":-16776961}},{"at":1,"color":{"l":-16711936,"d":-16711936}}]}"""
        val view = apply(root(
            box(0f, """"radius":8,"gradients":[$linear,$radial]""") + "," +
                box(24f, """"radii":[[12,6],[4,4],[12,6],[4,4]],"gradients":[$conic]"""),
            more = ""","gradients":[$linear]""",
        ))
        assertEquals(View.GONE, view.findViewById<View>(R.id.exact_widget_fill).visibility)
        val rootPic = view.findViewById<ImageView>(R.id.exact_widget_fill_picture)
        assertEquals(View.VISIBLE, rootPic.visibility)
        assertNotNull(rootPic.drawable)
        val contentImages = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ImageView>()
        assertEquals(2, contentImages.size)
        assertTrue(contentImages.all { it.drawable != null })
    }

    @Test
    fun rounded_dashed_dotted_and_multicolor_borders_render_cleanly() {
        val rounded = box(0f, """"radius":8,"border":{"width":2,"color":{"m":0,"a":100}}""")
        val dashed = box(24f, """"radius":6,"border":{"width":2,"color":{"m":4,"a":100},"style":"dashed"}""")
        val multi = box(48f, """"radius":4,"borders":[
            {"width":2,"color":{"l":-65536,"d":-65536},"style":"solid"},
            {"width":2,"color":{"l":-16711936,"d":-16711936},"style":"dotted"},
            {"width":2,"color":{"l":-16776961,"d":-16776961},"style":"dashed"},
            {"width":0,"color":{"l":0,"d":0},"style":"none"}]""")
        val singleSide = box(72f, """"borders":[
            {"width":0,"color":{"l":0,"d":0},"style":"none"},
            {"width":0,"color":{"l":0,"d":0},"style":"none"},
            {"width":1,"color":{"m":10,"a":100},"style":"solid"},
            {"width":0,"color":{"l":0,"d":0},"style":"none"}]""")
        val view = apply(root("$rounded,$dashed,$multi,$singleSide"))
        val images = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ImageView>()
        assertEquals(4, images.size)
        // Rounded single-colour border keeps live Material tinting via imageTintList.
        assertNotNull(images[0].imageTintList)
        assertNotNull(images[1].imageTintList)
    }

    @Test
    fun symbols_and_confined_raster_images_render_and_unsafe_paths_are_refused() {
        val appId = "dev.exact.testwidget"
        val dataRoot = File(context.filesDir, "data/exact/$appId/data").apply { mkdirs() }
        val photo = File(dataRoot, "cover.png")
        Bitmap.createBitmap(16, 16, Bitmap.Config.ARGB_8888).apply {
            eraseColor(0xFF336699.toInt())
            photo.outputStream().use { compress(Bitmap.CompressFormat.PNG, 100, it) }
        }
        val outside = File(context.filesDir, "secret.png").apply {
            Bitmap.createBitmap(8, 8, Bitmap.Config.ARGB_8888).apply {
                eraseColor(0xFFFF0000.toInt())
                outputStream().use { compress(Bitmap.CompressFormat.PNG, 100, it) }
            }
        }
        val escapeLink = File(dataRoot, "escape.png")
        escapeLink.delete()
        Files.createSymbolicLink(escapeLink.toPath(), outside.toPath())

        try {
            val symBox = """{"x":0,"y":0,"w":24,"h":24,"label":"Star","image":{
                "src":"symbol:star","fit":"contain","color":{"m":0,"a":100},
                "contentBox":[0,0,24,24],"position":[0.5,0,0.5,0],
                "symbol":{"paths":[[["M",12,2],["L",15,9],["L",22,9],["L",16,14],["L",18,21],["L",12,17],["L",6,21],["L",8,14],["L",2,9],["L",9,9],["Z"]]],
                    "viewBox":[0,0,24,24],"filled":true,"evenOdd":false,"mirror":false,"weight":400,"rect":[0,0,24,24]}}}"""
            val rasterBox = """{"x":32,"y":0,"w":40,"h":40,"label":"Cover","image":{
                "src":"app:/data/cover.png","fit":"cover","contentBox":[0,0,40,40],"position":[0.5,0,0.5,0],
                "contentRadii":[[8,8],[8,8],[8,8],[8,8]]}}"""
            val traversalBox = """{"x":80,"y":0,"w":20,"h":20,"image":{
                "src":"app:/data/../../../secret.png","fit":"cover","contentBox":[0,0,20,20]}}"""
            val symlinkBox = """{"x":104,"y":0,"w":20,"h":20,"image":{
                "src":"app:/data/escape.png","fit":"cover","contentBox":[0,0,20,20]}}"""

            val view = apply(root("$symBox,$rasterBox,$traversalBox,$symlinkBox"), appId = appId)
            val contentImages = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ImageView>()
            // Only the symbol and the confined cover.png render; traversal and symlink escape produce no view.
            assertEquals(2, contentImages.size)
            assertEquals("Star", contentImages[0].contentDescription)
            assertNotNull("symbol keeps live role tint", contentImages[0].imageTintList)
            assertEquals("Cover", contentImages[1].contentDescription)
        } finally {
            escapeLink.delete()
            photo.delete()
            outside.delete()
        }
    }

    @Test
    fun progress_renders_indeterminate_circular_and_interval_modes() {
        val det = box(0f, """"label":"Sync","progress":{"value":0.4,"max":1.0,"color":{"m":0,"a":100}}""")
        val indet = box(24f, """"label":"Loading","progress":{"value":0,"max":1,"indeterminate":true,"color":{"m":0,"a":100}}""")
        val ring = """{"x":0,"y":50,"w":40,"h":40,"label":"Goal","progress":{"value":0.75,"max":1.0,"circular":true,"color":{"m":0,"a":100}}}"""
        val interval = box(96f, """"label":"Countdown","progress":{"value":0,"max":1,"start":${now - 25_000},"end":${now + 75_000},"format":"countdown","color":{"m":0,"a":100}}""")
        val view = apply(root("$det,$indet,$ring,$interval"))
        val bars = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ProgressBar>()
        assertEquals(3, bars.size)
        assertFalse(bars[0].isIndeterminate)
        assertEquals(400, bars[0].progress)
        assertTrue(bars[1].isIndeterminate)
        // Interval countdown 25% elapsed => 75% remaining => 750/1000.
        assertEquals(750, bars[2].progress)
        val ringImg = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ImageView>().single()
        assertEquals("Goal", ringImg.contentDescription)
        assertNotNull(ringImg.imageTintList)
    }

    @Test
    fun text_supports_letter_spacing_decorations_families_and_midword_or_rtl_colors() {
        val nativeStyled = box(0f, """"lines":[${line("Tracked", extra = ""","letterSpacing":1.6,"underline":true,"strike":true,"family":"monospace"""")}]""")
        val midWord = box(24f, """"lines":[{"text":"redblue","x":0,"top":0,"height":18,"baseline":14,"width":56,"rtl":false,"runs":[
            {"start":0,"end":3,"x":0,"width":24,"size":16,"color":{"m":4,"a":100}},
            {"start":3,"end":7,"x":24,"width":32,"size":16,"color":{"m":5,"a":100}}]}]""")
        val rtlSplit = box(48f, """"lines":[{"text":"مرحبا بك","x":0,"top":0,"height":18,"baseline":14,"width":64,"rtl":true,"runs":[
            {"start":0,"end":5,"x":0,"width":32,"size":16,"color":{"m":4,"a":100}},
            {"start":5,"end":8,"x":32,"width":32,"size":16,"color":{"m":5,"a":100}}]}]""")
        val rtlNative = box(72f, """"lines":[{"text":"مرحبا بك","x":0,"top":0,"height":18,"baseline":14,"width":80,"rtl":true,"runs":[
            {"start":0,"end":5,"x":40,"width":40,"size":16,"weight":700,"color":{"m":4,"a":100}},
            {"start":5,"end":8,"x":0,"width":40,"size":16,"weight":400,"color":{"m":4,"a":100}}]}]""")
        val view = apply(root("$nativeStyled,$midWord,$rtlSplit,$rtlNative"))
        val tv = all(view).filterIsInstance<TextView>().single { it.text.toString() == "Tracked" }
        assertEquals(0.1f, tv.letterSpacing, 0.01f)
        // Multi-run single-color RTL line anchors at visual left edge (x = 0, not logical run[0].x = 40) with full width.
        val rtlTv = all(view).filterIsInstance<TextView>().single { it.text.toString() == "مرحبا بك" }
        assertEquals("مرحبا بك", rtlTv.contentDescription)
        val rtlParams = rtlTv.layoutParams as ViewGroup.MarginLayoutParams
        val tvParams = tv.layoutParams as ViewGroup.MarginLayoutParams
        assertEquals(tvParams.leftMargin, rtlParams.leftMargin)
        assertTrue("RTL multi-run TextView width >= 80dp", rtlParams.width >= 80)
        val spanned = tv.text as Spanned
        assertEquals(1, spanned.getSpans(0, spanned.length, UnderlineSpan::class.java).size)
        assertEquals(1, spanned.getSpans(0, spanned.length, StrikethroughSpan::class.java).size)
        val bitmapLines = all(view.findViewById(R.id.exact_widget_content)).filterIsInstance<ImageView>()
        assertEquals(2, bitmapLines.size)
        assertEquals("redblue", bitmapLines[0].contentDescription)
        assertEquals("مرحبا بك", bitmapLines[1].contentDescription)
    }

    @Test
    fun overlapping_opacity_and_clip_path_composite_while_preserving_nested_links() {
        val card = """{"x":0,"y":0,"w":120,"h":60,"opacity":0.5,"background":{"m":7,"a":100},"radius":12,"children":[
            {"x":8,"y":8,"w":100,"h":20,"href":"/inside","lines":[${line("Dimmed card")}]}]}"""
        val clipped = """{"x":0,"y":70,"w":40,"h":40,"background":{"m":0,"a":100},
            "clipPath":{"evenOdd":false,"ops":[["M",20,0],["L",40,40],["L",0,40],["Z"]]},
            "children":[${box(10f, """"lines":[${line("Hi")}]""")}]}"""
        val emptyClip = """{"x":50,"y":70,"w":40,"h":40,"background":{"m":0,"a":100},"clipPath":{"empty":true}}"""
        val view = apply(root("$card,$clipped,$emptyClip"))
        assertEquals(listOf("/inside"), asked)
        val content = view.findViewById<ViewGroup>(R.id.exact_widget_content)
        val images = all(content).filterIsInstance<ImageView>()
        assertEquals("two composited subtrees, empty clip omitted", 2, images.size)
        // Nested link text is announced once on the clickable overlay, not duplicated on the parent composite image.
        assertNull(images[0].contentDescription)
        val nestedClickable = all(content).filter { it.hasOnClickListeners() }
        assertEquals(1, nestedClickable.size)
        assertEquals("Dimmed card", nestedClickable[0].contentDescription)
    }

    @Test
    fun talkback_honors_hidden_and_avoids_duplicating_multiline_text() {
        val twoLines = """{"x":0,"y":0,"w":120,"h":40,"lines":[${line("First line", baseline = 14f)},${line("Second line", baseline = 34f)}]}"""
        val hiddenNode = """{"x":0,"y":50,"w":120,"h":20,"hidden":true,"lines":[${line("Decorative")}]}"""
        val view = apply(root("$twoLines,$hiddenNode"))
        val tvs = all(view).filterIsInstance<TextView>()
        val first = tvs.single { it.text.toString() == "First line" }
        val second = tvs.single { it.text.toString() == "Second line" }
        val decorative = tvs.single { it.text.toString() == "Decorative" }
        assertEquals("First line Second line", first.contentDescription)
        assertEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, second.importantForAccessibility)
        assertEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, decorative.importantForAccessibility)

        // Wrapped lines from the kernel often keep a trailing space; TalkBack must receive single spaces.
        val wrapped = """"lines":[${line("On ", baseline = 14f)},${line("your ", baseline = 32f)},${line("shelf", baseline = 50f)}]"""
        val wrappedViews = all(apply(root(box(0f, wrapped)))).filterIsInstance<TextView>()
        assertEquals("On your shelf", wrappedViews.first().contentDescription)
    }

    @Test
    fun unrecognized_picture_tag_still_fails_the_render_by_name() {
        fun refused(node: Node) = assertThrows(Unsupported::class.java) { apply(node) }.message!!
        assertTrue(refused(root(box(0f, """"picture":["unknown-feature"]"""))).contains("unknown-feature"))
        val spaced = """{"text":"red blue","x":0,"top":0,"height":18,"baseline":14,"width":64,"rtl":false,"runs":[
            {"start":0,"end":4,"x":0,"width":32,"size":16,"color":{"m":4,"a":100}},
            {"start":4,"end":8,"x":32,"width":32,"size":16,"color":{"m":5,"a":100}}]}"""
        assertEquals(listOf("red ", "blue"), texts(apply(root(box(0f, """"lines":[$spaced]""")))))
    }

    @Test
    fun keyguard_mode_redacts_private_nodes_and_preserves_public_subtrees() {
        val privateText = """{"x":0,"y":0,"w":120,"h":20,"href":"exact-widget:refresh","lines":[${line("Secret balance")}]}"""
        val publicText = """{"x":0,"y":30,"w":120,"h":20,"privacy":"public","lines":[${line("Next train 4m")}]}"""
        // Public composited opacity group containing a private child must still redact the private child & strip its href.
        val composited = """{"x":0,"y":60,"w":120,"h":40,"privacy":"public","opacity":0.8,"background":{"m":7,"a":100},"children":[
            {"x":4,"y":4,"w":110,"h":16,"privacy":"public","lines":[${line("Public header")}]},
            {"x":4,"y":22,"w":110,"h":16,"privacy":"private","href":"exact-widget:refresh","lines":[${line("Hidden SSN")}]}]}"""
        val node = Node.parse(JSONObject("""{"x":0,"y":0,"w":160,"h":120,"href":"exact-widget:refresh","children":[$privateText,$publicText,$composited]}"""))
        val rendered = Inflater(context, links, now, 0L, keyguard = true).widget(node, 16f).apply(context, FrameLayout(context))
        assertEquals(listOf("Next train 4m"), texts(rendered))
        val publicTv = all(rendered).filterIsInstance<TextView>().single { it.text.toString() == "Next train 4m" }
        assertEquals("Next train 4m", publicTv.contentDescription)
        assertTrue(publicTv.importantForAccessibility != View.IMPORTANT_FOR_ACCESSIBILITY_NO)
        // Redacted root & child refresh links must not be requested on keyguard.
        assertEquals(emptyList<String>(), asked)
        // Composited image exposes only public header to TalkBack, never "Hidden SSN".
        val descs = all(rendered).mapNotNull { it.contentDescription?.toString() }
        assertTrue("public header present in TalkBack: $descs", descs.any { it.contains("Public header") })
        assertFalse("private descendant never leaks to TalkBack: $descs", descs.any { it.contains("Hidden SSN") || it.contains("Secret balance") })
        assertEquals("Unlock to view", rendered.findViewById<View>(android.R.id.background).contentDescription)
    }

    @Test
    fun unavailable_placeholder_shows_open_app_prompt_without_leaking_props() {
        val rendered = Inflater.unavailable(context, links.open()).apply(context, FrameLayout(context))
        val shown = texts(rendered)
        assertEquals(1, shown.size)
        assertTrue("shows Open <app>: ${shown[0]}", shown[0].startsWith("Open "))
    }
}

package exact.android

import android.graphics.fonts.FontVariationAxis
import android.graphics.text.PositionedGlyphs.NO_OVERRIDE
import exact.android.ExactFontRegistry.FontAsset
import java.nio.ByteBuffer

internal object FontWeightAxisTest {
    fun run() {
        val path = "app_assets/fonts/Variable.ttf"
        val full = FontAsset(path, 100, 900)
        val families = mapOf(
            "Full" to full,
            "Limited" to FontAsset(path, 400, 700),
            "Static" to FontAsset("app_assets/fonts/Regular.ttf"),
        )
        fun select(vararg members: String) = ExactFontRegistry.resolveStackAssetPathWith(
            members = members.toList(),
            lookupAsset = families::get,
            isInstalled = { it == "Roboto" },
        )
        requireHybridEquals(null, select("sans-serif", "Full"), "generic before bundled")
        requireHybridEquals(null, select("Roboto", "Full"), "installed before bundled")
        requireHybridEquals(full, select("Missing", "Full", "sans-serif"), "missing family falls through")
        requireHybridEquals(full, select("Full", "sans-serif"), "bundled before generic")

        fun axis(family: String, weight: Int) = checkNotNull(select(family)).weightAxisFor(weight)
        requireHybridEquals("'wght' 900", axis("Full", 900), "full range of a shared file")
        requireHybridEquals("'wght' 700", axis("Limited", 900), "upper limit of the selected family")
        requireHybridEquals("'wght' 400", axis("Limited", 100), "lower limit of the selected family")
        requireHybridEquals("'wght' 525", axis("Limited", 525), "intermediate weight")
        requireHybridEquals("'wght' 400", axis("Full", 400), "the file default can differ from 400")
        requireHybridEquals(null, axis("Static", 700), "a face of one weight has no axis to set")

        val limited = checkNotNull(select("Limited"))
        requireHybridEquals("'wght' 400", full.glyphAxes(400, ""), "regular glyphs use the measured weight")
        requireHybridEquals("'wght' 700", limited.glyphAxes(900, ""), "glyphs use the same upper limit")
        val shaped = "'wght' 525,'opsz' 14"
        requireHybridEquals(shaped, limited.glyphAxes(700, shaped), "preserve the shaper's axes")

        val sizes = ExactFontRegistry.readOpticalSizes(file("wght" to 100..900, "opsz" to 14..32))
        requireHybridEquals(
            listOf("'opsz' 14.0", "'opsz' 20.0", "'opsz' 32.0"),
            listOf(12, 20, 48).map { ExactFontRegistry.opticalAxis(sizes, it) },
            "the drawing for a size stays within those of the file",
        )
        for (plain in listOf(file("wght" to 100..900), file())) {
            val none = ExactFontRegistry.readOpticalSizes(plain)
            requireHybridEquals(null, ExactFontRegistry.opticalAxis(none, 20), "a file with one drawing for every size")
        }
        requireHybridEquals(
            listOf(17, 18, 0), listOf(opticalSize(8, 17.4f), opticalSize(8, 17.6f), opticalSize(0, 17.4f)),
            "whole pixels for a font of the app, none for a generic family",
        )

        val shaper = Tier2Shaper()
        val width = FontVariationAxis("wdth", 100f)
        val roboto = arrayOf(width)
        requireHybridEquals(
            "'wdth' 100.0,'wght' 700.0,'ital' 1.0", shaper.glyphAxes(roboto, 700f, 1f),
            "bold italic with the same base font as regular",
        )
        val varied = arrayOf(FontVariationAxis("wght", 500f), width, FontVariationAxis("ital", 1f))
        requireHybridEquals(
            "'wdth' 100.0,'wght' 400.0,'ital' 0.0", shaper.glyphAxes(varied, 400f, 0f),
            "replace both axes once, including an explicit upright override",
        )
        requireHybridEquals(
            "'wght' 500.0,'wdth' 100.0,'ital' 0.0", shaper.glyphAxes(varied, NO_OVERRIDE, 0f),
            "leave the fallback font's weight alone",
        )
        requireHybridEquals("'wght' 525.0", shaper.glyphAxes(null, 525f, NO_OVERRIDE), "weight alone")
        requireHybridEquals("'wdth' 100.0", shaper.glyphAxes(roboto, NO_OVERRIDE, NO_OVERRIDE), "original axes")
        requireHybridEquals("", shaper.glyphAxes(null, NO_OVERRIDE, NO_OVERRIDE), "static face")

        val inter = shaper.glyphKey("stack:Inter:w700", null, 0, "'wght' 700.0")
        requireHybridEquals("stack:Inter:w700#0?'wght' 700.0", inter, "app font")
        val italic = shaper.glyphKey("sans-serif:italic", "/system/fonts/Roboto-Regular.ttf", 0, "'ital' 1.0")
        requireHybridEquals("/system/fonts/Roboto-Regular.ttf#0?'ital' 1.0", italic, "system font")
        requireHybridEquals("stack:Inter", shaper.glyphKey("stack:Inter", null, 0, ""), "plain app font")
        requireHybridEquals("/a.ttc#2", shaper.glyphKey("sans-serif", "/a.ttc", 2, ""), "font collection")
    }

    /** The header of a font file and, where it has axes, its table of them. */
    private fun file(vararg axes: Pair<String, IntRange>): ByteBuffer {
        val font = ByteBuffer.allocate(60 + axes.size * 20)
        font.putInt(0x00010000).putShort(2).position(12)
        for (tag in listOf("cmap", if (axes.isEmpty()) "glyf" else "fvar")) {
            font.put(tag.toByteArray()).putInt(0).putInt(44).putInt(font.capacity() - 44)
        }
        font.putInt(0x00010000).putShort(16).putShort(2).putShort(axes.size.toShort()).putShort(20).putInt(0)
        for ((tag, range) in axes) {
            font.put(tag.toByteArray())
            for (value in listOf(range.first, range.first, range.last, 0)) font.putInt(value shl 16)
        }
        return font
    }
}

package dev.exact.widgets

import android.app.PendingIntent
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.drawable.Icon
import android.text.SpannableString
import android.text.Spanned
import android.text.style.AbsoluteSizeSpan
import android.text.style.StrikethroughSpan
import android.text.style.TextAppearanceSpan
import android.text.style.UnderlineSpan
import android.util.TypedValue
import android.util.TypedValue.COMPLEX_UNIT_DIP
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.RemoteViews
import java.io.File
import kotlin.math.abs
import kotlin.math.roundToInt

/** Paint the launcher's views cannot draw yet (LLP 1126.003 D2): the render fails, and the provider shows the last good
 * entry or its placeholder rather than drawing the widget otherwise. */
internal class Unsupported(what: String) : Exception("not drawn on Android yet: $what")

/** Where a widget's taps go (LLP 1126.003 D6): a link's URL, else the app. */
internal interface Links {
    fun open(): PendingIntent
    fun link(href: String, index: Int): PendingIntent
}

/**
 * A snapshot tree as `RemoteViews` (LLP 1126.003 D2, D3): every view placed flat in the widget's content by margin and
 * size, nesting only for a box that clips or a link's box; one single-line `TextView` per kernel line and colour, at
 * the kernel's baseline; colour roles as the module's colour resources, which the launcher resolves. Geometry that
 * `RemoteViews` cannot express directly (gradients, rounded/dashed/dotted borders, elliptical/shaped outlines,
 * `clip-path`, symbols, rasters, circular rings, bundled fonts, mid-word/RTL colour changes, and composited opacity
 * groups) renders through [Painter] as live-tinted alpha masks or dual light/dark `Icon`s.
 */
@android.annotation.TargetApi(31)
internal class Inflater(
    private val context: Context,
    private val links: Links,
    private val nowMs: Double,
    private val elapsedMs: Long,
    bitmapScale: Float = context.resources.displayMetrics.density.coerceAtMost(3f),
    appId: String? = null,
    assetRoots: List<File> = emptyList(),
    bitmapBudget: Painter.Budget = Painter.Budget(),
    private val keyguard: Boolean = false,
) {
    private val pkg = context.packageName
    private val density = context.resources.displayMetrics.density
    private val painter = Painter(context, ROLES, bitmapScale, appId, assetRoots, bitmapBudget)
    private var linkIndex = 0
    private var redactedAny = false

    /** The widget: [root] laid out at the launcher's size less [inset] a side, the system's content margin. */
    fun widget(root: Node, inset: Float): RemoteViews {
        val views = RemoteViews(pkg, R.layout.exact_widget_root)
        // The entry's root background (solid or gradient) fills the widget edge-to-edge under its system clip.
        val rootGradient = if (root.gradients.isNotEmpty()) {
            val fullW = root.width + 2f * inset
            val fullH = root.height + 2f * inset
            painter.renderBackground(
                fullW, fullH, root.background, root.gradients,
                List(4) { Radius(0f, 0f) }, null, null, root.opacity, offsetX = inset, offsetY = inset,
            )
        } else null
        if (rootGradient != null) {
            views.setViewVisibility(R.id.exact_widget_fill, View.GONE)
            views.setViewVisibility(R.id.exact_widget_fill_picture, View.VISIBLE)
            setDualBitmap(views, R.id.exact_widget_fill_picture, rootGradient)
        } else {
            views.setViewVisibility(R.id.exact_widget_fill, View.VISIBLE)
            views.setViewVisibility(R.id.exact_widget_fill_picture, View.GONE)
            // Always reset tint and alpha on exact_widget_fill so reapply() never leaks a previous render's fill/alpha.
            val bg = root.background ?: Color(3, 100, 0, 0)
            color(views, R.id.exact_widget_fill, "setImageTintList", bg, root.opacity, forceAlpha = true)
        }
        val rootPublic = root.privacy == "public"
        // On a locked keyguard, never attach a redacted root href (e.g. exact-widget:refresh); taps unlock & open the app.
        val rootIntent = if (!keyguard || rootPublic) root.href?.let { links.link(it, linkIndex++) } ?: links.open()
        else links.open()
        views.setOnClickPendingIntent(android.R.id.background, rootIntent)
        // The launcher reapplies an update to the views it has, where `addView` appends: the content starts empty.
        views.removeAllViews(R.id.exact_widget_content)
        contents(views, R.id.exact_widget_content, root, inset, inset, 1, 1f, hidden = root.hidden, isPublic = rootPublic, isRoot = true)
        if (redactedAny) {
            views.setContentDescription(android.R.id.background, "Unlock to view")
        }
        return views
    }

    private fun contents(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        ox: Float,
        oy: Float,
        depth: Int,
        opacity: Float,
        hidden: Boolean,
        isPublic: Boolean = false,
        isRoot: Boolean = false,
    ) {
        node.picture.firstOrNull()?.let { throw Unsupported(it) }
        if (node.clipPath?.empty == true) return
        val x = ox + node.x
        val y = oy + node.y
        val isHidden = hidden || node.hidden
        val alpha = opacity * node.opacity
        val publicNode = when (node.privacy) {
            "public" -> true
            "private", "sensitive" -> false
            else -> isPublic
        }

        if (!isRoot && shouldCompositeSubtree(node, depth)) {
            compositeSubtree(parent, parentId, node, x, y, alpha, isHidden, publicNode)
            return
        }

        val allowHref = !keyguard || publicNode
        val hasActiveHref = allowHref && node.href != null
        if (!isRoot && (node.clip || hasActiveHref) && depth < MAX_DEPTH) {
            val box = RemoteViews(pkg, if (node.clip) R.layout.exact_widget_box else R.layout.exact_widget_link)
            place(box, R.id.exact_widget_view, x, y, node.width, node.height)
            if (node.clip) box.setViewOutlinePreferredRadius(R.id.exact_widget_view, node.radius, COMPLEX_UNIT_DIP)
            val activeHref = if (allowHref) node.href else null
            if (activeHref != null) box.setOnClickPendingIntent(R.id.exact_widget_view, links.link(activeHref, linkIndex++))
            val containerLabeled = !isHidden && node.label != null && node.image == null && node.lines.isEmpty() && node.progress == null
            if (containerLabeled && allowHref) box.setContentDescription(R.id.exact_widget_view, node.label)
            own(box, R.id.exact_widget_view, node, 0f, 0f, depth + 1, alpha, describe = !isHidden && !containerLabeled, hidden = isHidden, isPublic = publicNode)
            parent.addView(parentId, box)
            return
        }
        own(parent, parentId, node, x, y, depth, alpha, describe = !isRoot && !isHidden, hidden = isHidden, isPublic = publicNode, isRoot = isRoot)
    }

    /** Whether [node] must render offscreen into one composited layer rather than separate child views. */
    private fun shouldCompositeSubtree(node: Node, depth: Int): Boolean {
        if (hasLiveChronometer(node)) return false
        if (node.opacity < 1f && overlaps(node)) return true
        val hasContent = node.children.isNotEmpty() || node.lines.isNotEmpty() || node.progress != null || node.image != null
        if (node.clipPath != null && hasContent) return true
        if (node.clip && !node.hasUniformRoundCorners() && hasContent) return true
        if (depth >= MAX_DEPTH && (node.clip || node.href != null)) return true
        return false
    }

    private fun hasLiveChronometer(node: Node): Boolean {
        if (node.time != null && isLiveTime(node.time) && node.lines.isNotEmpty()) return true
        return node.children.any(::hasLiveChronometer)
    }

    private fun isLiveTime(time: Time): Boolean =
        (time.format == "timer" || time.format == "countdown") && (time.format == "timer" || time.datetime > nowMs)

    private fun subtreeHasRedactedLeaf(node: Node, parentPublic: Boolean): Boolean {
        if (node.clipPath?.empty == true) return false
        val publicNode = when (node.privacy) {
            "public" -> true
            "private", "sensitive" -> false
            else -> parentPublic
        }
        if (!publicNode && (node.image != null || node.lines.isNotEmpty() || node.progress != null)) return true
        return node.children.any { subtreeHasRedactedLeaf(it, publicNode) }
    }

    private fun compositeSubtree(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        x: Float,
        y: Float,
        alpha: Float,
        hidden: Boolean,
        publicNode: Boolean,
    ) {
        if (keyguard && subtreeHasRedactedLeaf(node, publicNode)) redactedAny = true
        val rendered = painter.renderSubtree(
            node, alpha / node.opacity.coerceAtLeast(1e-6f), nowMs,
            keyguard = keyguard, parentPublic = publicNode,
        ) ?: return
        val allowHref = !keyguard || publicNode
        val activeHref = if (allowHref) node.href else null
        // Exclude descendant link text from the parent image so TalkBack announces nested links once on their overlays.
        val desc = if (hidden) null else subtreeDescription(node, skipChildLinks = true, parentPublic = publicNode)
        val layout = if (desc != null || activeHref != null) R.layout.exact_widget_image else R.layout.exact_widget_image_silent
        val view = RemoteViews(pkg, layout)
        place(view, R.id.exact_widget_view, x, y, node.width, node.height)
        setDualBitmap(view, R.id.exact_widget_view, rendered)
        if (desc != null) view.setContentDescription(R.id.exact_widget_view, desc)
        activeHref?.let { view.setOnClickPendingIntent(R.id.exact_widget_view, links.link(it, linkIndex++)) }
        parent.addView(parentId, view)
        // Preserve descendant tap targets over the composited bitmap, clipped to ancestor overflow bounds.
        val initialClip = if (node.clip) floatArrayOf(x, y, x + node.width, y + node.height) else null
        addLinkOverlays(parent, parentId, node, x, y, isRoot = true, hidden = hidden, clipRect = initialClip, parentPublic = publicNode)
    }

    private fun addLinkOverlays(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        ox: Float,
        oy: Float,
        isRoot: Boolean,
        hidden: Boolean,
        clipRect: FloatArray?,
        parentPublic: Boolean = false,
    ) {
        if (node.clipPath?.empty == true) return
        val x = if (isRoot) ox else ox + node.x
        val y = if (isRoot) oy else oy + node.y
        val isHidden = hidden || node.hidden
        val publicNode = when (node.privacy) {
            "public" -> true
            "private", "sensitive" -> false
            else -> parentPublic
        }
        if (!isRoot && node.href != null && (!keyguard || publicNode)) {
            var left = x
            var top = y
            var right = x + node.width
            var bottom = y + node.height
            if (clipRect != null) {
                left = maxOf(left, clipRect[0])
                top = maxOf(top, clipRect[1])
                right = minOf(right, clipRect[2])
                bottom = minOf(bottom, clipRect[3])
            }
            if (right > left && bottom > top) {
                val hit = RemoteViews(pkg, R.layout.exact_widget_link)
                place(hit, R.id.exact_widget_view, left, top, right - left, bottom - top)
                hit.setOnClickPendingIntent(R.id.exact_widget_view, links.link(node.href, linkIndex++))
                if (!isHidden) subtreeDescription(node, parentPublic = publicNode)?.let { hit.setContentDescription(R.id.exact_widget_view, it) }
                parent.addView(parentId, hit)
            }
        }
        val childClip = if (node.clip) {
            if (clipRect == null) floatArrayOf(x, y, x + node.width, y + node.height)
            else floatArrayOf(maxOf(clipRect[0], x), maxOf(clipRect[1], y), minOf(clipRect[2], x + node.width), minOf(clipRect[3], y + node.height))
        } else clipRect
        for (child in node.children) addLinkOverlays(parent, parentId, child, x, y, isRoot = false, hidden = isHidden, clipRect = childClip, parentPublic = publicNode)
    }

    private fun subtreeDescription(
        node: Node,
        skipChildLinks: Boolean = false,
        isRoot: Boolean = true,
        parentPublic: Boolean = false,
    ): String? {
        if (node.hidden || node.clipPath?.empty == true) return null
        val publicNode = when (node.privacy) {
            "public" -> true
            "private", "sensitive" -> false
            else -> parentPublic
        }
        if (skipChildLinks && !isRoot && node.href != null && (!keyguard || publicNode)) return null
        val parts = mutableListOf<String>()
        if (!keyguard || publicNode) {
            node.label?.let { return it }
            if (node.lines.isNotEmpty()) {
                val joined = node.lines.map { it.text.trim() }.filter { it.isNotEmpty() }.joinToString(" ")
                if (joined.isNotEmpty()) parts.add(joined)
            }
        }
        for (child in node.children) subtreeDescription(child, skipChildLinks, isRoot = false, parentPublic = publicNode)?.let { parts.add(it) }
        return parts.joinToString(" ").ifEmpty { null }
    }

    /** The node's own paint and content at (x, y) in `parentId`'s box, then its children. */
    private fun own(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        x: Float,
        y: Float,
        depth: Int,
        alpha: Float,
        describe: Boolean,
        hidden: Boolean,
        isPublic: Boolean = false,
        isRoot: Boolean = false,
    ) {
        val redacted = keyguard && !isPublic
        if (!isRoot) {
            if (node.gradients.isNotEmpty()) {
                painter.renderBackground(
                    node.width, node.height, node.background, node.gradients,
                    node.cornerRadii(), node.outline, node.clipPath, alpha,
                )?.let { bg ->
                    val fill = RemoteViews(pkg, R.layout.exact_widget_image_silent)
                    place(fill, R.id.exact_widget_view, x, y, node.width, node.height)
                    setDualBitmap(fill, R.id.exact_widget_view, bg)
                    parent.addView(parentId, fill)
                }
            } else node.background?.let { background ->
                if (node.hasUniformRoundCorners() && node.clipPath == null) {
                    val fill = RemoteViews(pkg, R.layout.exact_widget_paint)
                    place(fill, R.id.exact_widget_view, x, y, node.width, node.height)
                    fill.setViewOutlinePreferredRadius(R.id.exact_widget_view, node.radius, COMPLEX_UNIT_DIP)
                    paint(fill, R.id.exact_widget_view, background, alpha)
                    parent.addView(parentId, fill)
                } else {
                    painter.renderSolidMask(node)?.let { mask ->
                        val fill = RemoteViews(pkg, R.layout.exact_widget_image_silent)
                        place(fill, R.id.exact_widget_view, x, y, node.width, node.height)
                        setBitmapIcon(fill, R.id.exact_widget_view, mask)
                        paint(fill, R.id.exact_widget_view, background, alpha)
                        parent.addView(parentId, fill)
                    }
                }
            }
        }
        renderBorders(parent, parentId, node, x, y, alpha)

        if (redacted) {
            node.image?.let {
                redactedAny = true
                redactionPill(parent, parentId, x, y, node.width, node.height, minOf(node.width, node.height) / 4f, alpha)
            }
            for (line in node.lines) {
                val first = line.runs.firstOrNull() ?: continue
                val last = line.runs.last()
                redactedAny = true
                val pillH = (first.size * 0.85f).coerceAtLeast(6f)
                val pillW = (last.x + last.width - first.x).coerceAtLeast(pillH)
                val pillY = y + (line.baseline - pillH * 0.85f).coerceAtLeast(0f)
                redactionPill(parent, parentId, x + first.x, pillY, pillW, pillH, pillH / 2f, alpha)
            }
            node.progress?.let {
                redactedAny = true
                redactionPill(parent, parentId, x, y, node.width, node.height, minOf(node.width, node.height) / 2f, alpha)
            }
            // Preserve ancestor `hidden` flag so `data-privacy="public"` descendants stay accessible to TalkBack.
            for (child in node.children) contents(parent, parentId, child, x, y, depth, alpha, hidden = hidden, isPublic = isPublic)
            return
        }

        var described = !describe || hidden
        val description = if (hidden) null else (node.label ?: node.lines.map { it.text.trim() }.filter { it.isNotEmpty() }.joinToString(" ").ifEmpty { null })

        node.image?.let { img ->
            renderImage(parent, parentId, node, img, x, y, alpha, hidden, if (!described) node.label else null)
            if (node.label != null) described = true
        }

        // Contract's countdown stops at zero and its timer is an absolute duration; a `Chronometer` does neither, so it
        // draws a countdown only while its instant is ahead and the kernel's text after (LLP 1126.003 D6).
        val countdown = node.time?.takeIf(::isLiveTime)
        for ((i, line) in node.lines.withIndex()) {
            if (countdown != null && i == 0 && line.runs.isNotEmpty()) {
                parent.addView(parentId, chronometer(line, countdown, x, y, alpha, hidden, if (!described) node.label else null))
                described = true
                continue
            }
            if (canRenderNatively(line)) {
                for (group in groups(line)) {
                    val shown = spanned(line, group)
                    val first = group.first()
                    val letterSpacingEm = if (first.size > 0f) first.letterSpacing / first.size else 0f
                    val speak = !hidden && !described
                    val textView = text(shown, group, line.rtl, node.heading != null && speak, silent = !speak, alpha = alpha, letterSpacingEm = letterSpacingEm)
                    if (speak && description != null) {
                        textView.setContentDescription(R.id.exact_widget_view, description)
                    }
                    if (speak) described = true
                    val drawn = measure(shown, first.size, line.rtl, letterSpacingEm)
                    val left = group.minOf { it.x }
                    val width = group.maxOf { it.x + it.width } - left
                    place(textView, R.id.exact_widget_view, x + left, y + line.baseline - drawn.baseline,
                        maxOf(width, drawn.width) + SLACK, drawn.height)
                    parent.addView(parentId, textView)
                }
            } else {
                painter.renderTextLine(line, alpha)?.let { rendered ->
                    val speak = !hidden && !described && description != null
                    val view = RemoteViews(pkg, if (speak) R.layout.exact_widget_image else R.layout.exact_widget_image_silent)
                    place(view, R.id.exact_widget_view, x + rendered.x, y + rendered.y, rendered.width, rendered.height)
                    if (rendered.maskColor != null) {
                        setBitmapIcon(view, R.id.exact_widget_view, rendered.bitmaps.light)
                        paint(view, R.id.exact_widget_view, rendered.maskColor, alpha)
                    } else {
                        setDualBitmap(view, R.id.exact_widget_view, rendered.bitmaps)
                    }
                    if (speak) {
                        view.setContentDescription(R.id.exact_widget_view, description)
                        described = true
                    }
                    parent.addView(parentId, view)
                }
            }
        }

        node.progress?.let { progress ->
            renderProgress(parent, parentId, node, progress, x, y, alpha, hidden, if (!described) node.label else null)
        }
        for (child in node.children) contents(parent, parentId, child, x, y, depth, alpha, hidden, isPublic = isPublic)
    }

    private fun redactionPill(parent: RemoteViews, parentId: Int, x: Float, y: Float, w: Float, h: Float, radius: Float, alpha: Float) {
        if (w <= 0f || h <= 0f) return
        val pill = RemoteViews(pkg, R.layout.exact_widget_paint)
        place(pill, R.id.exact_widget_view, x, y, w, h)
        pill.setViewOutlinePreferredRadius(R.id.exact_widget_view, radius, COMPLEX_UNIT_DIP)
        paint(pill, R.id.exact_widget_view, REDACTION_COLOR, alpha)
        parent.addView(parentId, pill)
    }

    private fun renderBorders(parent: RemoteViews, parentId: Int, node: Node, x: Float, y: Float, alpha: Float) {
        val sides = node.borderSides() ?: return
        val visible = sides.filter { it.visible() }
        if (visible.isEmpty()) return

        val uniformSquareSolid = !node.isRounded() && node.outline == null && node.clipPath == null &&
            sides.all { it.visible() && it.style == "solid" && it.width == sides[0].width && it.color == sides[0].color }
        if (uniformSquareSolid) {
            val w = sides[0].width
            for ((ex, ey, ew, eh) in listOf(
                floatArrayOf(x, y, node.width, w), floatArrayOf(x, y + node.height - w, node.width, w),
                floatArrayOf(x, y, w, node.height), floatArrayOf(x + node.width - w, y, w, node.height),
            )) {
                val edge = RemoteViews(pkg, R.layout.exact_widget_paint)
                place(edge, R.id.exact_widget_view, ex, ey, ew, eh)
                paint(edge, R.id.exact_widget_view, sides[0].color, alpha)
                parent.addView(parentId, edge)
            }
            return
        }

        val singleSquareSolidSide = !node.isRounded() && node.outline == null && node.clipPath == null &&
            visible.size == 1 && visible[0].style == "solid"
        if (singleSquareSolidSide) {
            val sideIndex = sides.indexOfFirst { it.visible() }
            val b = sides[sideIndex]
            val rect = when (sideIndex) {
                0 -> floatArrayOf(x, y, node.width, b.width)
                1 -> floatArrayOf(x + node.width - b.width, y, b.width, node.height)
                2 -> floatArrayOf(x, y + node.height - b.width, node.width, b.width)
                else -> floatArrayOf(x, y, b.width, node.height)
            }
            val edge = RemoteViews(pkg, R.layout.exact_widget_paint)
            place(edge, R.id.exact_widget_view, rect[0], rect[1], rect[2], rect[3])
            paint(edge, R.id.exact_widget_view, b.color, alpha)
            parent.addView(parentId, edge)
            return
        }

        val distinctColors = visible.map { it.color }.distinct()
        if (distinctColors.size == 1) {
            painter.renderBorderMask(node, sides)?.let { mask ->
                val view = RemoteViews(pkg, R.layout.exact_widget_image_silent)
                place(view, R.id.exact_widget_view, x, y, node.width, node.height)
                setBitmapIcon(view, R.id.exact_widget_view, mask)
                paint(view, R.id.exact_widget_view, distinctColors[0], alpha)
                parent.addView(parentId, view)
            }
        } else {
            painter.renderBorders(node, sides, alpha)?.let { dual ->
                val view = RemoteViews(pkg, R.layout.exact_widget_image_silent)
                place(view, R.id.exact_widget_view, x, y, node.width, node.height)
                setDualBitmap(view, R.id.exact_widget_view, dual)
                parent.addView(parentId, view)
            }
        }
    }

    private fun renderImage(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        img: Image,
        x: Float,
        y: Float,
        alpha: Float,
        hidden: Boolean,
        label: String?,
    ) {
        val speak = !hidden && label != null
        val layout = if (speak) R.layout.exact_widget_image else R.layout.exact_widget_image_silent
        if (img.symbol != null) {
            val mask = painter.renderSymbolMask(node, img, img.symbol) ?: return
            val view = RemoteViews(pkg, layout)
            place(view, R.id.exact_widget_view, x, y, node.width, node.height)
            setBitmapIcon(view, R.id.exact_widget_view, mask)
            val tint = img.color ?: Color(4, 100, 0, 0)
            paint(view, R.id.exact_widget_view, tint, alpha)
            if (speak) view.setContentDescription(R.id.exact_widget_view, label)
            parent.addView(parentId, view)
            return
        }
        if (img.src.startsWith("symbol:")) return
        val tint = img.tint
        val bmp = painter.renderRaster(node, img, asTemplateMask = tint != null) ?: return
        val view = RemoteViews(pkg, layout)
        place(view, R.id.exact_widget_view, x, y, node.width, node.height)
        setBitmapIcon(view, R.id.exact_widget_view, bmp)
        if (tint != null) paint(view, R.id.exact_widget_view, tint, alpha)
        else if (alpha < 1f) view.setFloat(R.id.exact_widget_view, "setAlpha", alpha)
        if (speak) view.setContentDescription(R.id.exact_widget_view, label)
        parent.addView(parentId, view)
    }

    private fun renderProgress(
        parent: RemoteViews,
        parentId: Int,
        node: Node,
        progress: Progress,
        x: Float,
        y: Float,
        alpha: Float,
        hidden: Boolean,
        label: String?,
    ) {
        if (progress.indeterminate) {
            val layout = if (hidden) R.layout.exact_widget_progress_indeterminate_silent else R.layout.exact_widget_progress_indeterminate
            val bar = RemoteViews(pkg, layout)
            place(bar, R.id.exact_widget_view, x, y, node.width, node.height)
            color(bar, R.id.exact_widget_view, "setIndeterminateTintList", progress.color, alpha)
            if (!hidden && label != null) bar.setContentDescription(R.id.exact_widget_view, label)
            parent.addView(parentId, bar)
            return
        }
        val fraction = progress.fraction(nowMs)
        if (progress.circular) {
            val mask = painter.renderCircularProgressMask(node.width, node.height, fraction) ?: return
            val speak = !hidden && label != null
            val view = RemoteViews(pkg, if (speak) R.layout.exact_widget_image else R.layout.exact_widget_image_silent)
            place(view, R.id.exact_widget_view, x, y, node.width, node.height)
            setBitmapIcon(view, R.id.exact_widget_view, mask)
            paint(view, R.id.exact_widget_view, progress.color, alpha)
            if (speak) view.setContentDescription(R.id.exact_widget_view, label)
            parent.addView(parentId, view)
            return
        }
        val layout = if (hidden) R.layout.exact_widget_progress_silent else R.layout.exact_widget_progress
        val bar = RemoteViews(pkg, layout)
        place(bar, R.id.exact_widget_view, x, y, node.width, node.height)
        val maxSteps = if (progress.start != null && progress.end != null) SCALE.toInt()
        else (progress.max * SCALE).toInt().coerceAtLeast(1)
        val valueSteps = if (progress.start != null && progress.end != null) (fraction * maxSteps).roundToInt().coerceIn(0, maxSteps)
        else (progress.value * SCALE).toInt().coerceIn(0, maxSteps)
        bar.setProgressBar(R.id.exact_widget_view, maxSteps, valueSteps, false)
        color(bar, R.id.exact_widget_view, "setProgressTintList", progress.color, alpha)
        if (!hidden && label != null) bar.setContentDescription(R.id.exact_widget_view, label)
        parent.addView(parentId, bar)
    }

    /** Whether any two of the boxes [node] paints overlap: its own background and each descendant's paint or text. */
    private fun overlaps(node: Node): Boolean {
        val boxes = mutableListOf<FloatArray>()
        fun collect(n: Node, ox: Float, oy: Float): Boolean {
            val x = ox + n.x
            val y = oy + n.y
            var layers = 0
            if (n.background != null || n.gradients.isNotEmpty()) layers++
            if (n.borderSides()?.any { it.visible() } == true) layers++
            if (n.lines.isNotEmpty()) layers++
            if (n.progress != null) layers++
            if (n.image != null) layers++
            if (layers >= 2) return true
            if (layers == 1) boxes.add(floatArrayOf(x, y, x + n.width, y + n.height))
            for (c in n.children) if (collect(c, x, y)) return true
            return false
        }
        if (collect(node, -node.x, -node.y)) return true
        for (i in boxes.indices) for (j in i + 1 until boxes.size) {
            val a = boxes[i]
            val b = boxes[j]
            if (a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]) return true
        }
        return false
    }

    private fun canRenderNatively(line: Line): Boolean {
        if (line.runs.isEmpty()) return true
        if (line.runs.any { it.fontAsset != null }) return false
        val split = groups(line)
        if (split.size > 1) {
            if (line.rtl) return false
            for (i in 1 until split.size) {
                val at = split[i].first().start
                if (at <= 0 || at >= line.text.length) return false
                if (!(line.text[at - 1].isWhitespace() || line.text[at].isWhitespace())) return false
            }
        }
        // `TextView.setLetterSpacing` is per-view, so differing tracking within one group renders via Painter.
        for (group in split) {
            val base = if (group[0].size > 0f) group[0].letterSpacing / group[0].size else 0f
            if (group.any { r -> abs((if (r.size > 0f) r.letterSpacing / r.size else 0f) - base) > 1e-4f }) return false
        }
        return true
    }

    /** A line's runs, split where the colour changes: a view's text colour is one, so a role stays a resource. */
    private fun groups(line: Line): List<List<Run>> {
        val out = mutableListOf<MutableList<Run>>()
        for (run in line.runs) {
            val last = out.lastOrNull()
            if (last != null && last.last().color == run.color) last.add(run) else out.add(mutableListOf(run))
        }
        return out
    }

    /** A colour's run of a line, each run's family, weight, style, digits, size and decoration a span (D2). */
    private fun spanned(line: Line, group: List<Run>): SpannableString {
        val start = group.first().start
        val shown = SpannableString(line.text.substring(start, group.last().end))
        for (run in group) {
            val (a, b) = run.start - start to run.end - start
            shown.setSpan(TextAppearanceSpan(context, styleOf(run)), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            shown.setSpan(AbsoluteSizeSpan(run.size.toPx(), false), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.underline) shown.setSpan(UnderlineSpan(), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.strike) shown.setSpan(StrikethroughSpan(), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        return shown
    }

    private fun text(
        shown: CharSequence,
        group: List<Run>,
        rtl: Boolean,
        heading: Boolean,
        silent: Boolean,
        alpha: Float,
        letterSpacingEm: Float,
    ): RemoteViews {
        val layout = when {
            silent && rtl -> R.layout.exact_widget_text_rtl_silent
            silent -> R.layout.exact_widget_text_silent
            heading && rtl -> R.layout.exact_widget_heading_rtl
            heading -> R.layout.exact_widget_heading
            rtl -> R.layout.exact_widget_text_rtl
            else -> R.layout.exact_widget_text
        }
        val views = RemoteViews(pkg, layout)
        views.setTextViewTextSize(R.id.exact_widget_view, COMPLEX_UNIT_DIP, group.first().size)
        if (letterSpacingEm != 0f) views.setFloat(R.id.exact_widget_view, "setLetterSpacing", letterSpacingEm)
        views.setTextViewText(R.id.exact_widget_view, shown)
        val c = group.first().color
        if (c != null) color(views, R.id.exact_widget_view, "setTextColor", c, alpha)
        else if (alpha < 1f) views.setFloat(R.id.exact_widget_view, "setAlpha", alpha)
        return views
    }

    /** What the launcher's `TextView` draws, in dp: its baseline below its top, its line's width and its height. */
    private class Drawn(val baseline: Float, val width: Float, val height: Float)

    /** The text layout measured here, with the device's own fonts and framework, as the launcher will lay it out: a
     * fallback font's taller line (CJK, Arabic) then moves the view, not the baseline the kernel chose. */
    private val measurer by lazy {
        (android.view.LayoutInflater.from(context).inflate(R.layout.exact_widget_text, null) as android.widget.TextView).apply {
            // A laid-out view relays its text out on the next `setText`, which reads its layout parameters.
            layoutParams = android.view.ViewGroup.LayoutParams(
                android.view.ViewGroup.LayoutParams.WRAP_CONTENT,
                android.view.ViewGroup.LayoutParams.WRAP_CONTENT,
            )
        }
    }

    private fun measure(shown: CharSequence, size: Float, rtl: Boolean, letterSpacingEm: Float = 0f): Drawn {
        val view = measurer
        view.setTextSize(COMPLEX_UNIT_DIP, size)
        view.letterSpacing = letterSpacingEm
        view.textDirection = if (rtl) View.TEXT_DIRECTION_RTL else View.TEXT_DIRECTION_ANY_RTL
        view.text = shown
        val unbounded = View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED)
        view.measure(unbounded, unbounded)
        view.layout(0, 0, view.measuredWidth, view.measuredHeight)
        return Drawn(view.baseline / density, view.layout.getLineWidth(0) / density, view.measuredHeight / density)
    }

    private fun chronometer(line: Line, time: Time, x: Float, y: Float, alpha: Float, hidden: Boolean, label: String?): RemoteViews {
        val run = line.runs.first()
        val layout = when {
            hidden -> R.layout.exact_widget_chronometer_silent
            run.family == "monospace" -> R.layout.exact_widget_chronometer_mono
            run.family == "serif" -> R.layout.exact_widget_chronometer_serif
            run.weight >= 650 -> R.layout.exact_widget_chronometer_bold
            run.weight >= 475 -> R.layout.exact_widget_chronometer_medium
            else -> R.layout.exact_widget_chronometer
        }
        val views = RemoteViews(pkg, layout)
        // The launcher's clock is `elapsedRealtime`: the instant is that far from now on it.
        views.setChronometer(R.id.exact_widget_view, elapsedMs + (time.datetime - nowMs).toLong(), null, true)
        views.setChronometerCountDown(R.id.exact_widget_view, time.datetime > nowMs)
        views.setTextViewTextSize(R.id.exact_widget_view, COMPLEX_UNIT_DIP, run.size)
        val letterSpacingEm = if (run.size > 0f) run.letterSpacing / run.size else 0f
        if (letterSpacingEm != 0f) views.setFloat(R.id.exact_widget_view, "setLetterSpacing", letterSpacingEm)
        when (time.align) {
            "center" -> views.setInt(R.id.exact_widget_view, "setGravity", Gravity.CENTER_HORIZONTAL or Gravity.TOP)
            "right" -> views.setInt(R.id.exact_widget_view, "setGravity", Gravity.RIGHT or Gravity.TOP)
            "end" -> views.setInt(R.id.exact_widget_view, "setGravity", Gravity.END or Gravity.TOP)
        }
        val c = run.color
        if (c != null) color(views, R.id.exact_widget_view, "setTextColor", c, alpha)
        else if (alpha < 1f) views.setFloat(R.id.exact_widget_view, "setAlpha", alpha)
        if (!hidden && label != null) views.setContentDescription(R.id.exact_widget_view, label)
        // The kernel reserved the format's widest value (LLP 1126 D6): the view takes that box, and room for the minus
        // sign a countdown shows past its instant until the next render, anchored by its text-align.
        val drawn = measure(android.text.TextUtils.concat("\u2212", spanned(line, line.runs)), run.size, false, letterSpacingEm)
        val boxW = maxOf(line.width, drawn.width) + SLACK
        val px = when (time.align) {
            "center" -> x + line.x + (line.width - boxW) / 2f
            "right", "end" -> x + line.x + line.width - boxW
            else -> x + line.x
        }
        place(views, R.id.exact_widget_view, px, y + line.baseline - drawn.baseline, boxW, drawn.height)
        return views
    }

    private fun setBitmapIcon(views: RemoteViews, id: Int, bitmap: android.graphics.Bitmap) {
        // Icon.createWithBitmap uses ashmem (`asShared()` on API 33+; Parcel::writeBlob ashmem for >16 KB bitmaps on API 31–32).
        views.setImageViewIcon(id, Icon.createWithBitmap(bitmap))
    }

    private fun setDualBitmap(views: RemoteViews, id: Int, dual: Painter.DualBitmap) {
        if (dual.dark != null) {
            views.setIcon(id, "setImageIcon", Icon.createWithBitmap(dual.light), Icon.createWithBitmap(dual.dark))
        } else {
            setBitmapIcon(views, id, dual.light)
        }
    }

    private fun paint(views: RemoteViews, id: Int, c: Color, alpha: Float) = color(views, id, "setImageTintList", c, alpha)

    private fun color(views: RemoteViews, id: Int, method: String, c: Color, alpha: Float = 1f, forceAlpha: Boolean = false) {
        val role = c.role
        if (role != null && role in ROLES.indices) views.setColorStateList(id, method, ROLES[role])
        else views.setColorStateList(id, method, ColorStateList.valueOf(c.light), ColorStateList.valueOf(c.dark))
        val shown = alpha * (if (role != null) c.alpha / 100f else 1f)
        if (forceAlpha || shown < 1f) views.setFloat(id, "setAlpha", shown)
    }

    private fun place(views: RemoteViews, id: Int, x: Float, y: Float, width: Float, height: Float) {
        views.setViewLayoutMargin(id, RemoteViews.MARGIN_LEFT, x, COMPLEX_UNIT_DIP)
        views.setViewLayoutMargin(id, RemoteViews.MARGIN_TOP, y, COMPLEX_UNIT_DIP)
        views.setViewLayoutWidth(id, width.coerceAtLeast(0f), COMPLEX_UNIT_DIP)
        views.setViewLayoutHeight(id, height.coerceAtLeast(0f), COMPLEX_UNIT_DIP)
    }

    private fun Float.toPx(): Int = Math.round(this * density)

    companion object {
        /** `RemoteViews` refuses a hierarchy deeper than ten; the root and its content are two. */
        const val MAX_DEPTH = 8

        /** Room past a line's advance, so a launcher whose measure rounds up does not ellipsize it. */
        const val SLACK = 2f

        /** A progress bar's integer steps per unit of its value. */
        private const val SCALE = 1000f

        internal fun styleOf(run: Run): Int {
            val weight = ((run.weight + 50) / 100).coerceIn(1, 9)
            val offset = ((weight - 1) * 2 + (if (run.italic) 1 else 0)) * 2 + (if (run.tabular) 1 else 0)
            return when (run.family) {
                "serif" -> SERIF_STYLES[offset]
                "monospace" -> MONO_STYLES[offset]
                else -> SANS_STYLES[offset]
            }
        }

        internal val ROLES = intArrayOf(
            R.color.exact_widget_role_0, R.color.exact_widget_role_1, R.color.exact_widget_role_2,
            R.color.exact_widget_role_3, R.color.exact_widget_role_4, R.color.exact_widget_role_5,
            R.color.exact_widget_role_6, R.color.exact_widget_role_7, R.color.exact_widget_role_8,
            R.color.exact_widget_role_9, R.color.exact_widget_role_10, R.color.exact_widget_role_11,
            R.color.exact_widget_role_12, R.color.exact_widget_role_13, R.color.exact_widget_role_14,
            R.color.exact_widget_role_15, R.color.exact_widget_role_16, R.color.exact_widget_role_17,
            R.color.exact_widget_role_18, R.color.exact_widget_role_19, R.color.exact_widget_role_20,
            R.color.exact_widget_role_21, R.color.exact_widget_role_22, R.color.exact_widget_role_23,
            R.color.exact_widget_role_24, R.color.exact_widget_role_25, R.color.exact_widget_role_26,
            R.color.exact_widget_role_27, R.color.exact_widget_role_28, R.color.exact_widget_role_29,
            R.color.exact_widget_role_30, R.color.exact_widget_role_31, R.color.exact_widget_role_32,
            R.color.exact_widget_role_33, R.color.exact_widget_role_34, R.color.exact_widget_role_35,
        )

        /** `ExactWidgetText.W<weight>[.Italic][.Tabular]`, by weight, then italic, then tabular. */
        private val SANS_STYLES = intArrayOf(
            R.style.ExactWidgetText_W100, R.style.ExactWidgetText_W100_Tabular, R.style.ExactWidgetText_W100_Italic, R.style.ExactWidgetText_W100_Italic_Tabular,
            R.style.ExactWidgetText_W200, R.style.ExactWidgetText_W200_Tabular, R.style.ExactWidgetText_W200_Italic, R.style.ExactWidgetText_W200_Italic_Tabular,
            R.style.ExactWidgetText_W300, R.style.ExactWidgetText_W300_Tabular, R.style.ExactWidgetText_W300_Italic, R.style.ExactWidgetText_W300_Italic_Tabular,
            R.style.ExactWidgetText_W400, R.style.ExactWidgetText_W400_Tabular, R.style.ExactWidgetText_W400_Italic, R.style.ExactWidgetText_W400_Italic_Tabular,
            R.style.ExactWidgetText_W500, R.style.ExactWidgetText_W500_Tabular, R.style.ExactWidgetText_W500_Italic, R.style.ExactWidgetText_W500_Italic_Tabular,
            R.style.ExactWidgetText_W600, R.style.ExactWidgetText_W600_Tabular, R.style.ExactWidgetText_W600_Italic, R.style.ExactWidgetText_W600_Italic_Tabular,
            R.style.ExactWidgetText_W700, R.style.ExactWidgetText_W700_Tabular, R.style.ExactWidgetText_W700_Italic, R.style.ExactWidgetText_W700_Italic_Tabular,
            R.style.ExactWidgetText_W800, R.style.ExactWidgetText_W800_Tabular, R.style.ExactWidgetText_W800_Italic, R.style.ExactWidgetText_W800_Italic_Tabular,
            R.style.ExactWidgetText_W900, R.style.ExactWidgetText_W900_Tabular, R.style.ExactWidgetText_W900_Italic, R.style.ExactWidgetText_W900_Italic_Tabular,
        )

        private val SERIF_STYLES = intArrayOf(
            R.style.ExactWidgetText_Serif_W100, R.style.ExactWidgetText_Serif_W100_Tabular, R.style.ExactWidgetText_Serif_W100_Italic, R.style.ExactWidgetText_Serif_W100_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W200, R.style.ExactWidgetText_Serif_W200_Tabular, R.style.ExactWidgetText_Serif_W200_Italic, R.style.ExactWidgetText_Serif_W200_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W300, R.style.ExactWidgetText_Serif_W300_Tabular, R.style.ExactWidgetText_Serif_W300_Italic, R.style.ExactWidgetText_Serif_W300_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W400, R.style.ExactWidgetText_Serif_W400_Tabular, R.style.ExactWidgetText_Serif_W400_Italic, R.style.ExactWidgetText_Serif_W400_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W500, R.style.ExactWidgetText_Serif_W500_Tabular, R.style.ExactWidgetText_Serif_W500_Italic, R.style.ExactWidgetText_Serif_W500_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W600, R.style.ExactWidgetText_Serif_W600_Tabular, R.style.ExactWidgetText_Serif_W600_Italic, R.style.ExactWidgetText_Serif_W600_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W700, R.style.ExactWidgetText_Serif_W700_Tabular, R.style.ExactWidgetText_Serif_W700_Italic, R.style.ExactWidgetText_Serif_W700_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W800, R.style.ExactWidgetText_Serif_W800_Tabular, R.style.ExactWidgetText_Serif_W800_Italic, R.style.ExactWidgetText_Serif_W800_Italic_Tabular,
            R.style.ExactWidgetText_Serif_W900, R.style.ExactWidgetText_Serif_W900_Tabular, R.style.ExactWidgetText_Serif_W900_Italic, R.style.ExactWidgetText_Serif_W900_Italic_Tabular,
        )

        private val MONO_STYLES = intArrayOf(
            R.style.ExactWidgetText_Mono_W100, R.style.ExactWidgetText_Mono_W100_Tabular, R.style.ExactWidgetText_Mono_W100_Italic, R.style.ExactWidgetText_Mono_W100_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W200, R.style.ExactWidgetText_Mono_W200_Tabular, R.style.ExactWidgetText_Mono_W200_Italic, R.style.ExactWidgetText_Mono_W200_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W300, R.style.ExactWidgetText_Mono_W300_Tabular, R.style.ExactWidgetText_Mono_W300_Italic, R.style.ExactWidgetText_Mono_W300_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W400, R.style.ExactWidgetText_Mono_W400_Tabular, R.style.ExactWidgetText_Mono_W400_Italic, R.style.ExactWidgetText_Mono_W400_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W500, R.style.ExactWidgetText_Mono_W500_Tabular, R.style.ExactWidgetText_Mono_W500_Italic, R.style.ExactWidgetText_Mono_W500_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W600, R.style.ExactWidgetText_Mono_W600_Tabular, R.style.ExactWidgetText_Mono_W600_Italic, R.style.ExactWidgetText_Mono_W600_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W700, R.style.ExactWidgetText_Mono_W700_Tabular, R.style.ExactWidgetText_Mono_W700_Italic, R.style.ExactWidgetText_Mono_W700_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W800, R.style.ExactWidgetText_Mono_W800_Tabular, R.style.ExactWidgetText_Mono_W800_Italic, R.style.ExactWidgetText_Mono_W800_Italic_Tabular,
            R.style.ExactWidgetText_Mono_W900, R.style.ExactWidgetText_Mono_W900_Tabular, R.style.ExactWidgetText_Mono_W900_Italic, R.style.ExactWidgetText_Mono_W900_Italic_Tabular,
        )

        private val REDACTION_COLOR = Color(role = 5, alpha = 22, light = 0, dark = 0)

        /** Privacy-safe fallback when account data cannot be refreshed or the store revision expired cached props. */
        fun unavailable(context: Context, openIntent: PendingIntent): RemoteViews {
            val pkg = context.packageName
            val label = runCatching { context.applicationInfo.loadLabel(context.packageManager).toString() }
                .getOrNull()?.takeIf { it.isNotBlank() } ?: "app"
            val views = RemoteViews(pkg, R.layout.exact_widget_root)
            views.setViewVisibility(R.id.exact_widget_fill, View.VISIBLE)
            views.setViewVisibility(R.id.exact_widget_fill_picture, View.GONE)
            views.setOnClickPendingIntent(android.R.id.background, openIntent)
            views.removeAllViews(R.id.exact_widget_content)
            val message = RemoteViews(pkg, R.layout.exact_widget_text)
            message.setTextViewText(R.id.exact_widget_view, "Open $label")
            message.setTextViewTextSize(R.id.exact_widget_view, COMPLEX_UNIT_DIP, 15f)
            message.setColor(R.id.exact_widget_view, "setTextColor", R.color.exact_widget_role_4)
            message.setInt(R.id.exact_widget_view, "setGravity", Gravity.CENTER)
            message.setViewLayoutMargin(R.id.exact_widget_view, RemoteViews.MARGIN_LEFT, 16f, COMPLEX_UNIT_DIP)
            message.setViewLayoutMargin(R.id.exact_widget_view, RemoteViews.MARGIN_TOP, 16f, COMPLEX_UNIT_DIP)
            message.setViewLayoutMargin(R.id.exact_widget_view, RemoteViews.MARGIN_RIGHT, 16f, COMPLEX_UNIT_DIP)
            message.setViewLayoutMargin(R.id.exact_widget_view, RemoteViews.MARGIN_BOTTOM, 16f, COMPLEX_UNIT_DIP)
            message.setViewLayoutWidth(R.id.exact_widget_view, ViewGroup.LayoutParams.MATCH_PARENT.toFloat(), TypedValue.COMPLEX_UNIT_PX)
            message.setViewLayoutHeight(R.id.exact_widget_view, ViewGroup.LayoutParams.MATCH_PARENT.toFloat(), TypedValue.COMPLEX_UNIT_PX)
            views.addView(R.id.exact_widget_content, message)
            return views
        }
    }
}

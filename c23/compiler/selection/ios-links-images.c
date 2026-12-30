// apple/tool/src/build/images.rs and swift_hooks.rs
#include "ios-links.h"

bool ios_image_loader(struct ios_links *h) {
    struct builder *out = &h->out;
    put_text(out, "@inline(__always) func cacheOnlyImage(_ kind: UInt32) -> Bool { ");
    put_text(out, h->image_cache_only ? "kind == 3" : "false");
    put_text(out, " }\nstruct CacheOnlyField<T: Hashable>: Hashable {\n");
    put_text(out, h->image_cache_only ? "  let value: T?\n  init(_ value: T?) { self.value = value }\n}\n"
                                      : "  var value: T? { nil }\n  init(_ value: T?) {}\n}\n");
    if (h->image_data) {
        uint32_t limit = 0;
        EACH (prefix, RASTER_DATA_IMAGE_PREFIXES)
            if (prefix->length > limit)
                limit = prefix->length;
        put_text(out, "extension ImagePixels {\n  static let dataHeaders = ");
        slice_list_debug(out, RASTER_DATA_IMAGE_PREFIXES);
        put_format(out, "\n  static let headerLimit = {}\n}}\n", limit);
        TRY(ios_include(h, "image-pipeline/ImageData.swift"));
    } else {
        put_text(out, "import Foundation\nimport ImageIO\n"
                      "@inline(__always) func imageDataURL(_: String, limit: Int, capture: (Data) -> Void = { _ in }) throws -> CGImageSource? { nil }\n");
    }
    put_text(out, "extension SceneImageView {\n");
    ios_fallback(h, "notifyImageMountRemoved(cancelled: Bool)",
                 h->image_acceptance ? "(mountProbe as? ImageMountProbe)?.removed(self, cancelled: cancelled)" : "");
    ios_fallback(h, "notifyImageMountRequested(from: CGSize, to: CGSize, replacing: Bool)",
                 h->image_acceptance ? "(mountProbe as? ImageMountProbe)?.requested(self, from: from, to: to, replacing: replacing)" : "");
    if (!h->colour_scopes)
        ios_fallback(h, "clearImageScopeTint()", "");
    if (!h->development && h->image_accessibility_acceptance)
        ios_fallback(h, "configure(source: String, kind: UInt32, fit: UInt32, tint: UIColor?, label: String, loader: ImageLoader, seed: String, initialSize: CGSize? = nil, onNatural: ((CGSize?) -> Void)? = nil)",
                     "configure(source: source, kind: kind, fit: fit, tint: tint, label: label, loader: loader, initialSize: initialSize, onNatural: onNatural)");
    put_text(out, "}\n");
    return true;
}

// scene/images/generator/build.rs uses one-based colour roles. Only a fixed system role
// can be resolved directly by SymbolInk.
static bool symbol_ink(struct ios_links *h) {
    struct slice source;
    struct json kernel;
    TRY(ios_read(h, "../kernel/tables/schema.json", &source));
    TRY(json_parse(source, &kernel, h->error));
    struct json enums = json_member(&kernel, TEXT("enums"));
    struct json rendering = json_member(&enums, TEXT("SymbolRendering"));
    struct json values = json_member(&rendering, TEXT("values"));
    struct json colors = json_member(&kernel, TEXT("colors"));
    if (values.kind != JSON_ARRAY || colors.kind != JSON_ARRAY)
        goto malformed;
    put_text(&h->out, "enum SceneKernelSymbolRendering: UInt32 {\n");
    for (uint32_t i = 0; i < values.array.count; i++) {
        struct json value = values.array.at[i];
        if (value.kind != JSON_STRING)
            goto malformed;
        struct slice name = slice_ascii_lower(slice_replace(value.string, TEXT("-"), TEXT("")));
        put_format(&h->out, "case `{}` = {}\n", name, i);
    }
    put_text(&h->out, "}\nprivate func nativeSymbolInk(_ role: UInt32) -> SymbolInk? {\n  switch role {\n");
    for (uint32_t i = 0; i < colors.array.count; i++) {
        struct json row = colors.array.at[i];
        if (row.kind != JSON_ARRAY || !row.array.count || row.array.at[0].kind != JSON_STRING)
            goto malformed;
        if (!slice_starts(row.array.at[0].string, TEXT("system-")))
            continue;
        if (row.array.count < 4)
            goto malformed;
        if (!json_equal(row.array.at[2], row.array.at[3]))
            continue;
        struct slice name;
        if (row.array.at[2].kind != JSON_STRING || !slice_strip_suffix(row.array.at[2].string, TEXT("Color"), &name))
            goto malformed;
        put_format(&h->out, "  case {}: return .{}\n", i + 1, name);
    }
    put_text(&h->out, "  default: return nil\n  }\n}\n");
    return true;
malformed:
    *h->error = TEXT("invalid symbol rendering or system colour in kernel/tables/schema.json");
    return false;
}

bool ios_image_hooks(struct ios_links *h) {
    if (h->images && h->symbol_paint) {
        TRY(symbol_ink(h));
        TRY(ios_include(h, "image-pipeline/SymbolPaint.swift"));
    }
    if (h->image_edges)
        TRY(ios_include(h, "image-pipeline/ImageEdges.swift"));
    if (h->image_events.load || h->image_events.error)
        put_text(&h->out,
            "@MainActor @inline(__always) func syncImageLoadSourceHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32, _ kind: UInt32, _ source: String) { ImageLoadHost.syncSource(view, id: id, generation: generation, kind: kind, source: source) }\n"
            "@MainActor @inline(__always) func resetImageLoadHook(_ view: SessionView, _ id: UInt32) { ImageLoadHost.reset(view, id: id) }\n"
            "@MainActor @inline(__always) func resumeImageLoadHost(_ view: SessionView) { ImageLoadHost.resume(view) }\n"
            "@MainActor @inline(__always) func closeImageLoadHost(_ view: SessionView) { ImageLoadHost.detach(from: view) }\n");
    if (h->image_events.load)
        put_text(&h->out, "@MainActor @inline(__always) func notifyImageLoadedHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32, _ kind: UInt32, _ source: String, _ imageView: UIView?) { ImageLoadHost.notify(view, id: id, generation: generation, kind: kind, source: source, view: imageView, event: .load) }\n");
    if (h->image_events.error)
        put_text(&h->out, "@MainActor @inline(__always) func notifyImageFailedHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32, _ kind: UInt32, _ source: String, _ imageView: UIView?) { ImageLoadHost.notify(view, id: id, generation: generation, kind: kind, source: source, view: imageView, event: .imageerror) }\n");
    // New pages can supply more rows after a single empty revision.
    if (h->later_rows)
        put_text(&h->out,
            "@MainActor final class LaterRows: NSObject {\n"
            "  private weak var view: SessionView?\n"
            "  private var empty = 0\n"
            "  init(_ view: SessionView) { self.view = view }\n"
            "  @objc func frame(_ link: CADisplayLink) {\n"
            "    guard let view, empty < 2 else { return link.invalidate() }\n"
            "    guard view.acknowledgement == nil else { return }\n"
            "    view.take()\n"
            "    empty = view.acknowledgement == nil ? empty + 1 : 0\n"
            "  }\n"
            "}\n"
            "@MainActor func takeLaterRowsHook(_ view: SessionView, _ revision: Revision) {\n"
            "  guard !revision.entries.isEmpty else { return }\n"
            "  CADisplayLink(target: LaterRows(view), selector: #selector(LaterRows.frame))\n"
            "    .add(to: .main, forMode: .common)\n"
            "}\n");
    return true;
}

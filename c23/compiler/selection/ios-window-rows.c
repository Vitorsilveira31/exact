// apple/tool/src/build/host_hooks.rs and row_raster.rs
#include "ios-links.h"

bool ios_row_recycle_hooks(struct ios_links *h) {
    if (!h->row_recycle) {
        ios_fallback(h, "prepareRowRecycle(_ snapshot: Snapshot, _ revision: Revision, _ removed: [UInt32]) -> RowRecyclePlan", "");
        ios_fallback(h, "detachRecycledViews(_ plan: RowRecyclePlan) -> RecycledViews", "");
        ios_fallback(h, "adoptRecycledViews(_ recycled: RecycledViews)", "");
        ios_fallback(h, "recycledPairedChildren(_ plan: RowRecyclePlan, _ snapshot: Snapshot) -> Set<UInt32>", "[]");
        ios_fallback(h, "poolRemovedView(_ id: UInt32, _ view: UIView) -> Bool", "false");
        ios_fallback(h, "takePooledView(_ type: UIView.Type) -> UIView?", "nil");
        ios_fallback(h, "poolRemovedLayer(_ layer: CALayer)", "layer.removeFromSuperlayer()");
        ios_fallback(h, "takePooledLayer() -> CALayer?", "nil");
        return true;
    }
    struct slice_list lines = {};
    if (h->accessibility)
        PUSH(&lines, TEXT("resetRecycledPresentation(id, view)"));
    if (h->button_hints)
        PUSH(&lines, TEXT("view.accessibilityHint = nil"));
    if (h->access_options)
        PUSH(&lines, TEXT("clearAccessOptions(view)"));
    if (h->swipe_actions)
        PUSH(&lines, TEXT("view.accessibilityCustomActions = nil"));
    ios_suite_hook(h, "resetRecycledAccess(_ id: UInt32, _ view: UIView)", lines);
    put_format(&h->out, "  @inline(__always) func isPoolableView(_ vt: UIView.Type) -> Bool {{ "
                        "vt == {}.self || vt == PlatformBox.self || vt == PlatformControl.self }}\n",
               h->typography ? "PlainTypographyLabel" : "PlatformLabel");
    ios_fallback(h, "canPoolLayer(_ layer: CALayer) -> Bool", h->colour_scopes
        ? "guard let s = layer as? ScopedPaintLayer else { return false }; s.traitOwner = nil; s.paintedTraits = nil; return true"
        : "type(of: layer) == CALayer.self");
    ios_fallback(h, "detachRecycledLayer(_ id: UInt32) -> CALayer?", h->appearance ? "layers.removeValue(forKey: id)" : "nil");
    ios_fallback(h, "adoptRecycledLayer(_ id: UInt32, _ layer: CALayer)", h->appearance ? "layers[id] = layer" : "");
    if (!h->hover)
        ios_fallback(h, "resetRecycledHover(_ view: UIView)", "");
    if (!h->images)
        ios_fallback(h, "resetRecycledImage(_ id: UInt32, _ view: UIView, next: UInt32)", "");
    if (!h->test_identifiers)
        ios_fallback(h, "adoptRecycledTestIdentifier(_ id: UInt32, _ view: UIView)", "");
    if (!h->colour_scopes)
        ios_fallback(h, "resetRecycledColourScope(_ id: UInt32, _ view: UIView)", "");
    if (!h->button)
        ios_fallback(h, "resetRecycledButton(_ view: UIView)", "");
    if (!h->vectors)
        ios_fallback(h, "resetRecycledVector(_ id: UInt32, _ view: UIView)", "");
    if (!h->field)
        ios_fallback(h, "resetRecycledInput(_ id: UInt32, _ view: UIView)", "");
    return true;
}

bool ios_row_raster_hooks(struct ios_links *h) {
    struct builder *b = &h->out;
    if (h->worker_engine)
        put_text(b, "func attachWorkerHost(_ view: SessionView, _ session: UnsafeMutableRawPointer) { WorkerSessionHost.attach(to: view, session: session) }\n"
                    "func closeWorkerHost(_ view: SessionView) { WorkerSessionHost.detach(from: view) }\n");
    if (!h->row_raster)
        return true;
    put_text(b, "func prepareRowRasterApply(_ view: SessionView, _ snapshot: Snapshot, _ touched: inout Set<UInt32>, _ gates: inout Set<UInt32>, _ geometry: inout [UInt32], _ replaced: inout [UInt32], _ reordered: inout [UInt32], _ moved: inout [UInt32], _ removed: [UInt32]) { RowRasterHost.prepareApply(view, snapshot: snapshot, touched: &touched, gates: &gates, geometry: &geometry, replaced: &replaced, reordered: &reordered, moved: &moved, removed: removed) }\n"
                "func finishRowRasterApply(_ view: SessionView, _ snapshot: Snapshot) { RowRasterHost.finishApply(view, snapshot: snapshot) }\n"
                "@MainActor func rowAccessElement(_ view: SessionView, _ node: ExactSceneNode, _ parent: UIView) -> UIAccessibilityElement { RowRasterHost.ensure(on: view).accessElement(node, parent) }\n"
                "func setRowRasterScrollerActive(_ view: SessionView, _ scrollId: UInt32, _ active: Bool) { RowRasterHost.setScrollerActive(view, scrollId: scrollId, active: active) }\n"
                "func checkRowRasterPendingScroll(_ view: SessionView, _ scroll: UIScrollView) { RowRasterHost.materializeApproachingRows(view, scroll: scroll) }\n"
                "func refreshRowRasterTraits(_ view: SessionView) { RowRasterHost.refreshTraits(view) }\n"
                "func closeRowRasterHost(_ view: SessionView) { RowRasterHost.detach(from: view) }\n");
    if (h->heading) {
        put_text(b, "func rowRasterHeadingTableMask(_: Snapshot.Type) -> UInt64 { 1 << SceneTable.heading.rawValue }\n"
                    "func rowRasterHeadingSpec(_ snapshot: Snapshot, _ id: UInt32) -> (size: Float, weight: UInt32)? {\n"
                    "  guard let h: ExactSceneHeading = snapshot.row(id, .heading) else { return nil }\n"
                    "  return (h.size, ");
        put_text(b, h->text_styles ? "h.weight" : "h.weight >= 600 ? 700 : 400");
        put_text(b, ")\n}\n");
    }
    if (h->typography) {
        put_text(b, "func rowRasterTextStyle(_ snapshot: Snapshot, _ id: UInt32) -> RowRasterTextStyle? {\n"
                    "  guard let row: ExactSceneTextStyle = snapshot.row(id, .textstyle) else { return RowRasterTextStyle() }\n"
                    "  guard row.hyphens != SceneKernelHyphens.auto.rawValue && (row.family <= 2 || row.family == 5 || row.family == 6) && row.spacing == 0 && row.decoration == 0 && row.direction <= 2 && row.whitespace <= 4");
        if (h->middle_ellipsis)
            put_text(b, " && !cutsMiddle(row.overflow)");
        if (h->line_room)
            put_text(b, " && row.line_height >= 0");
        put_text(b, " else { return nil }\n"
                    "  let align: UInt8 = row.alignment == 1 ? 4 : (row.alignment == 2 ? 1 : (row.alignment == 3 ? 2 : (row.alignment == 4 ? 3 : 0)))\n"
                    "  let lines = row.whitespace == 2 ? 1 : row.clamp\n"
                    "  let ellipsis = lines > 0 && row.overflow == 1\n"
                    "  let lh = row.line_height_set != 0 ? CGFloat(row.line_height) : nil\n"
                    "  let rtl = row.direction == 2 || ((snapshot.node(id)?.flags ?? 0) & SceneFlag.layoutRtl != 0)\n"
                    "  let mono = row.family == 5 || row.family == 6\n"
                    "  return RowRasterTextStyle(weight: row.weight, italic: row.slant == 1, alignment: align, clamp: lines, ellipsis: ellipsis, tabularNums: row.numeric == 1, lineHeight: lh, rtl: rtl, monospace: mono, whiteSpace: UInt8(row.whitespace))\n"
                    "}\n");
    } else if (h->text_styles) {
        put_text(b, "func rowRasterTextStyle(_ snapshot: Snapshot, _ id: UInt32) -> RowRasterTextStyle? {\n"
                    "  guard let row: ExactSceneTextStyle = snapshot.row(id, .textstyle) else { return RowRasterTextStyle() }\n"
                    "  guard row.alignment <= 5 else { return nil }\n"
                    "  let align: UInt8 = row.alignment == 1 ? 4 : (row.alignment == 2 ? 1 : (row.alignment == 3 ? 2 : (row.alignment == 4 ? 3 : 0)))\n"
                    "  let rtl = ((snapshot.node(id)?.flags ?? 0) & SceneFlag.layoutRtl) != 0\n"
                    "  return RowRasterTextStyle(weight: row.weight, alignment: align, rtl: rtl)\n"
                    "}\n");
    }
    if (h->image_cache_only)
        put_text(b, "func rowRasterNeedsImageView(_ view: SessionView, _ scene: Snapshot, _ id: UInt32) -> Bool {\n"
                    "  let source: ExactSceneImageSource? = scene.row(id, .imagesource)\n"
                    "  return cacheOnlyImage(source?.kind ?? 0) || cacheOnlyImage((view.views[id] as? SceneImageView)?.loadedKind ?? 0)\n"
                    "}\n");
    if (h->images) {
        TRY(ios_include(h, "row-raster/RowRasterImages.swift"));
        put_text(b, "func coordinateImageDecodedBudget(_ view: SessionView, limitBytes: Int) { view.imageLoader.setDecodedLimit(limitBytes) }\n"
                    "func trimImageDecodedCache(_ view: SessionView, to targetBytes: Int) { view.imageLoader.trimDecodedCache(to: targetBytes) }\n"
                    "func rowRasterCachedAsset(_ view: SessionView, _ snapshot: Snapshot, _ id: UInt32, _ generation: UInt32, _ rect: CGRect, _ scale: CGFloat) -> (CGImage, RowRasterImageContentMode, CGFloat, CGSize?)? {\n"
                    "  guard let src: ExactSceneImageSource = snapshot.row(id, .imagesource), src.kind == 0 || src.kind == 1 else { return nil }\n"
                    "  let name = stringBytes { exact_images_snapshot_source(snapshot.raw, id, $0) }\n"
                    "  guard !name.isEmpty, rect.width > 0, rect.height > 0 else { return nil }\n"
                    "  let style: ExactSceneImageStyle? = snapshot.row(id, .imagestyle)\n"
                    "  guard (style?.tint ?? 0) == 0 else { return nil }\n"
                    "  let fit = style?.fit ?? 0\n"
                    "  guard fit <= 3 else { return nil }\n"
                    "  let pixels = CGSize(width: max(1, ceil(rect.width * scale)), height: max(1, ceil(rect.height * scale)))\n"
                    "  let loaded: LoadedImage?\n"
                    "  if src.kind == 1 {\n"
                    "    loaded = view.imageLoader.cachedAssetLoaded(named: name, pixels: pixels)\n"
                    "  } else if let url = URL(string: name), let scheme = url.scheme?.lowercased(), scheme == \"http\" || scheme == \"https\" {\n"
                    "    loaded = view.imageLoader.cachedRemoteLoaded(url: url, pixels: pixels, fit: fit, scale: scale)\n"
                    "  } else {\n"
                    "    loaded = nil\n"
                    "  }\n"
                    "  guard let loaded, let cg = loaded.image.cgImage else { return nil }\n"
                    "  let mode: RowRasterImageContentMode = fit == 2 ? .aspectFit : (fit == 3 ? .aspectFill : .fill)\n"
                    "  let paint: ExactScenePaint? = snapshot.row(id, .paint)\n"
                    "  let r = paint.map { CGFloat(max(0, $0.top_left_x)) } ?? 0\n"
                    "  return (cg, mode, r, loaded.natural)\n"
                    "}\n"
                    "func rowRasterReportNaturalSize(_ view: SessionView, _ snapshot: Snapshot, _ id: UInt32, _ generation: UInt32, _ natural: CGSize) {\n"
                    "  guard let src: ExactSceneImageSource = snapshot.row(id, .imagesource) else { return }\n"
                    "  let name = stringBytes { exact_images_snapshot_source(snapshot.raw, id, $0) }\n"
                    "  guard !name.isEmpty else { return }\n"
                    "  view.reportNaturalImageSize(id: id, generation: generation, kind: src.kind, source: name, size: natural)\n"
                    "}\n"
                    "func rowRasterPendingAsset(_ view: SessionView, _ snapshot: Snapshot, _ id: UInt32, _ generation: UInt32, _ rect: CGRect, _ scale: CGFloat) -> RowRasterPendingAsset? {\n"
                    "  guard let src: ExactSceneImageSource = snapshot.row(id, .imagesource), src.kind == 0 || src.kind == 1 else { return nil }\n"
                    "  let style: ExactSceneImageStyle? = snapshot.row(id, .imagestyle)\n"
                    "  guard (style?.tint ?? 0) == 0 else { return nil }\n"
                    "  let fit = style?.fit ?? 0\n"
                    "  guard fit <= 3 else { return nil }\n"
                    "  guard rect.width > 0, rect.height > 0 else { return nil }\n"
                    "  let name = stringBytes { exact_images_snapshot_source(snapshot.raw, id, $0) }\n"
                    "  guard !name.isEmpty else { return nil }\n"
                    "  if src.kind == 0 {\n"
                    "    guard let url = URL(string: name), let scheme = url.scheme?.lowercased(), scheme == \"http\" || scheme == \"https\" else { return nil }\n"
                    "  }\n"
                    "  let pixels = CGSize(width: max(1, ceil(rect.width * scale)), height: max(1, ceil(rect.height * scale)))\n"
                    "  let mode: RowRasterImageContentMode = fit == 2 ? .aspectFit : (fit == 3 ? .aspectFill : .fill)\n"
                    "  let paint: ExactScenePaint? = snapshot.row(id, .paint)\n"
                    "  let r = paint.map { CGFloat(max(0, $0.top_left_x)) } ?? 0\n"
                    "  return RowRasterPendingAsset(nodeId: id, nodeGeneration: generation, kind: src.kind, name: name, pixels: pixels, fit: fit, scale: scale, mode: mode, cornerRadius: r)\n"
                    "}\n"
                    "func rowRasterWarmAsset(_ view: SessionView, _ asset: RowRasterPendingAsset, onScreen: Bool, _ done: @escaping (CGImage?) -> Void) -> (NSString, UUID)? {\n"
                    "  let priority: ImagePriority = onScreen ? .visible : .lookahead\n"
                    "  let finish: (Result<LoadedImage, Error>) -> Void = { [weak view] result in\n"
                    "    switch result {\n"
                    "    case .success(let loaded):\n"
                    "      view?.reportNaturalImageSize(id: asset.nodeId, generation: asset.nodeGeneration, kind: asset.kind, source: asset.name, size: loaded.natural)\n"
                    "      done(loaded.image.cgImage)\n"
                    "    case .failure(let error):\n"
                    "      let cancelled = (error as? URLError)?.code == .cancelled || (error as NSError).code == NSURLErrorCancelled\n"
                    "      if !cancelled {\n"
                    "        view?.reportImageFailure(id: asset.nodeId, generation: asset.nodeGeneration, kind: asset.kind, source: asset.name)\n"
                    "        NSLog(\"Exact refused image: %@; check the source and response\", error.localizedDescription)\n"
                    "      }\n"
                    "    }\n"
                    "  }\n"
                    "  if asset.kind == 0, let url = URL(string: asset.name) {\n"
                    "    return view.imageLoader.loadRemoteForRaster(url, pixels: asset.pixels, fit: asset.fit, scale: asset.scale, priority: priority, done: finish)\n"
                    "  }\n"
                    "  return view.imageLoader.loadAsset(asset.name, pixels: asset.pixels, priority: priority, done: finish)\n"
                    "}\n"
                    "func rowRasterUpdateAssetPriority(_ view: SessionView, _ key: NSString, _ ticket: UUID, onScreen: Bool) {\n"
                    "  view.imageLoader.updateRemotePriorityForRaster(key, ticket, to: onScreen ? .visible : .lookahead)\n"
                    "}\n"
                    "func rowRasterCancelAsset(_ view: SessionView, _ key: NSString, _ ticket: UUID) {\n"
                    "  if view.imageLoader.cancelRemoteForRaster(key, ticket) { return }\n"
                    "  view.imageLoader.cancelAsset(key, ticket)\n"
                    "}\n");
    }
    return true;
}

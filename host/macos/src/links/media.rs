use super::*;

pub(super) fn emit_media_and_vector_links(
    selected: &SelectedPlan,
    header: &mut String,
    swift: &mut String,
) {
    if selected.selection_colours {
        use std::fmt::Write;
        for (index, role) in exact_schema::COLOR_ROLES.iter().enumerate() {
            if role.window_selection() {
                writeln!(
                    swift,
                    "private let mac{}: UInt32 = {}",
                    role.name,
                    (index + 1) << 8
                )
                .unwrap();
            }
        }
        swift.push_str(include_str!("../../swift/SelectionColours.swift"));
    }
    if selected.system_backgrounds || selected.vector_colours {
        use std::fmt::Write;
        swift.push_str("func systemColour(_ role: UInt32) -> NSColor? {\n  switch role {\n");
        for (index, role) in exact_schema::COLOR_ROLES.iter().enumerate() {
            let property = match role.macos {
                "@tint" => "controlAccentColor",
                name if name.starts_with("system") || name.ends_with("SystemFillColor") => {
                    name.strip_suffix("Color").unwrap()
                }
                name => name,
            };
            writeln!(swift, "  case {}: return .{property}", index + 1).unwrap();
        }
        swift.push_str("  default: return nil\n  }\n}\n");
    }
    exact_apple_tool::build::emit_edges(
        selected.archive_plan.box_edges,
        selected.image_edges,
        false,
        header,
        swift,
    );
    let events = selected.image_events;
    swift_sources!(swift; events.any() => [IMAGE_LOAD, include_str!("../../swift/ImageEvents.swift")]
        else r#"enum MacImageResults {
  @inline(__always) static func begin(_ host: SessionView) {}
  @inline(__always) static func finish(_ host: SessionView, _ accepted: Bool) {}
  @inline(__always) static func detach(from host: SessionView) {}
  @inline(__always) static func reset(_ host: SessionView, id: UInt32) {}
}
"#);
    hooks! { swift, selected.archive_plan.images;
        @inline(__always) "isImageSceneKind(_ kind: UInt32) -> Bool" => ["{ kind == SceneKind.image.rawValue }"], "false";
        "makeMacImageView(_ id: UInt32) -> NSView" =>
            ["{ SceneImageView(nodeId: id, frame: .zero) }"], "SceneBoxView(nodeId: id, frame: .zero)";
        "isMacImageView(_ view: NSView) -> Bool" => ["{ view is SceneImageView }"], "false";
        "macPictureReady(_ view: NSView) -> Bool" => [r#"{
  guard let image = view as? SceneImageView else { return true }
  return image.hasPicture
}"#], "true";
        "macClippedRowImage(_ view: NSView) -> Bool" => [r#"{
  guard let image = view as? SceneImageView else { return false }
  return image.imageEdges == 0 && image.layer?.masksToBounds == true
}"#], "false";
        "resetRecycledMacImage(_ view: NSView, newId: UInt32, in snapshot: Snapshot?)" => [r#"{
  func bundledSource() -> String? {
    guard let snapshot, let row: ExactSceneImageSource = snapshot.row(newId, .imagesource),
      row.kind == 1 else { return nil }
    return snapshot.sideText(newId, .imagesource)
  }
  (view as? SceneImageView)?.resetForRecycle(newId: newId, bundledSource: bundledSource())
}"#];
    }
    if selected.archive_plan.images {
        swift.push_str(IMAGE_PIXELS);
        swift.push_str(&exact_apple_tool::build::images::image_readers(
            selected.image_data,
            selected.image_cache_only,
            selected.source_pictures,
        ));
        swift.push_str(include_str!("../../swift/ImageReports.swift"));

        let replacement = optional(
            selected.symbol_replace,
            "replace: style.map { $0.symbol_rendering & 4 != 0 && $0.extend == 0 } ?? false,",
        );
        let status_image = optional(
            selected.status_items,
            "if let host { refreshMacStatusImage(host, id) }",
        );
        let alert_icon = optional(
            selected.alert_icon,
            "if let host { refreshMacAlertIcon(host, id) }",
        );
        let (pending, sync, capture) = if events.any() {
            ("MacImageResults.pending(host) || ", "MacImageResults.syncSource(host, id: id, generation: gen, kind: row?.kind ?? 0, source: source)", ", weak imgView")
        } else {
            ("", "", "")
        };
        let mut outcome = String::new();
        for (enabled, condition, event) in [
            (events.load, "size != nil", "load"),
            (events.error, "size == nil", "imageerror"),
        ] {
            if enabled {
                outcome += &format!(
                    "if {condition}, let host, let imgView, let row {{ MacImageResults.notify(host, id: id, generation: gen, kind: row.kind, source: source, view: imgView, event: .{event}) }}\n"
                );
            }
        }
        let (size_fn, result, convert) = if selected.worker_engine {
            ("exact_worker_image_sizes_try".to_owned(), "int32_t", "")
        } else {
            let prefix = selected.view_prefix();
            (format!("{prefix}image_sizes"), "bool", " ? 1 : 0")
        };
        header.push_str(&format!(
            "{result} {size_fn}(void *, const ExactSceneNaturalImageSize *, size_t, const uint8_t *, size_t);\n"
        ));
        swift.push_str(&format!(
            r#"func postMacImageSizes(
  _ session: UnsafeMutableRawPointer, _ rows: UnsafeBufferPointer<ExactSceneNaturalImageSize>,
  _ bytes: UnsafeBufferPointer<UInt8>
) -> Int32 {{
  {size_fn}(session, rows.baseAddress, rows.count, bytes.baseAddress, bytes.count){convert}
}}
@MainActor func macImagesPending(_ host: SessionView) -> Bool {{
  {pending}((host.imageLoaderStorage as? MacWindowImages)?.hasPendingLoads ?? false)
}}
@MainActor func configureMacImageView(
  _ view: NSView, _ id: UInt32, _ node: ExactSceneNode, _ snapshot: Snapshot, _ host: SessionView,
  _ testId: String?
) -> Bool {{
  guard let imgView = view as? SceneImageView else {{ return false }}
  let row: ExactSceneImageSource? = snapshot.row(id, .imagesource)
  let source = row == nil ? "" : snapshot.sideText(id, .imagesource)
  let style: ExactSceneImageStyle? = snapshot.row(id, .imagestyle)
  // New rows request images before attachment. Use the same display as recycled rows.
  let drawing = macViewAppearance(imgView.superview == nil ? host : imgView)
  let dark = drawing.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
  let tint: NSColor? =
    (style?.tint == 1) ? packedNSColor(dark ? (style?.dark ?? 0) : (style?.light ?? 0)) : nil
  let revision = snapshot.header.revision
  let sessionId = snapshot.header.session
  let gen = node.generation
  let paint: ExactScenePaint? = snapshot.row(id, .paint)
  imgView.axHidden = snapshot.isAccessibilityHidden(id)
  imgView.symbolPaintConfiguration = symbolPaint(style, tint)
  imgView.userInterfaceLayoutDirection =
    node.flags & SceneFlag.layoutRtl != 0 ? .rightToLeft : .leftToRight
  {sync}
  imgView.imageEdges = style?.extend ?? 0
  imgView.applyBoxChrome(paint, dark: dark)
  imgView.configure(
    source: source, kind: row?.kind ?? 0, fit: style?.fit ?? 0, tint: tint, drawing: drawing, generation: gen,
    label: snapshot.name(id), symbolPointSize: row?.kind == 2 ? snapshot.font(id).map {{ CGFloat($0) }} : nil,
    symbolWeight: row?.kind == 2 ? macSymbolWeight(snapshot, id) : .regular,
    symbolValue: symbolValue(style), {replacement} hintSize: node.frame.size, scale: host.textScale,
    loader: macWindowImages(host).loader
  ) {{ [weak host{capture}] size in
    {outcome}
    {status_image}
    {alert_icon}
    guard let host, let size, size.width > 0, size.height > 0 else {{ return }}
    let record = ExactSceneNaturalImageSize(
      session: sessionId, revision: revision, node: id, generation: gen,
      width: Float(size.width), height: Float(size.height), source_offset: 0, source_count: 0)
    macWindowImages(host).report(record, source: source, to: host)
  }}
  imgView.syncMacIdentifier(testId ?? "")
  return true
}}
"#
        ));
    } else {
        swift.push_str(
            r#"@inline(__always) func trimMacImageCaches(_ host: SessionView) {}
@inline(__always) func flushMacButtonSizes(_ host: SessionView) {}
@inline(__always) func configureMacButtonSymbol(_ face: MacButtonFace, _ id: UInt32?, leading: Bool, _ snapshot: Snapshot, _ host: SessionView) {}
@inline(__always) func macImagesPending(_ host: SessionView) -> Bool { false }
@inline(__always) func configureMacImageView(
  _ view: NSView, _ id: UInt32, _ node: ExactSceneNode, _ snapshot: Snapshot, _ host: SessionView,
  _ testId: String?
) -> Bool { false }
"#,
        );
    }

    hooks! { swift, selected.vectors;
        @inline(__always) "isSvgSceneKind(_ kind: UInt32) -> Bool" => ["{ kind == SceneKind.svg.rawValue }"], "false";
        "makeMacVectorView() -> NSView" => ["{ SceneVectorView(frame: .zero) }"], "NSView()";
        "isMacVectorView(_ view: NSView) -> Bool" => ["{ view is SceneVectorView }"], "false";
        "drawMacVector(_ view: NSView)" => "(view as? SceneVectorView)?.drawLayers()";
        "resetRecycledMacVector(_ view: NSView)" => "(view as? SceneVectorView)?.resetForRecycle()";
    }
    swift_sources!(swift; selected.vectors => [
        r#"func macVectorStore(_ host: SessionView) -> MacVectorStore {
  let store = (host.vectorStoreStorage as? MacVectorStore) ?? MacVectorStore(data: macVectorData())
  host.vectorStoreStorage = store
  return store
}
func configureMacVectorView(
  _ view: NSView, _ id: UInt32, _ snapshot: Snapshot, _ host: SessionView, _ testId: String?
) -> Bool {
  guard let vecView = view as? SceneVectorView,
    let row: ExactSceneVectorPaint = snapshot.row(id, .vectorpaint)
  else { return false }
"#,
        if selected.vector_loops {
            r#"  var subValues: [UInt32: ExactSceneVectorPaint] = [:]
  vecView.scene = snapshot.subtree([id]).compactMap { n in
    guard let part: ExactSceneVectorPaint = snapshot.row(n, .vectorpaint) else { return nil }
    subValues[n] = part
    return VectorPart(id: n, parent: snapshot.parent(n), site: part.site - row.site)
  }
"#
        } else {
            r#"  lazy var subValues: [UInt32: ExactSceneVectorPaint] = Dictionary(
    uniqueKeysWithValues: snapshot.subtree([id]).compactMap { n in
      (snapshot.row(n, .vectorpaint) as ExactSceneVectorPaint?).map { ($0.site - row.site, $0) }
    })
"#
        },
        r#"  vecView.axHidden = snapshot.isAccessibilityHidden(id)
  vecView.configure(
    site: row.site, store: macVectorStore(host),
    currentLight: row.light, currentDark: row.dark, hasCurrent: row.current != 0, currentKind: row.current,
    label: snapshot.name(id)
  ) { source, what, node in
    let row = subValues[source]
    let val = row ?? ExactSceneVectorPaint()
    switch (what, node) {
    case (0, _): return MacVectorInk.read(val.fill, val.fill_light, val.fill_dark)
    case (1, _): return MacVectorInk.read(val.stroke, val.stroke_light, val.stroke_dark)
    case (2, _): return MacVectorInk.read(val.current, val.light, val.dark)
"#,
        optional(selected.archive_plan.bound_path, r#"    case (3, let node?):
      vecView.setPath(node, row == nil ? "" : stringBytes {
        exact_snapshot_side_text(snapshot.raw, SceneTable.vectorpaint.rawValue, UInt64(val.node), $0)
      })
"#),
        optional(selected.vector_metrics, r#"    case (4, let node?): vecView.setRadius(node, CGFloat(val.radius))
    case (5, let node?): vecView.setStrokeWidth(node, CGFloat(val.stroke_width))
    case (6, let node?): vecView.setStrokeOpacity(node, CGFloat(val.stroke_opacity))
"#),
        optional(selected.vector_dashes, r#"    case (7, let node?): vecView.setDashOffset(node, CGFloat(val.dash_offset))
    case (8, let node?):
      vecView.setDashes(node, row == nil ? "" : stringBytes {
        exact_snapshot_side_text(snapshot.raw, SceneTable.vectorpaint.rawValue, UInt64(val.node), $0)
      })
"#),
        r#"    default: break
    }
    return nil
  }
  vecView.syncMacIdentifier(testId ?? "")
  return true
}
func addVectorTouched(_ set: inout Set<UInt32>, _ revision: Revision, _ snapshot: Snapshot) {
  func add(_ node: UInt32) {
    var at = Int64(node)
    while at >= 0 {
      if snapshot.node(at)?.kind == SceneKind.svg.rawValue {
        set.insert(UInt32(at))
        break
      }
      at = snapshot.parent(UInt32(at))
    }
  }
  for row in revision.vectors { add(row.node) }
"#,
        optional(selected.vector_loops, r#"  for row in revision.nodes where row.kind == SceneKind.svgpart.rawValue { add(row.node) }
"#),
        "}\n"
    ] else r#"@inline(__always) func configureMacVectorView(
  _ view: NSView, _ id: UInt32, _ snapshot: Snapshot, _ host: SessionView, _ testId: String?
) -> Bool { false }
@inline(__always) func addVectorTouched(_ set: inout Set<UInt32>, _ revision: Revision, _ snapshot: Snapshot) {}
"#);
}

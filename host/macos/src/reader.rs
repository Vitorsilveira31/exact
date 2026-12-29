//! Local documents (LLP 1253.002). The resource key is the same
//! one-based declaration number returned by Core for a live frame.
use exact_apple_tool::build::reader::{Answers, Reader};
use exact_apple_tool::swift_sources;
use exact_pkg_webview::artifact_jail::IOS_WK_BLOCK_ALL_RULE_LIST_JSON;
use exact_plan::{EventKind, Plan};
use std::{fmt::Write, path::Path};

pub(crate) use exact_apple_tool::build::reader::{bundle, listeners, opens_at_a_place};
pub(crate) use exact_core_link::reader::selected;

pub(crate) fn documents(
    plan: &Plan,
    app: &Path,
    origin: bool,
) -> Result<Vec<(usize, String)>, String> {
    exact_core_link::reader::documents(
        plan,
        app,
        origin,
        "macOS",
        &[
            EventKind::Load,
            EventKind::Message,
            EventKind::Close,
            EventKind::Navigate,
            EventKind::Navigateerror,
            EventKind::Scroll,
        ],
        None,
    )
}

pub(crate) fn emit(selected: &crate::build::SelectedPlan, header: &mut String, swift: &mut String) {
    let messages = &selected.reader_messages;
    let scripted = !messages.is_empty();
    let links = selected.archive_plan.reader_links;
    let place = selected.archive_plan.reader_place;
    swift_sources!(swift; links => [include_str!("../../../apple/reader/ReaderLinkGate.swift")]);
    swift_sources!(swift; place => [include_str!("../../../apple/reader/ReaderPlace.swift")]);
    swift_sources!(swift; selected.prewarm_reader => [
        include_str!("../swift/ReaderPreparation.swift"),
        &format!(r#"
@MainActor struct AppReaderPreparation {{
  let next = ExactWebViewPreparation(scripts: {scripted}, rules: {IOS_WK_BLOCK_ALL_RULE_LIST_JSON:?})
  func start() {{ next.start() }}
  func close() {{ next.close() }}
}}
"#)
    ] else r#"
struct AppReaderPreparation {
  @inline(__always) func start() {}
  @inline(__always) func close() {}
}
"#);
    swift_sources!(swift; selected.archive_plan.document_commands => [include_str!("../swift/FrameCommands.swift")] else r#"
struct MacFrameCommands {
  @inline(__always) func apply(_ host: SessionView, _ kind: UInt32, _ word: UInt32) {}
}
"#);
    const STUB: &str = r#"
@inline(__always) func macReaderView(_ kind: UInt32, _ old: NSView?) -> NSView? { nil }
@inline(__always) func closeMacReaders(_ host: SessionView) {}
@inline(__always) func configureMacReader(
  _ view: NSView, _ id: UInt32, _ node: ExactSceneNode, _ snapshot: Snapshot, _ host: SessionView,
  _ testId: String?
) -> Bool { false }
"#;
    if !selected.webview {
        return swift.push_str(STUB);
    }
    let (owner, result) = if selected.worker_engine {
        ("exact_worker", "int32_t")
    } else {
        ("exact_session", "bool")
    };
    crate::links::bindings! { header, swift, owner;
        true, "uint32_t", "_webview_policy", "void *, uint64_t, const ExactSceneTarget *" => "let readerPolicy";
    }
    writeln!(header, "{result} {owner}_webview_sizes(void *, uint64_t, const ExactSceneTarget *, uint32_t, float, float);").unwrap();
    swift_sources!(swift; selected.reader_find => [
        include_str!("../swift/ReaderFind.swift"),
        "typealias FoundReader = FindReader\n"
    ] else "typealias FoundReader = ExactWebViewReader\n");
    let edges = selected.archive_plan.reader_edges;
    swift_sources!(swift; edges => [
        "typealias EdgeReaderBase = FoundReader\n",
        include_str!("../swift/ReaderEdges.swift"),
        "typealias AppReader = EdgeReader\n"
    ] else "typealias AppReader = FoundReader\n");
    swift.push_str(r#"
@MainActor func macReaderView(_ kind: UInt32, _ old: NSView?) -> NSView? {
  guard kind == SceneKind.webview.rawValue else { return nil }
  return old as? AppReader ?? AppReader(frame: .zero)
}
@MainActor func closeMacReaders(_ host: SessionView) {
  host.readerPreparation.close()
  for case let reader as ExactWebViewReader in host.views.values { reader.detach() }
}
@MainActor func configureMacReader(
  _ view: NSView, _ id: UInt32, _ node: ExactSceneNode, _ snapshot: Snapshot, _ host: SessionView,
  _ testId: String?
) -> Bool {
  guard let reader = view as? ExactWebViewReader else { return false }
  guard let session = host.session, !host.retired else { reader.detach(); return true }
  let sessionID = snapshot.header.session
  var target = ExactSceneTarget(revision: snapshot.header.revision, node: id, generation: node.generation)
  let doc = readerPolicy(session, sessionID, &target)
  reader.setAccessibilityIdentifier(testId ?? "")
  reader.setAccessibilityLabel(snapshot.name(id))
  guard doc != 0 else { reader.detach(); return true }
  let source = snapshot.sideText(id, .webviewsource)
"#);
    if selected.archive_plan.reader_fetch {
        use exact_pkg_webview::artifact_jail::{READER_IMAGE_POLICY, READER_IMAGE_RULES};
        swift.push_str("  reader.illustrations = nil\n  switch doc {\n");
        for (doc, operation, path) in &selected.illustrations {
            writeln!(swift, r#"  case {doc}:
    reader.illustrations = {{ [weak host] in
      ReaderImages(policy: {READER_IMAGE_POLICY:?}, rules: {READER_IMAGE_RULES:?}) {{ [weak host] path in
        guard let host, !host.retired, host.session == session else {{ throw CancellationError() }}
        return try await host.readerImage(sessionID, id, node.generation, {operation:?}, source, {path:?}, path)
      }}
    }}"#).unwrap();
        }
        swift.push_str("  default: break\n  }\n");
    }
    swift_sources!(swift; edges => [r#"  let edges: ExactSceneScrollPolicy? = snapshot.row(id, .scrollpolicy)
  (reader as? AppReader)?.covered = edges.map {
    NSEdgeInsets(
      top: CGFloat($0.content_top), left: CGFloat($0.content_left),
      bottom: CGFloat($0.content_bottom), right: CGFloat($0.content_right))
  } ?? NSEdgeInsets()
"#]);
    let sizes = format!("{owner}_webview_sizes(current, sessionID, &target, doc, width, height)");
    let resize = if selected.worker_engine {
        format!("      return {sizes} >= 0\n")
    } else {
        format!("      if {sizes} {{\n        host.take()\n      }}\n      return true\n")
    };
    Reader {
        loads: selected.reader_loads.clone(),
        navigations: selected.reader_navigations.clone(),
        losses: selected.reader_losses.clone(),
        messages: messages.clone(),
        closes: selected.reader_closes.clone(),
        scrolls: selected.reader_scrolls.clone(),
        place,
        prepared: selected.prewarm_reader,
    }
    .present(
        &Answers {
            live: "!host.retired, ",
            post: r"    let event = ExactSceneTarget(revision: shown.header.revision, node: id, generation: target.generation)
    guard postAppNativeEventWithRequest(current, event, kind.rawValue, request, value, shown) || !macCoreOffMain else {
      return false
    }
    host.take()
    return true
",
            resize: &resize,
        },
        swift,
    );
    swift.push_str("  return true\n}\n");
    swift_sources!(swift; selected.archive_plan.reader_fetch => [
        include_str!("../../../modules/packages/webview/swift/reader/ReaderImages.swift"),
        include_str!("../swift/ReaderProvider.swift")
    ]);
}

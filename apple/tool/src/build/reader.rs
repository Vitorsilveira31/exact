//! An `iframe` with a document of the app, for both Apple hosts (LLP 1253.002). A document has the
//! one-based number of its declaration, which Core returns for a live frame.
use super::{swift_hooks::SwiftHooks, CapturedInputs, SwiftFiles};
use crate::swift_sources;
use exact_core_plan::BindingKey;
use exact_pkg_webview::artifact_jail::{ARTIFACT_SANDBOX_CSP, IOS_WK_BLOCK_ALL_RULE_LIST_JSON};
use exact_plan::{EventKind, Plan};
use exact_schema::{NodeType, PropId};
use std::{fmt::Write, fs, path::Path, path::PathBuf};

/// One-based declaration numbers, shared by all instances of a frame.
pub fn listeners(plan: &Plan, event: EventKind) -> Vec<usize> {
    exact_core_plan::native_tables::listeners(plan, event)
        .filter(|(_, node)| node.node_type == NodeType::WebView as u8)
        .map(|(id, _)| id.0 as usize + 1)
        .collect()
}

/// Whether an `iframe` says where its document opens.
pub fn opens_at_a_place(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| {
        node.node_type == NodeType::WebView as u8
            && exact_core_plan::node_bindings(plan, &node)
                .any(|b| b.is_prop(PropId::ScrollLeft) || b.is_prop(PropId::ScrollTop))
    })
}

/// Write the files that literal sources name.
pub fn bundle(documents: &[(usize, String)], resources: &Path) -> std::result::Result<(), String> {
    let root = resources.join("WebViews");
    fs::create_dir_all(&root).map_err(|e| e.to_string())?;
    for (key, body) in documents {
        fs::write(root.join(format!("{key}.html")), body).map_err(|e| e.to_string())?;
    }
    Ok(())
}

/// What the declarations of an app ask of its reader. Each list holds declaration numbers.
#[derive(Clone, Debug, Default)]
pub struct Reader {
    pub loads: Vec<usize>,
    pub navigations: Vec<usize>,
    pub losses: Vec<usize>,
    pub messages: Vec<usize>,
    pub closes: Vec<usize>,
    pub scrolls: Vec<usize>,
    pub place: bool,
    pub prepared: bool,
}

/// How a host answers its reader, in Swift.
pub struct Answers<'a> {
    /// A condition of a live host, with its comma.
    pub live: &'a str,
    /// Send `kind` of the `shown` scene to the `current` session. False asks for another try.
    pub post: &'a str,
    /// Give `current` the `width` and `height` of `doc` in `target`. False asks for another try.
    pub resize: &'a str,
}

impl Reader {
    pub fn select(plan: &Plan) -> Option<Self> {
        let on = |event| listeners(plan, event);
        exact_core_link::reader::selected(plan).then(|| Self {
            loads: on(EventKind::Load),
            navigations: on(EventKind::Navigate),
            losses: on(EventKind::Navigateerror),
            messages: on(EventKind::Message),
            closes: on(EventKind::Close),
            scrolls: on(EventKind::Scroll),
            place: !on(EventKind::Scroll).is_empty() || opens_at_a_place(plan),
            prepared: false,
        })
    }

    /// Present `doc` of the `target` in the scene `snapshot` of a `host`. The caller names them,
    /// the `reader`, the `node`, its `id` and the `sessionID`.
    pub fn present(&self, answers: &Answers, swift: &mut String) {
        let Self {
            loads,
            navigations,
            losses,
            messages,
            closes,
            scrolls,
            place,
            prepared,
        } = self;
        let Answers { live, post, resize } = answers;
        let (loaded, linked, lost, scripted) = (
            !loads.is_empty(),
            !navigations.is_empty(),
            !losses.is_empty(),
            !messages.is_empty(),
        );
        swift_sources!(swift; loaded || scripted || linked || lost || *place => [&format!(r#"  let send: @MainActor (SceneNativeEvent, [UInt32]?, String, UInt64) -> Bool = {{ [weak host, weak reader] kind, listeners, value, request in
    guard let host, let reader, listeners?.contains(doc) != false,
      let current = host.session, {live}host.views[id] === reader,
      let shown = host.snapshot, shown.header.session == sessionID,
      shown.node(id)?.generation == target.generation,
      readerPolicy(current, sessionID, &target) == doc else {{ return true }}
{post}  }}
"#)]);
        let close = || match closes.as_slice() {
            [] => "true".to_owned(),
            ids => format!(r#"send(SceneNativeEvent.close, {ids:?}, "", 0)"#),
        };
        swift_sources! { swift;
            scripted => [&format!(r#"  let scripted = [UInt32]({messages:?}).contains(doc)
  let receive: (@MainActor (String?) -> Bool)?
  if scripted {{
    receive = {{ value in
      guard let value else {{ return {} }}
      return send(SceneNativeEvent.message, nil, value, 0)
    }}
  }} else {{
    receive = nil
  }}
"#, close())];
            lost => [&format!(r#"  var lost: (@MainActor () -> Bool)?
  if [UInt32]({losses:?}).contains(doc) {{
    lost = {{ send(SceneNativeEvent.navigate, nil, "crashed", 0) }}
  }}
"#)];
            true => [&format!(r#"  reader.present(
    session: sessionID, node: id, generation: node.generation, document: doc,
    source: source, width: node.width,
    policy: {{ [weak host, weak reader] in
      guard let host, {live}let reader, host.views[id] === reader,
        let current = host.session else {{ return false }}
      return readerPolicy(current, sessionID, &target) == doc
    }},
    resized: {{ [weak host, weak reader] width, height in
      guard let host, {live}let reader, host.views[id] === reader,
        let current = host.session else {{ return true }}
{resize}    }},
"#)];
            loaded => [&format!("    loaded: {{ send(SceneNativeEvent.load, {loads:?}, \"\", 0) }},\n")];
            scripted && !loaded => ["    loaded: nil,\n"];
            lost => ["    lost: lost,\n"];
            scripted => ["    receive: receive,\n"];
            linked && !place => ["    makeGate: { policy, height in\n"];
            *place => [&format!(r#"    makeGate: {{ [weak host, weak reader] policy, measured in
      let place = ReaderPlace(
        reader,
        start: {{
          let row: ExactSceneScrollPosition? = host?.snapshot?.row(id, .scrollposition)
          return row.map {{ CGPoint(x: CGFloat($0.left), y: CGFloat($0.top)) }} ?? .zero
        }},
        report: [UInt32]({scrolls:?}).contains(doc)
          ? {{ send(SceneNativeEvent.documentscroll, nil, $0, 0) }} : nil)
      let height: (Double) -> Void = {{
        measured($0)
        place.begin()
      }}
"#)];
            linked => [&format!(r#"      guard [UInt32]({navigations:?}).contains(doc) else {{
        return ExactWebViewNavigationGate(localPolicy: policy, height: height)
      }}
      let gate = ReaderLinkGate(localPolicy: policy, height: height)
      gate.report = {{ send(SceneNativeEvent.navigate, nil, $1, $0) }}
      return gate
"#)];
            *place && !linked => ["      return ExactWebViewNavigationGate(localPolicy: policy, height: height)\n"];
            linked || *place => ["    },\n"];
            *prepared => ["    prepared: host.readerPreparation.next.take,\n"];
        }
        let passive =
            ARTIFACT_SANDBOX_CSP.replace("script-src 'unsafe-inline'", "script-src 'none'");
        let csp = if scripted {
            format!("scripted ? {ARTIFACT_SANDBOX_CSP:?} : {passive:?}")
        } else {
            format!("{passive:?}")
        };
        writeln!(
            swift,
            "    csp: {csp}, rules: {IOS_WK_BLOCK_ALL_RULE_LIST_JSON:?})"
        )
        .unwrap();
    }
}

/// The files of an app that UIKit can show, or why it cannot.
pub(crate) fn uikit_documents(
    plan: &Plan,
    app: &Path,
) -> std::result::Result<Vec<(usize, String)>, String> {
    if !exact_core_link::reader::selected(plan) {
        return Ok(Vec::new());
    }
    let posts = |name: &str, n| name == "postMessage" && n == 3;
    reject_if!(exact_core_plan::any_command(plan, posts) =>
        "iOS iframe runs no scripts that could hear `postMessage`. Remove the call or name a canvas.".into());
    let events = [EventKind::Load, EventKind::Navigate, EventKind::Scroll];
    exact_core_link::reader::documents(plan, app, false, "iOS", &events, None)
}

/// Ship the documents of a UIKit app beside its plan.
pub(super) fn stage(plan: &Plan, app: &Path, resources: &Path) -> crate::Result<()> {
    if exact_core_link::reader::selected(plan) {
        let documents = uikit_documents(plan, app).map_err(crate::Failure::check)?;
        bundle(&documents, resources)?;
    }
    Ok(())
}

/// Answer the reader of a UIKit app that has one.
pub(super) fn emit(
    hooks: &SwiftHooks,
    inputs: Option<CapturedInputs>,
    header: &mut String,
    swift: &mut String,
) {
    if let (Some(reader), Some(inputs)) = (&hooks.reader, inputs) {
        reader.emit_uikit(inputs, header, swift);
    }
}

impl Reader {
    /// The Swift files of a UIKit app with these declarations.
    pub(super) fn attach(&self, commands: bool, sources: &mut Vec<PathBuf>) {
        sources.push(crate::root().join("modules/packages/webview/swift/ExactWebView.swift"));
        sources.swift(true, "reader/ReaderHost");
        sources.swift(!self.navigations.is_empty(), "reader/ReaderLinkGate");
        sources.swift(self.place, "reader/ReaderPlace");
        sources.swift(commands, "reader/DocumentCommands");
    }

    pub(super) fn emit_uikit(
        &self,
        inputs: CapturedInputs,
        header: &mut String,
        swift: &mut String,
    ) {
        let prefix = CapturedInputs::session_prefix(Some(inputs), false);
        *header += &format!(
            "uint32_t {prefix}webview_policy(void *, uint64_t, const ExactSceneTarget *);\n\
             bool {prefix}webview_sizes(void *, uint64_t, const ExactSceneTarget *, uint32_t, float, float);\n"
        );
        *swift += &format!("let readerPolicy = {prefix}webview_policy\n");
        swift.push_str(
            r#"@MainActor func syncReaderFace(_ host: SessionView, _ id: UInt32) {
  guard let reader = host.views[id] as? ExactWebViewReader, let session = host.session,
    let snapshot = host.snapshot, let node = snapshot.node(id)
  else { return }
  let sessionID = snapshot.header.session
  var target = ExactSceneTarget(revision: snapshot.header.revision, node: id, generation: node.generation)
  let doc = readerPolicy(session, sessionID, &target)
  guard doc != 0 else { return reader.detach() }
  let source = stringBytes {
    exact_snapshot_side_text(snapshot.raw, SceneTable.webviewsource.rawValue, UInt64(id), $0)
  }
"#,
        );
        let resize = format!(
            "      if {prefix}webview_sizes(current, sessionID, &target, doc, width, height) {{ host.take() }}\n      return true\n"
        );
        self.present(
            &Answers {
                live: "",
                post: r"    guard let input = shown.nativeTarget(id) else { return true }
    host.nativeInput(input, kind, request: request, value: value, reportError: false)
    return true
",
                resize: &resize,
            },
            swift,
        );
        swift.push_str("}\n");
    }
}

#[cfg(test)]
#[path = "reader_tests.rs"]
mod tests;

//! End-to-end compiler & Plan IR verification for declarative typed routing (`LLP 1209` D2).

use exact_plan::{RouteParamKind, RoutePresentation};

#[test]
fn declarative_typed_routes_compile_params_queries_redirects_guards_modals_shell_and_reset() {
    let src = r#"
enum SortOrder = Relevance | Newest

routes nav shell=AppShell:
  notes "/" NotesList:
    newNote "/notes/new" modal NewNote detents="medium,large"
    preview "/notes/preview" fullscreen PreviewNote
    inspector "/notes/inspect" modal-on-compact InspectorNote
    note "/notes/:id: uint" ?edit: bool = false & sort: SortOrder = Relevance NoteDetail:
      when signedIn else redirect login
  login "/login" ?next: string = "/" Login
  redirect "/n/:id: uint" -> note status = 301
  notfound NotFound

component App:
  state signedIn = true
  action openNote(n: number):
    nav = push(nav, path("note", n))
  action signOut:
    signedIn = false
    nav = reset(nav, "/login")
  view:
    column:
      outlet

component AppShell:
  slot
  view:
    column testId="shell":
      children

component NotesList:
  view:
    text "Notes"

component NoteDetail:
  props:
    id: number
    edit: bool
    sort: string
  state draft = ""
  view:
    column:
      text `${id}` testId="note-id"
      text `${edit}` testId="note-edit"
      text sort testId="note-sort"

component NewNote:
  view:
    text "New"

component PreviewNote:
  view:
    text "Preview"

component InspectorNote:
  view:
    text "Inspect"

component Login:
  props:
    next: string
  view:
    text next

component NotFound:
  view:
    text "404"
"#;

    let plan = contract::compile(src).expect("declarative typed routes compile cleanly");
    // Re-decode through binary codec to verify wire round-trip.
    let bytes = plan.encode();
    let decoded = exact_plan::Plan::decode(&bytes).expect("plan wire decode succeeds");

    // Presentations & detents on routes.
    let find_route = |name: &str| {
        decoded
            .routes
            .iter()
            .find(|r| decoded.str(r.name) == name)
            .unwrap()
    };
    assert_eq!(find_route("notes").presentation, RoutePresentation::Push);
    assert_eq!(find_route("newNote").presentation, RoutePresentation::Sheet);
    assert_eq!(decoded.str(find_route("newNote").detents), "medium,large");
    assert_eq!(
        find_route("preview").presentation,
        RoutePresentation::FullScreen
    );
    assert_eq!(
        find_route("inspector").presentation,
        RoutePresentation::ModalOnCompact
    );

    // Route-scoped typed path & query params.
    let id_param = decoded
        .route_params
        .iter()
        .find(|p| decoded.str(p.name) == "id")
        .expect("id path param emitted");
    assert!(!id_param.is_query);
    assert_eq!(id_param.kind, RouteParamKind::SafeUint);
    assert!(id_param.identity);

    let edit_param = decoded
        .route_params
        .iter()
        .find(|p| decoded.str(p.name) == "edit")
        .expect("edit query param emitted");
    assert!(edit_param.is_query);
    assert_eq!(edit_param.kind, RouteParamKind::Bool);
    assert_eq!(decoded.str(edit_param.default_value), "false");

    let sort_param = decoded
        .route_params
        .iter()
        .find(|p| decoded.str(p.name) == "sort")
        .expect("sort enum query param emitted");
    assert!(sort_param.is_query);
    assert_eq!(sort_param.kind, RouteParamKind::Enum);
    assert_eq!(decoded.str(sort_param.enum_values), "Relevance,Newest");

    // Static redirect rule emitted.
    assert_eq!(decoded.redirects.len(), 1);
    assert_eq!(decoded.str(decoded.redirects[0].from_pattern), "/n/:id");
    assert_eq!(decoded.redirects[0].status, 301);
    assert_eq!(decoded.str(decoded.redirects[0].param_map), "id=id");

    // Synchronous route guard emitted.
    assert_eq!(decoded.route_guards.len(), 1);
    assert_eq!(decoded.str(decoded.route_guards[0].slot_name), "signedIn");
    let guard_target = &decoded.routes[decoded.route_guards[0].redirect_to.0 as usize];
    assert_eq!(decoded.str(guard_target.name), "login");
}

#[test]
fn seeded_invalid_typed_path_arg_redirect_overlap_and_guard_target_are_refused() {
    // 1. Seeded: passing string to `:id: uint` in `path("note", ...)` is refused.
    let bad_path_arg = r#"
routes nav
  notes "/" NotesList
    note "/notes/:id: uint" NoteDetail
  notfound NotFound

component App
  action goBad
    nav = push(nav, path("note", "not-a-number"))
  view
    outlet

component NotesList
  view
    text "Notes"

component NoteDetail
  props
    id: number
  view
    text `${id}`

component NotFound
  view
    text "404"
"#;
    let err = contract::compile(bad_path_arg).unwrap_err().to_string();
    assert!(
        err.contains("number") || err.contains("uint") || err.contains("type"),
        "expected typed path arg mismatch, got: {err}"
    );

    // 2. Seeded: redirect overlapping an existing route pattern is refused (acyclic by construction).
    let overlap_redirect = r#"
routes nav
  notes "/" NotesList
    note "/notes/:id: uint" NoteDetail
  redirect "/notes/:id: uint" -> note
  notfound NotFound

component App
  view
    outlet

component NotesList
  view
    text "Notes"

component NoteDetail
  props
    id: number
  view
    text `${id}`

component NotFound
  view
    text "404"
"#;
    let err = contract::compile(overlap_redirect).unwrap_err().to_string();
    assert!(
        err.contains("redirect") || err.contains("overlap") || err.contains("shadow"),
        "expected redirect overlap error, got: {err}"
    );

    // 3. Seeded: guard targeting an undeclared route is refused.
    let bad_guard = r#"
routes nav
  notes "/" NotesList
    when signedIn else redirect nonexistent
  notfound NotFound

component App
  state signedIn = true
  view
    outlet

component NotesList
  view
    text "Notes"

component NotFound
  view
    text "404"
"#;
    let err = contract::compile(bad_guard).unwrap_err().to_string();
    assert!(
        err.contains("nonexistent") || err.contains("guard") || err.contains("route"),
        "expected undeclared guard target error, got: {err}"
    );
}

/// An `inspector` route is a sheet that also asks to attach beside its parent (LLP 1263.001 D1).
#[test]
fn an_inspector_route_is_a_sheet_that_can_attach_beside_its_parent() {
    let source = r#"routes nav:
  home "/" Home:
    details "/details" inspector Details detents="large"
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      outlet
component Home:
  view:
    text "Home"
component Details:
  view:
    text "Details"
"#;
    let plan = contract::compile(source).unwrap();
    assert_eq!(plan.routes[1].presentation, RoutePresentation::Sheet);
    assert_eq!(plan.str(plan.routes[1].detents), "large");
    let inspectors: Vec<_> = plan.route_inspectors.iter().map(|i| i.route.0).collect();
    assert_eq!(inspectors, [1]);

    let fragment = source.replace(
        "    details \"/details\"",
        "    Extra()\n  fragment Extra():\n    details \"details\"",
    );
    let mounted = contract::compile(&fragment).unwrap();
    assert_eq!(mounted.route_inspectors.len(), 1);

    let modal = source.replace("inspector", "modal");
    let lean = |source: &str| contract::lean::lean(source, "Routes").unwrap();
    assert_eq!(lean(source), lean(&modal));
    let modal = contract::compile(&modal).unwrap();
    assert!(modal.route_inspectors.is_empty());
    for (from, to, id) in [
        ("inspector", "inspector modal", "syntax-route-presentation"),
        ("inspector", "modal inspector", "syntax-route-presentation"),
        (
            "\"/\" Home",
            "\"/\" inspector Home",
            "syntax-route-presentation",
        ),
        ("inspector", "split inspector", "route-split-modal"),
        ("inspector", "inspector sizing=\"form\"", "route-sizing"),
    ] {
        let error = contract::compile(&source.replace(from, to)).unwrap_err();
        assert_eq!(error.id, id, "{to}");
    }
}

/// Only a component added by the outlet can read the motion preference
/// through Still (LLP 1223.001 D2).
#[test]
fn components_the_outlet_adds_keep_reduced_motion_rows() {
    let shell = r#"routes nav shell=Frame:
  home "/" Home"#;
    let pending = r#"routes nav pending=Calm:
  home "/" Home:
    detail "/detail" Detail:
      when canEnter else redirect login"#;
    let route_pending = r#"routes nav:
  home "/" Home:
    detail "/detail" Detail pending=Calm:
      when canEnter else redirect login"#;
    let empty = r#"routes nav:
  home "/" split Home width=240 minWidth=600 empty=Calm:
    detail "/detail" Detail"#;
    let compile = |routes: &str, view: &str| {
        let src = format!(
            r#"
type Session = {{
  signedIn: bool,
}}

source getSession() -> Session:
  url "https://notes.example/session"

{routes}
  login "/login" Login
  notfound Missing

component App:
  resource session = getSession() as shape Session else empty()
  derive canEnter = session.signedIn
  fragment screens():
    outlet
  view:
    column:
      {view}

component Frame:
  slot
  view:
    column(class=Still):
      children

component Calm:
  view:
    column(class=Still):
      text "Waiting"

component Detail:
  view:
    text "Detail"

component Login:
  view:
    text "Login"

component Home:
  view:
    text "Home"

component Missing:
  view:
    text "Missing"

style Still:
  opacity=0.5
  when env.reducedMotion:
    opacity=1
"#
        );
        contract::compile(&src).unwrap_or_else(|e| panic!("{routes}: {e}"))
    };
    for (routes, view) in [
        (shell, "screens()"),
        (pending, "outlet"),
        (route_pending, "outlet"),
        (empty, "outlet"),
    ] {
        let plan = compile(routes, view);
        assert!(
            exact_plan_analysis::viewport_reads::Reads::of(&plan).reads("prefersReducedMotion"),
            "lost reduced-motion style in {routes}"
        );
    }

    let unguarded = r#"routes nav pending=Calm:
  home "/" Home"#;
    for (routes, view) in [(unguarded, "outlet"), (shell, "Home()")] {
        let plan = compile(routes, view);
        assert!(
            !plan
                .resources
                .iter()
                .any(|r| plan.str(r.source) == "exactViewport"),
            "unused component added a viewport resource in {routes}"
        );
    }
}

#[test]
fn the_shell_empty_pane_and_both_pending_views_can_key_a_call() {
    let src = r#"type Session = {
  signedIn: bool,
}
source getSession() -> Session:
  url "https://notes.example/session"
routes nav shell=Frame pending=Waiting:
  home "/" split Home width=240 minWidth=600 empty=Blank:
    detail "/detail" Detail pending=Reading:
      when canEnter else redirect login
  login "/login" Login
component App:
  resource session = getSession() as shape Session else empty()
  derive canEnter = session.signedIn
  view:
    main:
      outlet
component Frame:
  slot
  view:
    column:
      Header() key=1
      children
component Blank:
  view:
    column:
      EmptyCard() key=2
component Waiting:
  view:
    column:
      Splash() key=3
component Reading:
  view:
    column:
      LoadCard() key=4
component Home:
  view:
    text "Home"
component Detail:
  view:
    text "Detail"
component Login:
  view:
    text "Login"
component Header:
  view:
    text "Header"
component EmptyCard:
  view:
    text "EmptyCard"
component Splash:
  view:
    text "Splash"
component LoadCard:
  view:
    text "LoadCard"
"#;
    let plan = contract::compile(src).unwrap();
    for name in ["Header", "EmptyCard", "Splash", "LoadCard"] {
        assert!(
            plan.component_defs.iter().any(|d| plan.str(d.name) == name),
            "{name}"
        );
    }
}

const EDITORS: &str = r#"
routes nav:
  fragment EditorSteps():
    sentence "sentence" Sentence
    picker "picker" modal Picker
  cards "/cards" Cards:
    cardsEdit "/cards/:id/edit" modal Editor:
      EditorSteps()
  archive "/archive" Archive:
    archiveEdit "/archive/:id/edit" modal Editor:
      EditorSteps()
  notfound Cards

component App:
  state signedIn = true
  view:
    main:
      outlet

component Cards:
  view:
    text "Cards"

component Archive:
  view:
    text "Archive"

component Editor:
  props:
    id: string
  view:
    text id

component Sentence:
  props:
    id: string
  view:
    text id

component Picker:
  view:
    text "Picker"
"#;

#[test]
fn route_fragments_expand_in_mount_order() {
    let plan = contract::compile(EDITORS).unwrap();
    let names: Vec<_> = plan.routes.iter().map(|r| plan.str(r.name)).collect();
    assert_eq!(
        names,
        [
            "cards",
            "cardsEdit",
            "cardsEdit.sentence",
            "cardsEdit.picker",
            "archive",
            "archiveEdit",
            "archiveEdit.sentence",
            "archiveEdit.picker",
            "notfound",
        ]
    );
    for (editor, list) in [(1, "cards"), (5, "archive")] {
        for (offset, step, presentation) in [
            (1, "sentence", RoutePresentation::Push),
            (2, "picker", RoutePresentation::Sheet),
        ] {
            let row = &plan.routes[editor + offset];
            assert_eq!(row.parent.unwrap().0 as usize, editor);
            assert_eq!(plan.str(row.pattern), format!("/{list}/:id/edit/{step}"));
            assert_eq!(row.presentation, presentation);
            let url = format!("/{list}/7/edit/{step}");
            assert_eq!(
                exact_core_route::canonical_url(&plan, Some(&url)).unwrap(),
                url
            );
        }
    }

    let typed = EDITORS
        .replace(":id/edit", ":id: uint/edit")
        .replace("id: string", "id: number")
        .replace("text id", "text `${id}`")
        .replace(
            "\"sentence\" Sentence",
            "\"sentence\" ?draft: bool = false Sentence:\n      when signedIn else redirect cards",
        );
    let plan = contract::compile(&typed).unwrap();
    let rows = |kind| {
        plan.route_params
            .iter()
            .filter(|p| p.kind == kind)
            .map(|p| p.route.0)
            .collect::<Vec<_>>()
    };
    assert_eq!(rows(RouteParamKind::SafeUint), [1, 2, 3, 5, 6, 7]);
    assert_eq!(rows(RouteParamKind::Bool), [2, 6]);
    assert_eq!(plan.route_guards.len(), 2);
}

#[test]
fn route_fragments_locate_declarations_and_mounts() {
    for (bad, expected) in [
        ("EditorSteps()", "syntax-fragment-cycle"),
        ("sentence \"picker\" Picker", "route-duplicate"),
        ("picker \"sentence\" Picker", "route-shadowed"),
        ("picker \":id\" Picker", "route-pattern"),
        ("picker \"picker\" ?id: string Picker", "route-pattern"),
    ] {
        let src = EDITORS.replace("picker \"picker\" modal Picker", bad);
        let err = contract::compile(&src).unwrap_err();
        assert_eq!(err.id, expected, "{bad}: {err}");
        assert_eq!(err.span.line, 5, "{bad}: {err}");
        assert!(err.message.contains("8:7"), "{bad}: {err}");
    }
    let literal_first = EDITORS.replace("\"picker\" modal Picker", "\":step\" Picker");
    contract::compile(&literal_first).unwrap();
    let overlap = EDITORS.replace(
        "  notfound Cards",
        "  clash \"/cards/7/edit/sentence\" Cards\n  notfound Cards",
    );
    let err = contract::compile(&overlap).unwrap_err();
    assert_eq!(err.id, "route-shadowed");
    assert!(
        err.message.contains("4:5") && err.message.contains("8:7"),
        "{err}"
    );
}

#[test]
fn relative_paths_require_a_child_at_every_use_of_the_caller() {
    let source = EDITORS.replacen("text id", r#"link "Next" href=path("./sentence")"#, 1);
    let absolute = r#"path("cardsEdit.sentence", id)"#;
    for invalid in [
        source.replace(
            "      EditorSteps()\n  notfound",
            "      picker \"/archive/:id/edit/picker\" Picker\n  notfound",
        ),
        source.replace("      outlet", "      Editor(id=\"7\")\n      outlet"),
    ] {
        let e = contract::compile(&invalid).unwrap_err();
        assert_eq!(e.id, "route-unknown", "{e}");
        assert!(e.message.contains("absolute named route"), "{e}");
        contract::compile(&invalid.replace(r#"path("./sentence")"#, absolute)).unwrap();
    }
    for unused in [
        source
            .replace("      outlet", "      text \"None\"")
            .replace("./sentence", "./absent"),
        source.replace(
            "component Editor:",
            "component Editor:\n  derive ignored = path(\"./absent\")",
        ),
    ] {
        let e = contract::compile(&unused).unwrap_err();
        assert_eq!(e.id, "route-unknown", "{e}");
        assert!(e.message.contains("absolute named route"), "{e}");
    }
    let typed = source
        .replace(
            "\"sentence\" Sentence",
            "\"sentence/:part: uint\" ?draft: bool = false Sentence",
        )
        .replace(
            r#"path("./sentence")"#,
            r#"path("./sentence", 3, draft=true)"#,
        );
    contract::compile(&typed).unwrap();
    for invalid in [
        typed.replace(", 3,", ", false,"),
        typed.replace("draft=true", "draft=3"),
    ] {
        assert_eq!(contract::compile(&invalid).unwrap_err().id, "type-argument");
    }
}

#[test]
fn route_fragments_compare_decoded_literals_before_reporting_an_overlap() {
    let special = "  special \"/caf%C3%A9/new\"\n";
    let home = "  home \"/\":\n    Steps()\n";
    let source = |rows: &str| {
        format!(
            r#"routes nav:
  fragment Steps():
    step "café/:id"
{rows}component App:
  view:
    text top(nav).name
"#
        )
    };
    contract::compile(&source(&format!("{special}{home}"))).unwrap();
    let e = contract::compile(&source(&format!("{home}{special}"))).unwrap_err();
    assert_eq!((e.id.as_str(), e.span.line), ("route-shadowed", 6));
    for expected in ["5:5", "/caf%C3%A9/new", "Declare special first"] {
        assert!(e.message.contains(expected), "{e}");
    }
}

#[test]
fn route_fragments_can_be_redirect_and_guard_targets() {
    let source = EDITORS.replace(
        "  notfound Cards",
        "  redirect \"/old/:id\" -> cardsEdit.sentence\n  notfound Cards",
    );
    let plan = contract::compile(&source).unwrap();
    assert_eq!(
        exact_core_route::canonical_url(&plan, Some("/old/7")).unwrap(),
        "/cards/7/edit/sentence"
    );
    let guarded = r#"routes nav:
  fragment Steps():
    start "start"
  home "/":
    Steps()
  detail "/detail":
    when allowed else redirect home.start
component App:
  state allowed = false
  view:
    text top(nav).name
"#;
    let plan = contract::compile(guarded).unwrap();
    assert_eq!(plan.route_guards[0].redirect_to.0, 1);
    let bad = guarded.replace("\"start\"", "\"start/:id\"");
    assert_eq!(
        contract::compile(&bad).unwrap_err().id,
        "route-guard-target-params"
    );
}

#[test]
fn route_fragments_require_an_outlet_for_relative_links() {
    let manual = r#"      for e in stack(nav) key=e.id:
        if e.name == "cardsEdit":
          Editor(id=e.params.id)"#;
    let source = EDITORS.replace("      outlet", manual).replacen(
        "text id",
        r#"link "Next" href=path("./sentence")"#,
        1,
    );
    let e = contract::compile(&source).unwrap_err();
    assert_eq!(e.id, "route-unknown");
    assert!(
        e.message.contains("outlet") && e.message.contains("absolute named route"),
        "{e}"
    );
    contract::compile(
        &source.replace(r#"path("./sentence")"#, r#"path("cardsEdit.sentence", id)"#),
    )
    .unwrap();
}

#[test]
fn route_fragments_are_checked_and_formatted_even_without_a_mount() {
    let source =
        "routes nav:\n  fragment Steps():\n    step \"step\" ?q: bool = false\n  home \"/\"\n";
    assert_eq!(contract_syntax::fmt::format(source).unwrap(), source);
    for row in [r#"step "/abs""#, r#"tab step "tab""#, "notfound", "Steps()"] {
        let invalid = source.replace("step \"step\" ?q: bool = false", row);
        let e = contract_syntax::parse(&invalid).unwrap_err();
        assert_eq!(e.span.line, 3);
        assert!(!e.message.contains("mounted"), "{e:?}");
        if row == "Steps()" {
            assert_eq!(e.id, "syntax-fragment-cycle");
        } else {
            assert!(e.message.contains("relative child"), "{e:?}");
        }
    }
}

#[test]
fn route_fragments_link_authored_names_to_calls_and_relative_paths() {
    let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../tests/fixtures/editor-steps.contract");
    let json = contract::editor_symbols_json(&path, None).unwrap();
    let graph: serde_json::Value = serde_json::from_str(&json).unwrap();
    let defs = graph["definitions"].as_array().unwrap();
    let refs = graph["references"].as_array().unwrap();
    for (name, line, col, count) in [
        ("EditorSteps", 2, 12, 2),
        ("cardsEdit.sentence", 3, 5, 1),
        ("archiveEdit.sentence", 3, 5, 1),
    ] {
        let index = defs
            .iter()
            .position(|d| d["name"] == name)
            .unwrap_or_else(|| panic!("missing {name}"));
        assert_eq!(defs[index]["line"], line);
        assert_eq!(defs[index]["col"], col);
        assert_eq!(
            refs.iter().filter(|r| r["to"] == index).count(),
            count,
            "{name}"
        );
    }
}

#[test]
fn a_pushed_field_edits_only_the_presenting_visit() {
    use crate::vnext::{boot, exact_runner::Event, text_of, view_id, EmptySource};
    let source = r#"
routes nav:
  edit "/" Editor:
    meaning "/meaning" Meaning

component App:
  view:
    main navigationKey=`${top(nav).id}` width="100%" height="100%":
      outlet

component Editor(visitId: string):
  state draft = "First"
  derive valid = draft.length > 2
  action change(value: string):
    draft = value
  action show:
    nav = push(nav, path("meaning"))
  action cancel:
    nav = back(nav)
  provide:
    draft
    valid
    change
  view:
    column:
      text `${draft} / ${valid}` testId=`draft-${visitId}`
      button "Meaning" press=show testId=`show-${visitId}`
      button "Cancel" press=cancel testId=`cancel-${visitId}`

component Meaning(visitId: string):
  inject:
    draft: string
    valid: bool
    change: action(string)
  action edit:
    nav = push(nav, path("edit"))
  view:
    column:
      input value=draft input=change aria-label="Meaning" testId=`input-${visitId}`
      text `${draft} / ${valid}` testId=`check-${visitId}`
      button "Edit again" press=edit testId=`edit-${visitId}`
"#;
    let (_, mut r) = boot(source, EmptySource);
    for (id, event, first) in [
        ("show-0", Event::Press, "First / true"),
        ("input-1", Event::Input("A".into()), "A / false"),
        ("input-1", Event::Input("One".into()), "One / true"),
        ("edit-1", Event::Press, "One / true"),
        ("show-2", Event::Press, "One / true"),
        ("input-3", Event::Input("Two".into()), "One / true"),
    ] {
        r.dispatch(view_id(&r, id), event).unwrap();
        assert_eq!(text_of(&r, "draft-0"), first);
        assert_eq!(text_of(&r, "check-1"), first);
    }
    assert_eq!(r.host_back().unwrap(), Some(()));
    assert_eq!(text_of(&r, "draft-2"), "Two / true");
    r.dispatch(view_id(&r, "cancel-2"), Event::Press).unwrap();
    assert_eq!(text_of(&r, "check-1"), "One / true");
    r.dispatch(view_id(&r, "edit-1"), Event::Press).unwrap();
    assert_eq!(text_of(&r, "draft-4"), "First / true");

    let detached = source
        .replace("    meaning", "    other \"/other\" Meaning\n    meaning")
        .replace("path(\"edit\")", "path(\"other\")");
    let (_, mut r) = boot(&detached, EmptySource);
    r.dispatch(view_id(&r, "show-0"), Event::Press).unwrap();
    r.dispatch(view_id(&r, "edit-1"), Event::Press).unwrap();
    r.dispatch(view_id(&r, "input-2"), Event::Input("Alone".into()))
        .unwrap();
    assert_eq!(text_of(&r, "check-2"), "Alone / true");
    assert_eq!(text_of(&r, "draft-0"), "First / true");

    for wrong in [
        source.replace("action(string)", "action(number)"),
        source.replace("valid: bool", "valid: string"),
    ] {
        let error = contract::compile(&wrong).unwrap_err();
        assert_eq!(error.id, "type-provide", "{error}");
    }
    let sibling = source.replace("    meaning", "  meaning");
    assert_eq!(
        contract::compile(&sibling).unwrap_err().id,
        "syntax-missing-provide"
    );
}

const ROUTED_FIELD: &str = r#"
routes nav:
  home "/" Home
  edit "/edit" ?mode: string = "fresh" Editor:
    when allowed else redirect home
    meaning "/edit/meaning" ?mode: string = "field" Meaning
component App:
  state allowed = true
  action edit:
    nav = push(nav, path("edit", mode="parent"))
  action pushField:
    nav = push(nav, path("meaning", mode="child"))
  action replaceField:
    nav = replace(nav, path("meaning", mode="child"))
  action forbid:
    allowed = false
  view:
    main navigationKey=`${top(nav).id}`:
      outlet
component Home:
  view:
    text "Home" testId="home"
component Editor(mode: string):
  state draft = mode
  provide:
    draft
    valid = true
  view:
    text draft testId="editor"
component Meaning(mode: string):
  chrome:
    bar = "none"
  inject:
    draft: string
  state count = 0
  action countUp:
    count = count + 1
  view:
    column testId="field":
      text `${draft}/${mode}/${count}` testId="status"
      button "Count" press=countUp testId="count"
"#;

#[test]
fn a_replacement_gets_fresh_bindings_and_its_own_navigation_key() {
    use crate::vnext::{boot, exact_runner::Event, text_of, view_id, EmptySource};
    use exact_kernel_style::PropId;
    let (_, mut r) = boot(ROUTED_FIELD, EmptySource);
    r.act("edit", vec![]).unwrap();
    r.act("pushField", vec![]).unwrap();
    r.dispatch(view_id(&r, "count"), Event::Press).unwrap();
    assert_eq!(text_of(&r, "status"), "parent/child/1");
    r.host_back().unwrap();
    r.act("pushField", vec![]).unwrap();
    assert_eq!(text_of(&r, "status"), "parent/child/0");
    r.host_back().unwrap();
    r.act("replaceField", vec![]).unwrap();
    assert_eq!(text_of(&r, "status"), "fresh/child/0");
    assert!(r.kernel().find_by_test_id("editor").is_empty());
    let field = r
        .kernel()
        .node_by_key(r.kernel().find_by_test_id("field")[0])
        .unwrap();
    assert_eq!(field.props.str(PropId::NavigationKey), Some("4"));
    assert_eq!(field.props.str(PropId::NavigationBar), Some("none"));
    r.act("forbid", vec![]).unwrap();
    assert!(r.kernel().find_by_test_id("field").is_empty());
}

#[test]
fn each_visit_asks_only_for_its_own_resource() {
    use crate::vnext::{boot, EmptySource};
    let api = r#"api store:
  url "https://shop.example"
  source item(id: string) -> string:
    get "/item/{id}"
  source save(title: string) -> string:
    post "/notes"
    body json
"#;
    let src = ROUTED_FIELD
        .replace(
            "  provide:",
            r#"  resource note = store.item(draft)
  mutation saved as shape string
  action save:
    send saved = store.save(draft)
  provide:"#,
        )
        .replace(
            "  state count",
            "  resource hint = store.item(mode)\n  state count",
        );
    let (plan, mut r) = boot(&format!("{api}{src}"), EmptySource);
    assert_eq!(plan.resources.len(), 2);
    assert_eq!(plan.mutations.len(), 1);
    for (op, expected) in [
        ("edit", "parent"),
        ("pushField", "child"),
        ("replaceField", "child"),
    ] {
        r.act(op, vec![]).unwrap();
        let work = r.take_requests();
        assert_eq!(work.len(), 1, "{op}");
        assert!(work[0].request.url.ends_with(expected));
        if op == "pushField" {
            r.host_back().unwrap();
            assert!(!r.holds(work[0].ticket));
        }
    }
}

#[test]
fn a_nested_field_checks_the_presenting_editors_providers() {
    let nested = format!(
        r#"{}
      Field()
component Field:
  inject:
    valid: string
  view:
    text "Field"
"#,
        ROUTED_FIELD.trim_end()
    );
    let err = contract::compile(&nested).unwrap_err();
    assert_eq!(err.id, "type-provide", "{err}");
    let indirect = nested
        .replace("  inject:\n    draft: string\n", "")
        .replace("${draft}/", "")
        .replace("valid: string", "valid: bool")
        .replace("text \"Field\"", "text `${valid}`");
    contract::compile(&indirect).unwrap();
}

#[test]
fn a_preview_action_stub_cannot_hide_the_editor_value() {
    let src = r#"routes nav:
  edit "/" split Editor:
    meaning "/meaning" Meaning
component App:
  view:
    main:
      outlet
component Editor:
  provide:
    draft = "From editor"
  view:
    text (splitCollapsed(nav, "edit") ? "One" : "Two")
component Meaning:
  inject:
    draft: string
  view:
    text draft
component Demo:
  view:
    column:
      Editor()
      Container()
component Container:
  provide:
    draft = "Demo"
  view:
    Meaning()
component Stub:
  inject:
    draft: action()
  view:
    button "Go" press=draft
preview "Stub":
  main:
    Stub()
    Demo()
    outlet
"#;
    let result =
        contract::verify_previews_path_json("app.contract".as_ref(), None, Some(src)).unwrap();
    assert_eq!(result["ok"], true, "{result}");
}

#[test]
fn a_pushed_field_can_require_the_navigation_bar() {
    let src = ROUTED_FIELD
        .replace("main navigationKey=`${top(nav).id}`:", "main:")
        .replace("  chrome:\n    bar = \"none\"\n", "")
        .replace(
            "      text `${draft}",
            r#"      header requires="navigation-bar":
        text "Meaning" role="heading" aria-level=2
        button press=countUp aria-label="Done" -exact-button-role="confirm" -exact-bar-axis="horizontal-only"
      text `${draft}"#,
        );
    contract::compile(&src).unwrap();
    let wrapped = src.replace("      outlet", "      column:\n        outlet");
    assert_eq!(
        contract::compile(&wrapped).unwrap_err().id,
        "lower-route-bar"
    );
}

#[test]
fn a_pushed_field_keeps_its_own_guard_and_state() {
    use crate::vnext::{boot, exact_runner::Event, text_of, view_id, EmptySource};
    let src = ROUTED_FIELD.replace(
        "when allowed",
        r#"when allowed || top(nav).name == "meaning""#,
    );
    let (_, mut r) = boot(&src, EmptySource);
    r.act("edit", vec![]).unwrap();
    r.act("pushField", vec![]).unwrap();
    r.dispatch(view_id(&r, "count"), Event::Press).unwrap();
    r.act("forbid", vec![]).unwrap();
    assert!(r.kernel().find_by_test_id("editor").is_empty());
    assert_eq!(text_of(&r, "status"), "parent/child/1");
}

#[test]
fn a_slot_binding_does_not_opt_the_field_into_parent_providers() {
    use crate::vnext::{boot, text_of, EmptySource};
    let src = r#"
routes nav:
  edit "/" Editor:
    meaning "/meaning" Meaning
component App:
  action show:
    nav = push(nav, path("meaning"))
  view:
    main:
      outlet
component Editor:
  provide:
    chosen = "parent"
    theme = "parent"
  view:
    text "Editor"
component Meaning:
  inject:
    theme: string = "default"
  view:
    column:
      text theme testId="theme"
      Picker():
        Item()
component Picker:
  slot:
    chosen = "local"
  view:
    column:
      children
component Item:
  inject:
    chosen: string
  view:
    text chosen testId="choice"
"#;
    let (_, mut r) = boot(src, EmptySource);
    r.act("show", vec![]).unwrap();
    assert_eq!(text_of(&r, "choice"), "local");
    assert_eq!(text_of(&r, "theme"), "default");

    // A regular provider inside the picker does not cover its caller’s fill.
    let caller = src.replace("  slot:", "  slot\n  provide:");
    let (_, mut r) = boot(&caller, EmptySource);
    r.act("show", vec![]).unwrap();
    assert_eq!(text_of(&r, "choice"), "parent");
}

#[test]
fn the_presenting_editor_must_resolve_its_own_inputs() {
    let src = r#"routes nav:
  home "/" Home:
    edit "/edit" Editor:
      field "/edit/field" Field
component App:
  view:
    main:
      outlet
component Home:
  provide:
    initial = "Start"
  view:
    text "Home"
component Editor:
  inject:
    initial: string
  provide:
    draft = initial
  view:
    text initial
component Field:
  inject:
    draft: string
  view:
    text draft
"#;
    let err = contract::compile(src).unwrap_err();
    assert_eq!(err.id, "syntax-missing-provide", "{err}");
    assert!(err.message.contains("draft"), "{err}");
}

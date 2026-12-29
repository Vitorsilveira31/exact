use crate::chunk_api::{check_chunk_ratchets, FunctionSpan};
use crate::tests::build_app;
use std::path::Path;

pub(super) use super::component_dom::extract_scripts;

pub(crate) fn collect_function_spans(js: &str) -> Vec<FunctionSpan> {
    use oxc_ast::AstKind;
    use oxc_span::GetSpan;
    let allocator = oxc_allocator::Allocator::default();
    let parsed = oxc_parser::Parser::new(&allocator, js, oxc_span::SourceType::mjs()).parse();
    assert!(
        parsed.diagnostics.is_empty(),
        "emitted web JS must parse cleanly: {:?}",
        parsed.diagnostics
    );
    let built = oxc_semantic::SemanticBuilder::new()
        .with_build_nodes(true)
        .build(&parsed.program);
    let nodes = built.semantic.nodes();
    let mut spans = Vec::new();
    for node in nodes.iter() {
        let bytes = match node.kind() {
            AstKind::Function(f) => f
                .body
                .as_ref()
                .map(|b| (b.span.end - b.span.start) as usize),
            AstKind::ArrowFunctionExpression(a) => {
                let s = a.body.span();
                Some((s.end - s.start) as usize)
            }
            _ => None,
        };
        let Some(bytes) = bytes else { continue };
        let enclosing_fns = nodes
            .ancestors(node.id())
            .skip(1)
            .filter(|anc| {
                matches!(
                    anc.kind(),
                    AstKind::Function(_) | AstKind::ArrowFunctionExpression(_)
                )
            })
            .count();
        // Depth 0 is module top-level or outer IIFE/export wrapper; depth >= 2 is a
        // nested closure inside a helper/view function.
        spans.push(FunctionSpan {
            nested: enclosing_fns >= 2,
            bytes,
        });
    }
    spans
}

#[track_caller]
pub(super) fn component_page(manifest: &str, source: &str) -> String {
    let (dir, result) = build_app(manifest, source, false);
    assert_eq!(result.exit_code, 0, "{result:?}");
    std::fs::read_to_string(dir.path().join("out/index.html")).unwrap()
}

fn repeated_component_app(uses: usize) -> String {
    let variants = [
        "neutral", "info", "success", "warning", "danger", "accent", "muted",
    ];
    let mut s = String::from(
        "component App\n  state flipped = false\n  action toggle\n    flipped = !flipped\n  view\n    column\n      button \"Toggle\" press=toggle\n",
    );
    for i in 0..uses {
        let v = variants[i % variants.len()];
        s.push_str(&format!(
            "      Badge(variant=\"{v}\", label=\"Item {i}\", active=flipped)\n"
        ));
    }
    s.push_str(
        r##"
component Badge
  props
    variant: string
    label: string
    active: bool
  derive bg = variant == "danger" ? "#dc2626" : variant == "warning" ? "#d97706" : variant == "success" ? "#16a34a" : variant == "info" ? "#2563eb" : variant == "accent" ? "#7c3aed" : variant == "muted" ? "#6b7280" : "#374151"
  derive fg = variant == "warning" ? "#111827" : "#ffffff"
  derive caption = active ? `${label} (on)` : label
  view
    row gap=6 padding="4px 8px" border-radius=6 background-color=bg
      text caption color=fg font-size=12 font-weight=600
      if active
        text "live" color=fg font-size=10
"##,
    );
    s
}

/// W10 scaling law + structural hoisting ratchets (`LLP 1243.002` D3):
/// 50 vs. 400 uses of a compiled-once component emits one top-level `_c0(k,$p)` factory,
/// `<= 96 B/use` JS growth, `0` nested closures >= 4,096 B, and body-span ratio <= 2.25x.
#[test]
fn web_component_factories_obey_w10_linear_js_and_hoisting_ratchets() {
    let app_json = r#"{"name":"badge-w10","id":"com.example.badgew10","app":{"id":"com.example.badgew10","name":"badge-w10"}}"#;
    let scripts = |uses| extract_scripts(&component_page(app_json, &repeated_component_app(uses)));
    let js50 = scripts(50);
    let js400 = scripts(400);
    assert!(
        js50.contains("function _c0(") && js400.contains("function _c0("),
        "expected top-level _c0 component factory in emitted JS"
    );
    assert_eq!(
        js400.matches("function _c0(").count(),
        1,
        "component factory must be emitted exactly once"
    );
    let delta = js400.len().saturating_sub(js50.len());
    let per_use = delta as f64 / 350.0;
    eprintln!(
        "web component factories W10: 50 uses JS={} B, 400 uses JS={} B, delta={} B ({per_use:.2} B/use)",
        js50.len(),
        js400.len(),
        delta
    );
    assert!(
        delta <= 350 * 96,
        "web JS growth per component use exceeded 96 B/use: {per_use:.2} B/use"
    );

    let spans400 = collect_function_spans(&js400);
    let ratio = check_chunk_ratchets(js400.len(), &spans400)
        .expect("web component factory chunk must satisfy hoisting & body-span ratchets");
    eprintln!("web component factories W10 body-span ratio: {ratio}% (limit 225%)");
}

fn curve_d_slot_wrapper_app(depth: usize) -> String {
    let mut s = String::from(
        "component App\n  state label = \"leaf\"\n  action flip\n    label = label == \"leaf\" ? \"flipped\" : \"leaf\"\n  view\n    column\n      button \"Flip\" press=flip\n      L0()\n        text label\n      L0()\n        text label\n",
    );
    for d in 0..depth {
        if d + 1 < depth {
            s.push_str(&format!(
                "\ncomponent L{d}\n  slot\n  view\n    column\n      L{next}()\n        children\n      L{next}()\n        children\n",
                next = d + 1
            ));
        } else {
            s.push_str(&format!(
                "\ncomponent L{d}\n  slot\n  view\n    row\n      children\n      children\n"
            ));
        }
    }
    s
}

/// The trace `script` prints for instance `a` of `def` in a page that shares it with a
/// second use, then in one with a single use, which inlines it.
fn shared_and_inline_traces(def: &str, script: &str) -> [String; 2] {
    let app_json = r#"{"name":"timers","id":"com.example.timers","app":{"id":"com.example.timers","name":"timers"}}"#;
    let page = |uses: &str| {
        let js = extract_scripts(&component_page(
            app_json,
            &format!("component App\n  view\n    column\n{uses}\n{def}"),
        ));
        let trace = super::component_dom::run(&js, script);
        let trace = trace
            .trim_end()
            .trim_end_matches("DOM_OK")
            .trim()
            .to_owned();
        (js.contains("function _c0("), trace)
    };
    let (shared, two) = page("      Use(label=\"a\")\n      Use(label=\"b\")");
    let (inlined, one) = page("      Use(label=\"a\")");
    assert!(
        shared && !inlined,
        "two uses share the def and one inlines it"
    );
    [two, one]
}

/// A new key starts the delay from the current turn. An invalid delay preserves
/// both the previous key and the deadline.
#[test]
fn a_shared_instance_rekey_reads_its_delay_inside_the_turn_as_inline_does() {
    let def = r#"component Use
  props
    label: string
  state key = 0
  state ms = 100
  state rings = 0
  action ring
    rings = rings + 1
  action later
    key = 1
    ms = 250
  action never
    key = 2
    ms = 4294967296
  task t key=key
    after(ms, ring)
  view
    column
      button appearance="none" press=later
        text "later"
      button appearance="none" press=never
        text "never"
      text `${label} ${key} ${rings}`
"#;
    let script = r#"
const a = () => walk(root).find(t => t.startsWith('a '));
const out = [];
advance(30); buttons(root)[0].onclick(ev());
advance(60); buttons(root)[1].onclick(ev()); out.push(a());
advance(279); out.push(a());
advance(280); out.push(a());
console.log(JSON.stringify(out));
"#;
    let [shared, inline] = shared_and_inline_traces(def, script);
    assert_eq!(shared, inline, "shared and inline differ");
    assert_eq!(inline, r#"["a 1 0","a 1 0","a 1 1"]"#);
}

#[test]
fn instance_tasks_keep_the_initial_value_and_the_last_accepted_props() {
    let manifest = r#"{"name":"timers","id":"com.example.timers","app":{"id":"com.example.timers","name":"timers"}}"#;
    let src = r#"component App:
  state delta = 1
  state delay = 300
  action bad:
    delta = 9
    delay = 4294967296
  view:
    column:
      button "bad" press=bad
      Bell(start=4, step=delta, ms=delay)
      Bell(start=8, step=2, ms=500)
component Bell(start: number, step: number, ms: number):
  state count = start
  action ring:
    count = count + step
  task bell key=step:
    after(ms, ring)
  view:
    text `count ${count}`
"#;
    let js = extract_scripts(&component_page(manifest, src));
    assert!(js.contains("function _c0("));
    super::component_dom::run(
        &js,
        r#"
const counts = () => walk(root).filter(t => t.startsWith('count ')).join(',');
const trace = [counts()];
advance(60); buttons(root)[0].onclick(ev());
advance(300); trace.push(counts());
advance(500); trace.push(counts());
if (trace.join('/') !== 'count 4,count 8/count 5,count 8/count 5,count 10') throw Error(trace.join('/'));
"#,
    );
}

/// A shared `every(frame)` runs once per presented frame, not on the clock, and
/// retiring the page stops every instance's tasks.
#[test]
fn shared_frame_tasks_follow_the_page_frames_and_retirement_as_inline_does() {
    let def = r#"component Use
  props
    label: string
  state frames = 0
  state beats = 0
  state frameTime = 0
  state beatTime = 0
  action spin
    frames = frames + 1
    frameTime = performanceNow()
  action beat
    beats = beats + 1
    beatTime = performanceNow()
  task f mount
    every(frame, spin)
  task b mount
    every(100, beat)
  view
    text `${label} ${frames} ${beats} ${frameTime} ${beatTime}`
"#;
    let script = r#"
const a = () => walk(root).find(t => t.startsWith('a '));
const out = [];
frame(10); advance(100); out.push(a());
advance(150); detach(); advance(500); frame(510); out.push(a());
console.log(JSON.stringify(out));
"#;
    let [shared, inline] = shared_and_inline_traces(def, script);
    assert_eq!(shared, inline, "shared and inline differ");
    assert_eq!(inline, r#"["a 1 1 10 100","a 1 1 10 100"]"#);
}

/// A shared def's `every` and `after` tasks fire per instance on the web as CoreEngine fires them
/// (`shared_def_timers_keep_each_instance_on_its_own_clock`): each instance's timer
/// arms when its own state turns its gate on, on its own beat.
#[test]
fn shared_def_timers_fire_per_instance_on_the_web() {
    let app_json = r#"{"name":"beats","id":"com.example.beats","app":{"id":"com.example.beats","name":"beats"}}"#;
    let src = r##"component App
  view
    column
      Blink(label="a")
      Blink(label="b")

component Blink
  props
    label: string
  state n = 0
  state running = false
  state done = false
  action start
    running = true
  action tick
    n = n + 1
  action land
    done = true
  task beat when running
    every(100, tick)
  task once when running
    after(250, land)
  view
    button appearance="none" press=start
      text `${label} ${n} ${done}`
"##;
    let js = extract_scripts(&component_page(app_json, src));
    assert!(js.contains("function _c0("), "expected Blink compiled once");
    super::component_dom::run(
        &js,
        r#"
advance(30); buttons(root)[0].onclick(ev());
advance(160); buttons(root)[1].onclick(ev());
advance(450);
const t = walk(root);
if (JSON.stringify(t) !== JSON.stringify(['a 4 true', 'b 2 true'])) throw new Error('at 450 ms: ' + JSON.stringify(t));
advance(300);
const early = walk(root);
if (JSON.stringify(early) !== JSON.stringify(['a 4 true', 'b 2 true'])) throw new Error('clock went back: ' + JSON.stringify(early));
"#,
    );
}

#[test]
fn a_framed_local_action_runs_its_action_prop_in_the_same_turn() {
    let app_json = r#"{"name":"calls","id":"com.example.calls","app":{"id":"com.example.calls","name":"calls"}}"#;
    let src = r##"component App
  state total = 0
  action add(k: number)
    total = total + k
  view
    column
      text `total:${total}`
      Stepper(label="a", step=add)
      Stepper(label="b", step=add)

component Stepper
  props
    label: string
    step: action(number)
  state taps = 0
  state seen = ""
  action tap
    let next = taps + 1
    taps = next
    step(next)
    seen = `${label}${next}`
  view
    button appearance="none" press=tap
      text `${label} ${taps} ${seen}`
"##;
    let js = extract_scripts(&component_page(app_json, src));
    assert!(
        js.contains("function _c0("),
        "expected Stepper compiled once"
    );
    super::component_dom::run(
        &js,
        r#"
buttons(root)[1].onclick(ev());
buttons(root)[1].onclick(ev());
const t = walk(root);
if (JSON.stringify(t) !== JSON.stringify(['total:3', 'a 0 ', 'b 2 b2'])) {
  throw new Error('after two taps on b: ' + JSON.stringify(t));
}
"#,
    );
}

// A shared body's own role and a `focus` on its own element must reach each use's DOM.
#[test]
fn a_shared_body_keeps_its_role_and_focuses_its_own_element() {
    let app_json = r#"{"name":"field","id":"com.example.field","app":{"id":"com.example.field","name":"field"}}"#;
    let src = r##"component App
  view
    column
      Field(id="a")
      Field(id="b")

component Field
  props
    id: string
  action go
    focus(id)
  view
    row role="region" aria-label=id
      input id=id aria-label=id
      button appearance="none" press=go
        text id
"##;
    let html = component_page(app_json, src);
    assert_eq!(html.matches(r#"role="region""#).count(), 2);
    let js = extract_scripts(&html);
    assert_eq!(js.matches("function _c0(").count(), 1);
    assert!(js.contains("focusById,$p[0]"), "{js}");

    let timed = src
        .replace(
            "  action go",
            "  state ready = true\n  task once when ready\n    after(50, go)\n  action go",
        )
        .replace(
            "      button appearance=\"none\" press=go\n        text id",
            "",
        );
    let js = extract_scripts(&component_page(app_json, &timed));
    assert!(js.contains("clockTask(") && js.contains("function focusById("));

    let literal = src.replace("focus(id)", r#"focus("a")"#);
    let js = extract_scripts(&component_page(app_json, &literal));
    assert_eq!(js.matches("function _c0(").count(), 1);
    let repeated = literal.replace(r#"id="b""#, r#"id="a""#);
    for source in [&repeated, &literal.replace("id=id", r#"id="a""#)] {
        let (_, result) = build_app(app_json, source, false);
        assert_ne!(result.exit_code, 0);
        assert!(
            result
                .findings
                .iter()
                .any(|d| d.message.contains(r#"focus target "a" is ambiguous"#)),
            "{result:?}"
        );
    }
}

#[test]
fn a_no_op_caller_action_passed_as_an_action_prop_does_nothing() {
    let app_json =
        r#"{"name":"noop","id":"com.example.noop","app":{"id":"com.example.noop","name":"noop"}}"#;
    let src = r##"component App
  action ignore(i: number)
    let n = i
  view
    column
      Stepper(label="a", step=ignore)
      Stepper(label="b", step=ignore)

component Stepper
  props
    label: string
    step: action(number)
  state taps = 0
  action tap
    let next = taps + 1
    taps = next
    step(next)
  view
    button appearance="none" press=tap
      text `${label} ${taps}`
"##;
    let js = extract_scripts(&component_page(app_json, src));
    assert_eq!(js.matches("function _c0(").count(), 1);
    super::component_dom::run(
        &js,
        r#"
buttons(root)[1].onclick(ev());
const t = walk(root);
if (JSON.stringify(t) !== JSON.stringify(['a 0', 'b 1'])) {
  throw new Error('after a tap on b: ' + JSON.stringify(t));
}
"#,
    );
}

#[test]
fn a_refused_action_prop_points_at_the_callers_action() {
    let app_json = r#"{"name":"spans","id":"com.example.spans","app":{"id":"com.example.spans","name":"spans"}}"#;
    let src = r#"routes nav
  tab home "/"

component App
  state total = 0
  action add(k: number)
    total = total + sharedFiles(top(nav), "a").pending
  action subtract(k: number)
    total = total - sharedFiles(top(nav), "a").pending
  action reset(base: number, k: number)
    total = base + k
  view
    column
      text `total:${total}`
      Stepper(up=add, down=reset(sharedFiles(top(nav), "a").pending))
      Stepper(up=reset(0), down=subtract)

component Stepper
  props
    up: action(number)
    down: action(number)
  view
    row
      button "Up" press=up(1)
      button "Down" press=down(1)
"#;
    let (_dir, env) = build_app(app_json, src, false);
    let expected = [
        ("use_action:0:0", 6, 3),
        ("use_action:0:1:c0", 15, 7),
        ("use_action:1:1", 8, 3),
    ];
    assert_eq!(env.findings.len(), expected.len(), "{:?}", env.findings);
    for (d, (site, line, column)) in env.findings.iter().zip(expected) {
        assert_eq!(d.actual.as_deref(), Some(site), "{d:?}");
        assert!(d.message.contains("SharedFiles"), "{d:?}");
        let range = d
            .range
            .as_ref()
            .unwrap_or_else(|| panic!("no range: {d:?}"));
        assert!(range.file.ends_with("app.contract"), "{d:?}");
        assert_eq!((range.line, range.column), (line, column), "{d:?}");
    }
}

/// Slice B framed components on web (`LLP 1243.002` D3):
/// 1. Stateful sibling components with local state, local actions, typed curried
///    `action(string)` props, and nested DAG child defs compile once into top-level
///    ES factories (`_cN(k,$p,$f)`), parse cleanly, and pass chunk hoisting ratchets.
/// 2. Curve D depth-12 binary-branch `slot` wrappers (2^12 = 4,096 virtual leaf sites)
///    emit 12 linear top-level factories (`_c0`..`_c11`) with JS < 25 KB and 0 nested
///    closures >= 4,096 B (vs. exponential blowup under inlining).
/// 3. `apps/shop` admits `ProductCard`, `MiniCard`, `ErrorState`, `Price`, and
///    `Skeleton` as compiled-once factories with compact cold `/` bytes.
#[test]
fn slice_b_framed_components_and_curve_d_emit_linear_web_factories() {
    let app_json = r#"{"name":"slice-b","id":"com.example.sliceb","app":{"id":"com.example.sliceb","name":"slice-b"}}"#;

    // 1. Stateful component + curried action(string) prop + nested child component
    let framed_src = r##"component App
  state picked = "none"
  action pick(tag: string, id: string)
    picked = `${tag}:${id}`
  view
    column
      text `picked:${picked}`
      ItemCard(id="a", title="Alpha", onPick=pick("first"))
      ItemCard(id="b", title="Beta", onPick=pick("second"))

component Tag
  props
    label: string
  view
    text label

component ItemCard
  props
    id: string
    title: string
    onPick: action(string)
  state expanded = false
  action toggle
    expanded = !expanded
  view
    column
      Tag(label=title)
      button "Toggle" press=toggle
      if expanded
        text `open:${id}`
      button "Pick" press=onPick(id)
"##;
    let html = component_page(app_json, framed_src);
    let js = extract_scripts(&html);
    assert!(
        js.contains("function _c0(") && js.contains("function _c1("),
        "expected both Tag and ItemCard factories (_c0, _c1) in emitted JS"
    );
    assert!(
        js.contains("routeLocal(") && js.contains("routeWrite("),
        "expected per-instance local state runtime for framed ItemCard"
    );
    assert!(
        js.contains("$f[0]("),
        "expected framed action-prop dispatch ($f[0]) in ItemCard factory"
    );
    let spans = collect_function_spans(&js);
    check_chunk_ratchets(js.len(), &spans)
        .expect("Slice B framed component chunk must pass hoisting ratchets");

    super::component_dom::run(
        &js,
        r#"
const t0 = walk(root);
if (JSON.stringify(t0) !== JSON.stringify(['picked:none', 'Alpha', 'Toggle', 'Pick', 'Beta', 'Toggle', 'Pick'])) {
  throw new Error('boot mismatch: ' + JSON.stringify(t0));
}
// Click first ItemCard Toggle (only card "a" opens; sibling "b" stays closed!)
buttons(root)[0].onclick(ev());
const t1 = walk(root);
if (JSON.stringify(t1) !== JSON.stringify(['picked:none', 'Alpha', 'Toggle', 'open:a', 'Pick', 'Beta', 'Toggle', 'Pick'])) {
  throw new Error('after toggle a mismatch: ' + JSON.stringify(t1));
}
// Click second ItemCard Pick (curried action prop pick("second")("b") -> "second:b")
buttons(root)[3].onclick(ev());
const t2 = walk(root);
if (JSON.stringify(t2) !== JSON.stringify(['picked:second:b', 'Alpha', 'Toggle', 'open:a', 'Pick', 'Beta', 'Toggle', 'Pick'])) {
  throw new Error('after pick b mismatch: ' + JSON.stringify(t2));
}
"#,
    );

    // 2. Curve D: depth-12 binary-branch slot wrappers (2^12 = 4,096 virtual leaf sites)
    let html_d = component_page(app_json, &curve_d_slot_wrapper_app(12));
    let js_d = extract_scripts(&html_d);
    let d_factories = (0..12)
        .filter(|i| js_d.contains(&format!("function _c{i}(")))
        .count();
    eprintln!(
        "Curve D depth-12 web: factories={d_factories}/12, js={} B, html={} B",
        js_d.len(),
        html_d.len()
    );
    assert_eq!(
        d_factories, 12,
        "expected all 12 Curve D slot-wrapper levels compiled once as _c0.._c11"
    );
    assert!(
        js_d.len() < 25 * 1024,
        "Curve D depth-12 web JS must stay < 25 KB (linear in depth, not 2^12), got {} B",
        js_d.len()
    );
    let spans_d = collect_function_spans(&js_d);
    check_chunk_ratchets(js_d.len(), &spans_d)
        .expect("Curve D depth-12 chunk must satisfy hoisting ratchets");

    // 3. Real app (`apps/shop`): verify Slice B admits ErrorState (5 framed action-prop uses),
    //    ProductCard (2 framed action-prop uses + nested Price$a11y), alongside BackIcon,
    //    Price$a11y, Skeleton, and Spinner (6 defs, 29 uses; `Icon` stays inline
    //    because its `stroke` prop is in its drawings).
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).parent().unwrap();
    let (shop_plan, _) =
        contract::compile_path_mapped_with_omissions(&root.join("apps/shop/app.contract"), false)
            .unwrap();
    let def_names: Vec<&str> = shop_plan
        .component_defs
        .iter()
        .map(|d| shop_plan.str(d.name))
        .collect();
    eprintln!(
        "apps/shop Slice B plan: component_defs={def_names:?}, component_uses={}, def_frames={}, use_frames={}, use_actions={}",
        shop_plan.component_uses.len(),
        shop_plan.component_def_frames.len(),
        shop_plan.component_use_frames.len(),
        shop_plan.component_use_actions.len(),
    );
    for expected in [
        "BackIcon",
        "ErrorState",
        "Price$a11y",
        "ProductCard",
        "Skeleton",
        "Spinner",
    ] {
        assert!(
            def_names.contains(&expected),
            "expected apps/shop to compile `{expected}` under Slice B, got {def_names:?}"
        );
    }
    assert!(
        shop_plan.component_def_frames.len() >= 2 && shop_plan.component_use_actions.len() >= 7,
        "expected apps/shop ErrorState + ProductCard framed action props to compile into component_def_frames/component_use_actions, got defs={} actions={}",
        shop_plan.component_def_frames.len(),
        shop_plan.component_use_actions.len(),
    );
}

/// The page clock cannot find the timers of a kept slot.
#[test]
fn a_page_keeps_the_state_of_its_timed_component_apart_from_the_instance() {
    let timed = |page: &str, root: &str| {
        let source = format!(
            r#"routes nav:
  home "/" Home
component App:
  view:
    main navigationKey=`${{top(nav).id}}`:
      outlet{root}
component Home:
  view:
    column:
      text "Home"{page}
component Clock:
  state beats = 0
  action beat:
    beats = beats + 1
  task clock mount:
    every(1000, beat)
  view:
    text `${{beats}}`
"#
        );
        let compiled = contract::compile(&source).unwrap();
        let plan = crate::plan::Plan::new(&compiled);
        let def = plan.component_def_timers[0].def;
        let slots = plan.local_slots(plan.component_def(def).arm);
        super::kept_apart(&plan, slots[0].0).unwrap()
    };
    assert!(timed("\n      Clock()", ""));
    let rows = "\n      for id in [1, 2] key=id:\n        column:\n          Clock()";
    assert!(!timed("", rows));
}

use super::*;

#[path = "list_steps_tests.rs"]
mod list_steps;

fn prelude(plan: &Plan) -> String {
    let definitions = plan
        .facts
        .derive_functions
        .borrow()
        .values()
        .cloned()
        .collect::<String>();
    // A development page's derives count their list steps.
    let helpers = plan.facts.expr_helpers.get();
    let helpers = helpers
        .definitions(plan, plan.facts.development, true)
        .unwrap();
    format!(
        "{}{}{}{helpers}{definitions}",
        crate::bindings::EQUALITY,
        equality(),
        include_str!("finite.js")
    )
}

fn execute(script: &str) -> bool {
    crate::tests::bun::run(script).status.success()
}

fn run(source: &str, seed: bool) -> bool {
    let plain = runtime(false, false, false);
    let compiled = contract::compile(source).unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.development = true;
    plan.facts.derive_cache.set(true);
    let call = call(&plan, 1, &Scope::default()).unwrap();
    let prelude = prelude(&plan);
    let runtime = if seed {
        assert_eq!(plain.matches("if(old&&").count(), 1);
        plain.replace("if(old&&", "if(false&&old&&")
    } else {
        plain
    };
    let script=format!("{prelude}const $work={{derives:{{}}}};let s0=0;{runtime}{call};{call};s0=2;{call};if($work.derives[0]!==2||$work.derives[1]!==1)process.exit(1);");
    execute(&script)
}
#[test]
#[ignore = "hourly: derives pull once and equal values cut off their readers"]
fn derives_pull_once_and_equal_values_cut_off_their_readers() {
    let source="component App\n  state n = 0\n  derive parity = n % 2\n  derive label = `${parity}`\n  action change\n    n = n + 2\n  view\n    text label\n";
    assert!(run(source, false));
    assert!(
        !run(source, true),
        "seeded repeated derive work must fail the same count check"
    );
}
#[test]
#[ignore = "hourly: conditional dependencies do not pull an unread trap"]
fn conditional_dependencies_do_not_pull_an_unread_trap() {
    let plain = runtime(false, false, false);
    let source="component App\n  state show = false\n  state zero = 0\n  derive unused = zero\n  derive value = show ? 1 / zero : 1\n  view\n    text `${value}`\n";
    let compiled = contract::compile(source).unwrap();
    let mut engine =
        exact_core_engine::CoreEngine::new(compiled.clone(), 1, crate::tests::host()).unwrap();
    assert!(
        exact_engine_api::Engine::open(&mut engine, "/").is_ok(),
        "CoreEngine decides when an unread derive traps"
    );
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let expr = call(&plan, 1, &Scope::default()).unwrap();
    let prelude = prelude(&plan);
    let script=format!("{prelude}let s0=false,s1=0;{plain}if({expr}!==1)process.exit(1);s0=true;let trapped=false;try{{{expr}}}catch{{trapped=true}}if(!trapped)process.exit(1);");
    assert!(execute(&script));
}
#[test]
fn unread_root_refusals_keep_the_copied_runners_turn_boundary() {
    let plain = runtime(false, false, false);
    let source="component App\n  state zero = 1\n  derive bad = 1 / zero\n  action change\n    zero = 0\n  view\n    button press=change\n      text \"safe\"\n";
    let compiled = contract::compile(source).unwrap();
    let mut engine =
        exact_core_engine::CoreEngine::new(compiled.clone(), 1, crate::tests::host()).unwrap();
    exact_engine_api::Engine::open(&mut engine, "/").unwrap();
    assert!(engine.act_by_name("change", &[]).is_err());
    assert_eq!(engine.slot_by_name("zero").unwrap().as_number(), Some(1.));
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let (_, checks, _) = validation(&plan).unwrap();
    let prelude = prelude(&plan);
    for (seed, check) in [(false, checks.as_str()), (true, "")] {
        let script=format!("{prelude}let s0=1;{plain}{checks}s0=0;let trapped=false;try{{{check}}}catch{{trapped=true;s0=1}}if(!trapped||s0!==1)process.exit(1);");
        assert_eq!(execute(&script), !seed);
    }
}

#[test]
#[ignore = "hourly: cache leaves distinguish signed zero and retain nan"]
fn cache_leaves_distinguish_signed_zero_and_retain_nan() {
    let plain = runtime(false, false, false);
    let accepts = |comparison: &str| {
        let script = format!("{comparison}{plain}if(cacheEqual(-0,0)||cacheEqual([-0],[0])||cacheEqual([[-0]],[[0]])||!cacheEqual(NaN,NaN))process.exit(1);let calls=0;derived(0,'',[NaN],()=>{{calls++;return NaN}});derived(0,'',[NaN],()=>{{calls++;return NaN}});if(calls!==1)process.exit(2);");
        execute(&script)
    };
    assert!(accepts(crate::bindings::EQUALITY));
    assert!(!accepts(
        &crate::bindings::EQUALITY.replace("Object.is(a,b)", "(a===b)")
    ));
}

#[test]
fn a_replacement_list_is_compared_by_content_only_once() {
    let plain = runtime(false, false, false);
    let equality = crate::bindings::EQUALITY;
    assert!(execute(&format!(
        r#"{equality}{plain}
let reads=0, calls=0;
const read=list=>derived(0,'',[list],()=>{{calls++;return list}});
const first=read([1]), copy=[1];
Object.defineProperty(copy,0,{{get(){{reads++;return 1;}}}});
if(read(copy)!==first||read(copy)!==first||reads!==1||calls!==1)process.exit(1);
if(read([2])[0]!==2||calls!==2)process.exit(2);"#
    )));
}

#[test]
fn a_refused_dependency_leaves_its_caller_uncached() {
    let compiled = contract::compile(
        r#"component App:
  derive clock = performanceNow()
  derive seconds = clock / 1000
  view:
    text seconds.toString()
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    for _ in 0..2 {
        assert_eq!(
            call(&plan, 1, &Scope::default()).unwrap_err(),
            "resource standard function:PerformanceNow"
        );
    }
}

#[test]
fn a_cached_derive_reads_a_visit_draft_once() {
    let source = include_str!("../tests/fixtures/reply-visits.contract")
        .replace("action edit", "derive echo = draft + draft\n  action edit")
        .replace("value=draft", "value=echo");
    let compiled = contract::compile(&source).unwrap();
    let plan = Plan::new(&compiled);
    define(&plan, 0).unwrap();
    assert_eq!(prelude(&plan).matches("routeLocal(").count(), 1);
}

#[test]
fn forwarding_a_derived_row_field_reads_its_draft_once() {
    let source = include_str!("../tests/fixtures/reply-visits.contract")
        .replace(
            "action edit",
            "derive row = Detail(labels=[draft])\n  derive echo = row.labels\n  action edit",
        )
        .replace("value=draft", "value=(echo.at(0) ?? \"\")");
    let compiled = contract::compile(&source).unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    define(&plan, 1).unwrap();
    assert_eq!(prelude(&plan).matches("routeLocal(").count(), 1);
}

#[test]
fn only_arguments_independent_of_the_row_share_a_cache_entry() {
    let compiled = contract::compile(
        r#"component App:
  state prefix = "new"
  action change:
    prefix = "used"
  view:
    column:
      button("Change", press=change)
      for item in ["a", "b"] key=item:
        Entry(title=(prefix=="new" ? "n" : "u"), code=(item=="a" ? "1" : "2"))
component Entry(title: string, code: string):
  view:
    Label(title=title, code=code)
component Label(title: string, code: string):
  view:
    text `${title} ${code}`
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    let scope = Scope::at_arm(&plan, plan.derives[2].owner.unwrap());
    let title = call(&plan, 1, &scope).unwrap();
    let code = call(&plan, 3, &scope).unwrap();
    let script = format!(
        r#"{}{}
let s0="new";
function read(k){{const items=[k];return {title}+{code};}}
if(read('a')!=='n1'||read('b')!=='n2')throw Error('initial');
s0='used';
if(read('b')!=='u2'||read('a')!=='u1')throw Error('changed');
if(deriveCache.size!==6)throw Error('expected two codes and one title per component');
"#,
        runtime(false, false, false),
        prelude(&plan),
    );
    crate::tests::run_js(&script);
}

#[test]
fn an_instance_slot_needs_the_row_key_but_no_frame_arrays() {
    let compiled = contract::compile(
        r#"component App:
  view:
    column:
      for row, i in [1, 2] key=row:
        Entry(seed=row + i)
component Entry(seed: number):
  state saved = seed
  derive doubled = saved + saved
  view:
    text doubled.toString()
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    let id = plan
        .derives
        .iter()
        .position(|d| plan.str(d.name).starts_with("doubled"))
        .unwrap();
    let scope = Scope::at_arm(&plan, plan.derives[id].owner.unwrap());
    let value = call(&plan, id as u32, &scope).unwrap();
    crate::tests::run_js(&format!(
        r#"{}{}
const slots={{a:{{value:1}},b:{{value:2}}}};
function routeLocal(_,k){{return slots[k]}}
function read(k){{return {value}}}
if(read('a')!==2 || read('b')!==4) throw Error('wrong instance');
slots.a.value=3;
if(read('a')!==6 || read('b')!==4 || deriveCache.size!==2) throw Error('stale slot');"#,
        runtime(false, false, false),
        prelude(&plan),
    ));
}

#[test]
fn moving_a_row_preserves_its_field_and_forwarded_argument() {
    let plain = runtime(false, false, false);
    let source = "type Row = {\n  id: number,\n  label: string,\n}\ncomponent App:\n  state rows = [Row(id=1, label=\"one\"), Row(id=2, label=\"two\")]\n  view:\n    column:\n      for row in rows key=row.id:\n        Label(value=row.label)\ncomponent Label(value: string):\n  view:\n    Caption(label=value)\ncomponent Caption(label: string):\n  derive caption = label + \"!\"\n  view:\n    text caption\n";
    let compiled = contract::compile(source).unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.development = true;
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    plan.facts.indexed.set(true).unwrap();
    let mut scope = Scope::at_arm(&plan, plan.derives[2].owner.unwrap());
    scope.turns = true;
    let expr = call(&plan, 2, &scope).unwrap();
    let script = format!(
        r#"{}{plain}
const $work={{derives:{{}}}};
function read(k,label,index){{const items=[[1,label],index];return {expr};}}
if([read('x','A',0),read('x','A',1),read('x','B',1),read('y','B',1)].join('')!=='A!A!B!B!')process.exit(1);
if([0,1,2].some(id=>$work.derives[id]!==3))process.exit(1);
"#,
        prelude(&plan)
    );
    assert!(execute(&script));
}

#[test]
#[ignore = "hourly: field paths and conservative reads keep their outcomes"]
fn field_paths_and_conservative_reads_keep_their_outcomes() {
    let plain = runtime(false, false, false);
    let prefix = "type Inner = {\n  value: number,\n}\ntype Box = {\n  inner: Inner,\n  other: number,\n  items: number[],\n  show: bool,\n}\ncomponent App:\n  state box = Box(inner=Inner(value=1), other=9, items=[3, 4], show=true)\n  state selected = true\n  state index = 0\n";
    for (body, expected, calls) in [
        ("box.inner.value", vec![1, 1, 2], 2),
        ("[1, 2].filter(n => box.show).length", vec![2, 0, 0], 2),
        ("box.items.length", vec![2, 2, 3], 2),
        ("box.items.isEmpty() ? 1 : 0", vec![0, 0, 0], 2),
        (
            "match first(box.items) { case some(n) => n, case none => 0 }",
            vec![3, 3, 7],
            2,
        ),
        ("selected ? box.inner.value : box.other", vec![1, 1, 2], 3),
        (
            "match box.items.at(index) { case some(n) => n, case none => 0 }",
            vec![3, 3, 7],
            3,
        ),
        (
            "(match box.items.at(index) { case some(n) => n, case none => 0 }) + box.inner.value",
            vec![4, 4, 9],
            3,
        ),
    ] {
        let compiled = contract::compile(&format!(
            "{prefix}  derive value = {body}\n  view\n    text `${{value}}`\n"
        ))
        .unwrap();
        let mut plan = Plan::new(&compiled);
        plan.facts.development = true;
        plan.facts.derive_cache.set(true);
        let expr = call(&plan, 0, &Scope::default()).unwrap();
        let prelude = prelude(&plan);
        let initial = slots(&plan)
            .iter()
            .enumerate()
            .map(|(at, id)| {
                format!(
                    "let s{at}={};",
                    ["[[1],9,[3,4],true]", "true", "0"][*id as usize]
                )
            })
            .collect::<String>();
        let script = format!("{prelude}{initial}const $work={{derives:{{}}}};{plain}const values=[{expr}];s0=[[1],10,[3,5],false];values.push({expr});s0=[[2],10,[7,4,1],false];values.push({expr});if(JSON.stringify(values)!=={:?}||$work.derives[0]!=={calls})process.exit(1);", serde_json::to_string(&expected).unwrap());
        assert!(execute(&script), "{body}: {script}");
        if body == "box.inner.value" {
            let seed = script.replace("[s0?.[0]?.[0]]", "[]");
            assert_ne!(script, seed);
            assert!(!execute(&seed));
        }
    }
}

#[test]
fn literal_membership_only_depends_on_the_selection() {
    let compiled = contract::compile(
        r#"component App:
  state choice = 1
  derive sizes = [1, 2, 4, 8]
  derive offered = sizes.includes(choice)
  action choose:
    choice = 3
  view:
    button press=choose:
      text (offered ? "Yes" : "No")
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let inputs = inputs(&plan, plan.derives[1].body, &Scope::default()).unwrap();
    assert_eq!(inputs, ["s0"]);
}

#[test]
fn page_dependencies_and_lengths_leave_the_prefix_lazy() {
    let compiled = contract::compile(
        r#"type Page = { items: string[3], token: string? }
component App:
  resource feed = read(cursor) pages cursor: string next page => page.token limit 3 as shape Page
  derive rows = feed.map(page => page.items).flat()
  derive count = feed.length + rows.length
  view:
    text count.toString()
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let scope = Scope::default();
    let code = plan.derives[1].body;
    let deps = inputs(&plan, code, &scope).unwrap();
    let body = crate::expr::lower(&plan, code, &scope).unwrap();
    let script = format!(
        r#"
const row={{version:{{}},get value(){{throw Error('eager pages')}}}},resources=[row];
const pageView=(r,field)=>({{length:field===-1?2:5,get value(){{throw Error('eager rows')}}}});
const versions=[{}];
if(versions.length!==1||versions[0]!==row.version||({body})!==7)throw Error('page dependencies');
"#,
        deps.join(",")
    );
    crate::tests::run_js(&script);
}

#[test]
fn seeded_callback_read_is_lazy_and_local_to_one_evaluation() {
    let source = r#"component App
  state items = [0, 1, 2, 3]
  state wanted = 2
  derive picked = wanted + 0
  derive found = items.filter(x => x > 0 && x == picked)
  view
    text found.length.toString()
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let read = call(&plan, 1, &Scope::default()).unwrap();
    let functions = plan.facts.derive_functions.borrow();
    let body = &functions[&1];
    let check = r#"
function verify(items, wanted, expected, n) {
    s0=items;
    s1=wanted;
    visits=0;
    const values=read();
    if (values.join()!==expected) throw Error('value');
    if (visits!==n) throw Error('reads '+visits+' instead of '+n);
}
verify([],2,'',0);
verify([0,0],3,'',0);
verify([0,1,2,3],2,'2',1);
verify([0,1,2,3],1,'1',1);
verify([0,1,2,3],1,'1',0);
"#;
    let plain = runtime(false, false, false);
    let runtime = format!(
        "{}{}{}{plain}let s0,s1,visits;function d0(){{visits++;return s1;}}const read=()=>{read};",
        crate::bindings::EQUALITY,
        equality(),
        include_str!("finite.js")
    );
    for (fault, code) in [
        ("", body.to_owned()),
        ("reads 3", body.replace("($d0??=d0(''))", "d0('')")),
        ("reads 1", body.replace("let $d0;", "let $d0=d0('');")),
        ("value", format!("let $d0;{}", body.replace("let $d0;", ""))),
    ] {
        let script = format!("{runtime}{code}{check}");
        let output = crate::tests::bun::run(&script);
        let error = String::from_utf8_lossy(&output.stderr);
        assert_eq!(output.status.success(), fault.is_empty(), "{body}\n{error}");
        assert!(error.contains(fault), "{fault}: {error}");
    }
}

#[test]
fn a_filter_reads_its_rows_threshold_once_when_needed() {
    let compiled = contract::compile(
        r#"component App:
  state readings = [0, 1, 2, 3]
  state offset = 0
  view:
    column:
      for bin in [1, 2] key=bin:
        let threshold = bin + offset
        let found = readings.filter(x => x > 0 && x >= threshold)
        text found.length.toString()
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    let scope = Scope::at_arm(&plan, plan.derives[1].owner);
    let read = call(&plan, 1, &scope).unwrap();
    crate::tests::run_js(&format!(
        r#"{}{}
let s0 = [0, 0], s1 = 0, calls = 0;
const threshold = d0;
d0 = (...args) => {{ calls++; return threshold(...args) }};
function check(k, bin, expected, count) {{
    const items = [bin];
    calls = 0;
    if ({read}.join() !== expected || calls !== count) throw Error('reads ' + calls);
}}
check('a', 1, '', 0);
s0 = [0, 1, 2, 3];
check('a', 1, '1,2,3', 1);
check('a', 1, '1,2,3', 0);
check('b', 2, '2,3', 1);
s1 = 2;
check('a', 1, '3', 1);
"#,
        prelude(&plan),
        runtime(false, false, false)
    ));
}

#[test]
fn only_direct_root_traps_validate_before_the_view() {
    let plain = runtime(false, false, false);
    let source = r#"component App:
  state denom = 1
  derive ratio = 10 / denom
  derive label = ratio == 5 ? "five" : "other"
  derive caption = label == "five" ? "small" : "large"
  derive inverse = 1 / (ratio - 5)
  action halve:
    denom = 2
  view:
    column:
      button "Halve" press=halve
      text caption
"#;
    let mut compiled = contract::compile(source).unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let (_, checks, _) = validation(&plan).unwrap();
    assert_eq!(checks, "d0('');d3('');");
    assert_eq!(route_validators(&plan), [0, 3]);
    let script = format!(
        r#"{}{plain}
let s0=1;
{checks}
s0=2;
try {{
    {checks}
    throw Error("accepted division by zero");
}} catch (error) {{
    if (!error.message.includes("inverse")) throw error;
}}"#,
        prelude(&plan)
    );
    assert!(execute(&script));

    // If ratio runs at its use, label becomes the first settled reader.
    compiled.derives[0].unsettled = true;
    assert_eq!(route_validators(&Plan::new(&compiled)), [1, 3]);
}

#[test]
fn range_validation_indexes_only_the_root_that_builds_the_range() {
    let compiled = contract::compile(
        r#"component App:
  state count = 1
  derive rows = range(count)
  derive empty = rows.length == 0
  action edit:
    count = -1
  view:
    button (empty ? "Empty" : "Edit") press=edit
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let (lookup, checks, _) = validation(&plan).unwrap();
    assert_eq!(checks, "validateRanges();");
    assert!(lookup.contains(":d0"), "{lookup}");
    assert!(!lookup.contains(":d1"), "{lookup}");
}

#[test]
fn numeric_fields_and_list_items_still_check_their_own_finiteness() {
    let compiled = contract::compile(
        r#"type Quote = { price: number }
component App:
  state denom = 1
  derive quote = Quote(price=10 / denom)
  derive price = quote.price
  derive prices = [10 / denom]
  derive firstPrice = first(prices)
  derive lastPrice = prices.at(-1)
  derive count = prices.length
  action zero:
    denom = 0
  view:
    button "Zero" press=zero
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    assert!(validates(&plan, 1));
    assert!(validates(&plan, 3));
    assert!(validates(&plan, 4));
    assert!(!validates(&plan, 5));

    // Without a cache, the field and length reads inline the record and list.
    for (reader, name) in [(1, "quote"), (5, "prices")] {
        let body = crate::expr::expr(&plan, plan.derives[reader].body).unwrap();
        assert!(execute(&format!(
            r#"{}{}
let s0=0;
try {{ {body}; throw Error("accepted"); }}
catch(error) {{ if(!error.message.includes('NonFiniteValue') || !error.message.includes('{name}')) throw error; }}"#,
            prelude(&plan),
            crate::expr::Helper::FiniteParts.source(),
        )));
    }
}

#[test]
fn seeded_release_forwarders_keep_independent_refusals() {
    let plain = runtime(false, false, false);
    let mut compiled = contract::compile(
        r#"component App:
  state n = 1
  derive ratio = 10 / n
  derive firstRead = ratio
  derive secondRead = firstRead
  derive inverse = 1 / (secondRead - 5)
  derive directly = n
  action advance:
    n = n + 1
  view:
    button `${secondRead}` press=advance
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    let (_, checks, _) = validation(&plan).unwrap();
    assert_eq!(checks, "d0('');d3('');");
    assert_eq!(call(&plan, 4, &Scope::default()).unwrap(), "s0");
    assert_eq!(call(&plan, 2, &Scope::default()).unwrap(), "d0('')");
    assert!(!prelude(&plan).contains("function d1("));
    assert!(execute(&format!(
        r#"{}{plain}
let s0=1;
{checks}
for(const [n,name] of [[0,"ratio"],[2,"inverse"]]){{
    s0=n;
    try {{ {checks} throw Error("accepted"); }}
    catch(error) {{ if(!error.message.includes(name)) throw error; }}
}}"#,
        prelude(&plan)
    )));
    compiled.derives[0].unsettled = true;
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    assert_eq!(call(&plan, 1, &Scope::default()).unwrap(), "d1('')");
}

#[test]
fn a_nested_row_reads_its_negated_flag_once() {
    let compiled = contract::compile(
        r#"component App:
  view:
    column:
      for flag in [true, false] key=flag:
        let enabled = flag
        for n in [1, 2] key=n:
          let muted = !enabled
          text (muted ? "off" : "on")
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    let read = call(&plan, 1, &Scope::at_arm(&plan, plan.derives[1].owner)).unwrap();
    crate::tests::run_js(&format!(
        r#"{}{}
const source = d0;
let reads = 0;
d0 = (...args) => {{ reads++; return source(...args) }};
function check(n, flag) {{
    const k = "row", items = [n, flag];
    if ({read} !== !flag) throw Error("stale flag");
}}
check(1, true);
check(2, true);
check(2, false);
if (reads !== 3) throw Error("source reads " + reads);
"#,
        prelude(&plan),
        runtime(false, false, false)
    ));
}

#[test]
fn a_row_predicate_reads_current_fields_without_comparing_the_list() {
    let compiled = contract::compile(
        r#"type Product = { id: number, count: number, hidden: bool, label: string, code: string }
component App:
  state products = [Product(id=1, count=2, hidden=false, label="Apple", code="P")]
  view:
    column:
      for p in products key=p.id:
        let available = !p.hidden && p.count > 0
        let first = p.label < p.code
        text (available ? "Available" : "Sold out")
        text (first ? p.label : p.code)
"#,
    )
    .unwrap();
    for development in [false, true] {
        let mut plan = Plan::new(&compiled);
        plan.facts.development = development;
        plan.facts.joined.set(true).unwrap();
        plan.facts.derive_cache.set(true);
        define(&plan, 0).unwrap();
        define(&plan, 1).unwrap();
        let script = format!(
            r#"{}{}
const $work={{derives:{{}}}};
const item=(count,hidden)=>[[1,count,hidden,"Apple","P"]];
const read=(count,hidden)=>d0('p',item(count,hidden));
if(!read(1,false)||read(0,false)||read(1,true)) process.exit(1);
if(deriveCache.size!=={expected}) process.exit(2);
if(!d1('p',item(1,false))||deriveCache.size!=={expected}+1) process.exit(3);
"#,
            prelude(&plan),
            runtime(false, false, false),
            expected = usize::from(development),
        );
        assert!(execute(&script), "{script}");
    }
}

#[test]
fn nested_readers_compare_the_fields_they_display() {
    let compiled = contract::compile(
        r#"type Product = { name: string, stock: number }
component App:
  state products = [Product(name="Ball", stock=1)]
  view:
    column:
      for item, i in products key=item.name:
        if item.stock > 0:
          match first(products):
            some(extra):
              Show(name=item.name + extra.name, first=i == 0)
            none:
              text "empty"
component Show(name: string, first: bool):
  derive label = first ? name : "more"
  view:
    text label
"#,
    )
    .unwrap();
    for joined in [true, false] {
        let mut plan = Plan::new(&compiled);
        plan.facts.development = true;
        plan.facts.derive_cache.set(true);
        plan.facts.joined.set(joined).unwrap();
        plan.facts.indexed.set(true).unwrap();
        define(&plan, 2).unwrap();
        let args = if joined {
            "[extra,,item,i]"
        } else {
            "item,i,extra"
        };
        let script = format!(
            r#"{}{}
const $work={{derives:{{}}}};
function read(name,stock,i){{const item=[name,stock],extra=[stock===4?"?":"!",stock];return d2('p',{args});}}
const seen=[read("A",1,0),read("A",2,0),read("B",2,0),read("B",2,1),read("B",4,0),read("B",2,0)];
if(seen.join()!=="A!,A!,B!,more,B?,B!")throw Error(seen);
if($work.derives[2]!==5)throw Error(JSON.stringify($work));
"#,
            prelude(&plan),
            runtime(false, false, false),
        );
        crate::tests::run_js(&script);
    }
}

#[test]
fn a_nested_reader_tracks_the_outer_index_across_a_condition() {
    let compiled = contract::compile(
        r#"type Rate = { unit: number, fee: number }
type Group = { id: number, rate: Rate, title: string }
component App:
  state groups = [Group(id=1, rate=Rate(unit=2, fee=0), title="Goods")]
  view:
    column:
      for group, position in groups key=group.id:
        let price = (group.rate.unit + position) / group.rate.unit + group.rate.fee
        if group.id >= 0:
          match groups.at(position):
            some(extra):
              for item, line in [1, 2] key=item:
                let amount = item > 1 ? price + extra.rate.unit : 0
                text `${line}: ${amount}`
            none:
              text "Missing"
"#,
    )
    .unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.development = true;
    plan.facts.derive_cache.set(true);
    plan.facts.joined.set(true).unwrap();
    let scope = Scope::at_arm(&plan, plan.derives[1].owner);
    let read = call(&plan, 1, &scope).unwrap();
    crate::tests::run_js(&format!(
        r#"{}{}
const $work={{derives:{{}}}};
function check(item,line,extra,group,position,expected,other=0,fee=0) {{
    const items=[item,line,[1,[extra,other],"Goods"],undefined,[1,[group,fee],String(other)],position];
    const k='row';
    if ({read} !== expected) throw Error("stale amount");
}}
check(1,0,2,0,1,0);
check(2,0,2,2,0,3);
check(2,1,2,2,0,3);
check(2,1,2,2,0,3,7);
check(2,1,2,2,1,3.5);
check(2,1,2,4,1,3.25);
check(2,1,3,4,1,4.25);
check(2,1,3,4,1,5.25,0,1);
if ($work.derives[1]!==6) throw Error("an unused input invalidated amount");
try {{
    check(2,1,3,0,1,0);
    throw Error("expected division by zero");
}} catch (error) {{
    if (!error.message.includes("NonFiniteValue")) throw error;
}}
"#,
        prelude(&plan),
        runtime(false, false, false)
    ));
}

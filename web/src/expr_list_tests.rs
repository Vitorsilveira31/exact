use super::build;

#[test]
fn seeded_mapped_range_builds_only_the_result() {
    let source = include_str!("../tests/workloads/sheet.contract");
    let page = build(source).unwrap();
    let helper = page
        .split_once("const $range=")
        .unwrap()
        .1
        .split_once("};")
        .unwrap()
        .0;
    let (_, small) = page.split_once("((p0)=>{").unwrap();
    let (load, _) = small.split_once("(p0);})(10)").unwrap();
    assert!(page.contains(&format!("((p0)=>{{{load}(p0);}})(1000)")));
    let rows = page
        .split_once(&format!("function {load}(p0){{"))
        .unwrap()
        .1
        .split_once("}function ")
        .unwrap()
        .0;
    let script = r#"
let extra = 0;
function counted(n, f) {
    if (!f) extra++;
    return $range(n, f);
}
function check(make, n) {
    extra = 0;
    const rows = make(n);
    if (rows.length !== n) throw Error('length');
    for (let r = 0; r < n; r++) {
        const [cells] = rows[r];
        if (cells.length !== 100) throw Error('columns');
        for (let c = 0; c < 100; c++) if (cells[c] !== r * 100 + c) throw Error('value');
    }
    if (extra) throw Error('intermediate ranges ' + extra);
}
function refuses(run, message) {
    try { run(); } catch (e) { if (e.message === message) return; throw e; }
    throw Error('accepted ' + message);
}
for (const n of [8, 64]) {
    refuses(() => check(size => counted(size).map(r =>
        [counted(100).map(c => r * 100 + c)]), n), 'intermediate ranges ' + (1 + n));
    check(sheet, n);
}
check(sheet, 0);
if ($range(3).join() !== '0,1,2') throw Error('plain range');
let visits = [];
function visit(v, i) {
    if (i !== v) throw Error('index');
    visits.push(i);
    if (i === 3) throw Error('stop');
}
for (const n of [-1, .5, NaN, Infinity]) refuses(() => $range(n, visit), 'RangeCount');
refuses(() => $range(8, visit), 'stop');
if (visits.join() !== '0,1,2,3') throw Error('order');
"#;
    let rows = rows.replace("$range(", "counted(");
    let limit = exact_plan::bytecode::MAX_LIST_STEPS;
    let probe = format!(
        r#"
const $rangeLimit={limit},$range={helper}}};
function sheet(p0) {{
    let s0;
    const write=(id,v)=>{{if(id!==0)throw Error('slot');s0=v;}},finite=v=>v,$finite=finite;
    {rows}
    return s0;
}}
{script}"#
    );
    crate::tests::run_js(&probe);
}

#[test]
fn seeded_mapped_range_keeps_limits_and_intervening_filters() {
    use crate::expr::{Helper, Helpers};
    let limited = Helpers::default()
        .with(Helper::Range)
        .with(Helper::RangeLimit);
    let mapped = Helpers::default().with_mapped_range();
    let probe = r#"
function check(build) {
    let visits = 0;
    try {
        build($rangeLimit + 1, () => ++visits);
    } catch (e) {
        if (e.message === 'IterationLimit' && visits === 0) return true;
        throw e;
    }
    return false;
}
if (!check($range)) throw Error('lost iteration limit');
if (check((n, f) => [f(0, 0)])) throw Error('accepted a skipped check');
if ($range(3, (v, i) => v + i).join() !== '0,2,4') throw Error('lost map');
"#;
    for helpers in [limited.union(mapped), mapped.union(limited)] {
        let source = helpers
            .definitions(&crate::plan::Plan::new(&Default::default()), false, false)
            .unwrap();
        crate::tests::run_js(&format!("{source}{probe}"));
    }
    let sheet = include_str!("../tests/workloads/sheet.contract");
    let filtered =
        build(&sheet.replace("range(size).map", "range(size).filter(x => x > 1).map")).unwrap();
    assert!(filtered.contains("$range(p0)"));
    assert!(filtered.contains(".filter("));
    assert!(!filtered.contains("$range(p0,"));
    assert!(filtered.contains(").map("));
}

#[test]
fn find_stops_at_the_first_match_only_for_an_unmetered_comparison() {
    let lower = |expr: &str, development| {
        let source = format!(
            "component Lookup:\n  state rows = [4, 2, 2]\n  derive hit = {expr}\n  view:\n    text (hit ?? -1).toString()\n"
        );
        let raw = contract::compile(&source).unwrap();
        let mut plan = crate::plan::Plan::new(&raw);
        plan.facts.development = development;
        crate::expr::expr(&plan, plan.derives[0].body).unwrap()
    };
    let find = "rows.find(x => x == 2)";
    let js = lower(find, false);
    crate::tests::run_js(&format!(
        r#"function lookup(s0) {{ return {js}; }}
        let visited = 0;
        const rows = [1, 2, 2];
        Object.defineProperty(rows, 2, {{ get() {{ visited++; return 2; }} }});
        if (lookup(rows) !== 2 || visited || lookup([1]) !== null || lookup([]) !== null)
            throw Error("first match");"#
    ));
    assert!(lower(find, true).contains("$each("));
    for other in [
        "rows.find(x => 10 / x > 1)",
        "first(rows.length == 2 ? rows : rows.filter(x => x == 2))",
    ] {
        assert!(lower(other, false).contains(".filter("));
    }
}

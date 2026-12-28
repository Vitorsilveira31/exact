//! A development page stops an evaluation at the list-step limit of the native hosts. It may
//! accept a little more than they do, and must never refuse what they accept.
use super::super::*;

/// The largest size up to `most` that `accepts`, which holds for every smaller one.
fn largest(most: usize, mut accepts: impl FnMut(usize) -> bool) -> usize {
    let (mut low, mut high) = (0, most + 1);
    while high - low > 1 {
        let middle = (low + high) / 2;
        if accepts(middle) {
            low = middle;
        } else {
            high = middle;
        }
    }
    low
}

/// The largest `size` that the native engine and a page of `source` accept. A page without
/// `cached` derives prints each in place.
fn limits(source: &str, development: bool, cached: bool) -> (usize, usize) {
    const MOST: usize = 2_000;
    let compiled = contract::compile(source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let native = largest(MOST, |size| {
        let host = crate::tests::host();
        let mut engine = exact_core_engine::CoreEngine::new(compiled.clone(), 1, host).unwrap();
        exact_engine_api::Engine::open(&mut engine, "/").unwrap();
        let size = exact_plan::Value::Number(size as f64);
        engine.act_by_name("grow", &[size]).is_ok()
    });
    let mut plan = Plan::new(&compiled);
    plan.facts.development = development;
    plan.facts.derive_cache.set(cached);
    let reads: String = (0..plan.derives.len())
        .map(|id| {
            let scope = Scope::at_arm(&plan, plan.derives[id].owner);
            call(&plan, id as u32, &scope).unwrap() + ";"
        })
        .collect();
    let functions: String = plan
        .facts
        .derive_functions
        .borrow()
        .values()
        .cloned()
        .collect();
    let helpers = plan.facts.expr_helpers.get();
    let helpers = helpers.definitions(&plan, development, true).unwrap();
    let script = format!(
        "const k='',$work={{derives:{{}}}};let s0=0;{}{}{}{helpers}{}{functions}\
        const accepts=size=>{{s0=size;try{{{reads}return true}}catch(error){{\
        if(!error.message.startsWith('IterationLimit'))throw error;return false}}}};\
        let low=0,high={MOST}+1;while(high-low>1){{const middle=(low+high)>>1;\
        if(accepts(middle))low=middle;else high=middle}}console.log(low);",
        crate::bindings::EQUALITY,
        equality(),
        include_str!("finite.js"),
        runtime(false, false, false),
    );
    let page = String::from_utf8(crate::tests::run_js(&script)).unwrap();
    (native, page.trim().parse().unwrap())
}

fn app(derives: &str, child: bool) -> String {
    // A native host refuses the turn when a component's guard fails, and only blanks a text.
    let body =
        format!("{derives}  view:\n    column:\n      if found > 3:\n        text \"many\"\n");
    let start = "component App:\n  state size = 0\n  action grow(n: number):\n    size = n\n";
    if child {
        let body = body.replace("size", "count");
        format!("{start}  view:\n    column:\n      if size > 0:\n        Desk(count=size)\ncomponent Desk(count: number):\n{body}")
    } else {
        format!("{start}{body}")
    }
}

const REPEATED: &str = "  derive whole = range(size).map(n => `${n}`).join(\" \")\n  derive found = range(size).filter(n => whole.includes(`${n}`)).length\n";

#[test]
fn a_development_page_stops_close_to_the_native_limit_and_never_below_it() {
    for (name, derives) in [
        ("a derive read for each item", REPEATED),
        ("a scan for each item", "  derive rows = range(size).map(n => n * 2)\n  derive found = rows.filter(n => rows.some(m => m == n + 1)).length\n"),
        ("a search for each item", "  derive rows = range(size).map(n => n * 2)\n  derive found = rows.filter(n => rows.includes(n + 1)).length\n"),
        ("lists made for each item", "  derive rows = range(size).map(n => n * 2)\n  derive found = rows.map(n => rows.slice(1).concat([n]).length).length\n"),
        ("a local for each item", "  derive rows = range(size).map(n => n * 2)\n  derive found = rows.filter(n => match rows.find(m => m > n) { case some(m) => m > 3 && rows.indexOf(m) > 0, case none => false }).length\n"),
    ] {
        for (child, cached) in [(false, true), (true, true), (false, false)] {
            let (native, page) = limits(&app(derives, child), true, cached);
            let name = format!("{name}, child {child}, cached {cached}");
            println!("{name}: native {native}, development page {page}");
            assert!(page >= native, "{name}: {native}, {page}");
            assert!(
                page as f64 <= native as f64 * 1.5,
                "{name}: {native}, {page}"
            );
        }
    }
}

/// A view reads its expression outside any list callback or derive, so each call is counted alone.
#[test]
fn a_call_that_lists_the_pieces_of_a_text_counts_them_all() {
    for call in ["graphemes(word)", "word.split(\"\")"] {
        let source = format!(
            "component App:\n  state word = \"\"\n  derive found = {call}.length\n  action edit(v: string):\n    word = v\n  view:\n    column:\n      input value=word input=edit aria-label=\"Word\"\n      text `${{found}}`\n"
        );
        let compiled = contract::compile(&source).unwrap();
        let mut plan = Plan::new(&compiled);
        plan.facts.development = true;
        let scope = Scope::at_arm(&plan, None);
        let read = crate::expr::lower(&plan, plan.derives[0].body, &scope).unwrap();
        let helpers = plan.facts.expr_helpers.get();
        let helpers = helpers.definitions(&plan, true, true).unwrap();
        let script = format!(
            "let s0;{}{helpers}for(const n of [65536,65537]){{s0='a'.repeat(n);\
            try{{{read};console.log('listed')}}catch(e){{console.log(e.message.split(':')[0])}}}}",
            include_str!("finite.js"),
        );
        let said = String::from_utf8(crate::tests::run_js(&script)).unwrap();
        assert_eq!(said, "listed\nIterationLimit\n", "{call}");
    }
}

#[test]
fn the_page_and_the_native_hosts_share_one_limit() {
    let source = crate::expr::Helper::ListSteps.source();
    let limit = exact_plan::bytecode::MAX_LIST_STEPS;
    assert_eq!(limit, 65_536);
    assert!(source.contains(&format!("$left={limit}")));
}

#[test]
fn seeded_published_page_has_no_counter() {
    let source = app(REPEATED, true);
    let (native, page) = limits(&source, false, true);
    assert!(native < 300 && page == 2_000, "{native}, {page}");
}

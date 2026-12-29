#[test]
fn seeded_keyed_resource_hooks_require_exactly_one_anchor() {
    let plan = contract::compile(include_str!(
        "../../apps/web-fixture/src3-items/app.contract"
    ))
    .unwrap();
    let plan = crate::plan::Plan::new(&plan);
    let runtime = crate::mutation::plan_transaction(&plan);
    let wire = |runtime| super::wire(&plan, runtime, &Default::default(), false, false);
    let wired = wire(runtime.clone()).unwrap();
    assert!(wired.contains("familyRows(resources[row?.family])"));
    assert!(!wired.contains("before=state()"));
    assert!(!wired.contains("mutation.due=sample()"));
    assert!(!wired.contains("scan("));
    for anchor in [
        "function gates(){",
        super::GATES_END,
        "turn(apply({failure:['error',turn.error.message,'']}))",
    ] {
        for replacement in [String::new(), anchor.repeat(2)] {
            assert!(wire(runtime.replace(anchor, &replacement)).is_err());
        }
    }
}
#[test]
fn seeded_source_runtime_hooks_refuse_missing_text() {
    let plan =
        contract::compile(include_str!("../../apps/web-fixture/sources/app.contract")).unwrap();
    let plan = crate::plan::Plan::new(&plan);
    let runtime = crate::mutation::full_transaction();
    let wire = |runtime| super::wire(&plan, runtime, &Default::default(), false, false);
    assert!(wire(runtime.clone()).is_ok());
    for hook in [
        "release();scan(true);verdict='Accepted';",
        "forced.clear();scan(false);verdict=",
        "}schedule();return verdict;",
        "turn(apply({failure:['error',turn.error.message,'']}))",
        "function scalar(",
        "function snapshot(",
    ] {
        assert!(runtime.contains(hook));
        assert!(wire(runtime.replace(hook, "missing")).is_err(), "{hook}");
    }
}

#[test]
fn a_page_that_tells_what_is_current_needs_a_turn_with_its_scene() {
    let source = include_str!("../../apps/web-fixture/turn-shop/app.contract")
        .replace("${pending(products)}", "${current(products)}");
    let compiled = contract::compile(&source).unwrap();
    let plan = crate::plan::Plan::new(&compiled);
    plan.facts.binding_graph.set(true);
    let turn = crate::mutation::plan_transaction(&plan);
    let wire = |turn| super::wire(&plan, turn, &Default::default(), false, false);
    // This page updates the leaves of its rows, so it has a statement of its own.
    let error = wire(turn.clone()).unwrap_err();
    assert_eq!(error, "The turn prepares no scene");
    let wired = wire(crate::leaf_updates::turn(&plan, turn).unwrap()).unwrap();
    assert!(wired.contains("$settled();prepared=leafPrepare(saved.slots,view);"));

    // The turn of a page that recovers without its gates takes a second argument.
    let source = r#"source report() -> bool:
  url "https://rows.example/report"
source save() -> bool:
  url "https://rows.example/save"
  method "POST"
component App:
  resource ready = report()
  mutation saved as shape bool
  action keep:
    send saved = save()
  view:
    column:
      text (current(ready) ? "current" : "old")
      button "Save" press=keep
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = crate::plan::Plan::new(&compiled);
    plan.facts.covered_regions.set(true);
    let turn = crate::mutation::plan_transaction(&plan);
    let wired = super::wire(&plan, turn, &Default::default(), false, false).unwrap();
    let turn = wired.split_once("function turn(body,retry){").unwrap().1;
    assert!(turn.contains("$settled();prepared=view();"));
}

#[test]
fn field_defaults_project_only_declared_own_module_properties() {
    let source = r#"type Row = { __proto__: string = "ok", pin: bool = true }
component App:
  resource item = load() as shape Row
  view:
    text item.__proto__
"#;
    let compiled = contract::compile(source).unwrap();
    let mut plan = crate::plan::Plan::new(&compiled);
    let [module, plain] = ["app.mjs", ""].map(|asset| {
        plan.facts.app_module.asset_path = asset.into();
        super::decode(&plan, plan.resources[0].ty, "item", None).unwrap()
    });
    let script = format!(
        r#"{}
        for (const decode of [item=>{module}, item=>{plain}]) {{
          let reads=0;
          const item={{
            get extra(){{throw Error('unrequested getter')}},
            get pin(){{if(++reads>1)throw Error('read twice');return false}}
          }};
          const first=decode(item);
          if(first[0]!=='ok'||first[1]!==false||reads!==1)throw Error(first);
          Object.defineProperty(item,'__proto__',{{value:'own'}});
          Object.defineProperty(item,'pin',{{value:undefined}});
          const second=decode(item);
          if(second[0]!=='own'||second[1]!==true)throw Error(second);
          const json=decode(JSON.parse('{{"__proto__":"json"}}'));
          if(json[0]!=='json'||json[1]!==true)throw Error(json);
          let late=false, rejected=false;
          try {{decode({{['__proto__']:0,get pin(){{late=true;return true}}}})}}
          catch {{rejected=true}}
          if(!rejected||late)throw Error('expected decoding to stop at the first invalid field');
        }}"#,
        super::helpers(&plan),
    );
    crate::tests::run_js(&script);
}

#[test]
fn app_records_give_inherited_fields_and_json_gives_only_its_own() {
    let source = r#"type Row = { id: string, constructor: string, toString: string?, pin: bool = true, last: string }
component App:
  resource item = load() as shape Row
  view:
    text `${item.last} ${match failure(item) { case some(f) => f.message, case none => "" }}`
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = crate::plan::Plan::new(&compiled);
    let ty = plan.resources[0].ty;
    let decoder = super::decode_app(&plan, ty, "item", Some("app")).unwrap();
    let json = super::decode(&plan, ty, "v", None).unwrap();
    let script = format!(
        r#"{}{}
        const app=(v,app=1)=>{decoder}, http=v=>app(v,0), plain=v=>{json};
        const trace=[], read=name=>(trace.push(name),name);
        const base={{get id(){{return read('id')}},get pin(){{throw Error('not its own')}}}};
        const item={{__proto__:base,get last(){{return read('last')}},
          get toString(){{return read('toString')}},get constructor(){{return read('constructor')}}}};
        const row=JSON.stringify(app(item));
        if(row!=='["id","constructor","toString",true,"last"]')throw Error(row);
        if(trace.join()!=='id,constructor,toString,last')throw Error(trace);
        for(const decode of [http,plain]){{
          const full=decode({{id:'a',constructor:'b',last:'c'}});
          if(JSON.stringify(full)!=='["a","b",null,true,"c"]')throw Error(full);
          let error;
          try{{decode({{id:'a',last:'c'}})}}catch(e){{error=e.message}}
          if(error!=='field `constructor` is missing')throw Error(error);
        }}
        // The engine's words for what only a script can answer.
        const refuses=(value,words)=>{{
          let error;
          try{{app(value)}}catch(e){{error=e.message}}
          if(error!==words)throw Error(error);
        }};
        refuses({{}},'field `id`: expected a string, got undefined');
        refuses({{id:undefined}},'field `id`: expected a string, got undefined');
        refuses({{id:'a',last:'c'}},'field `constructor`: expected a string, got a function');
        refuses({{id:1n}},'field `id`: expected a string, got a bigint');
        refuses(()=>1,'expected an object, got a function');"#,
        super::helpers(&plan),
        super::engine_words(&plan, super::APP_FIELDS.into()),
    );
    crate::tests::run_js(&script);
}

/// A page takes the larger script only when it can show the message of a failure.
#[test]
fn a_page_shows_a_message_only_where_it_reads_one_from_a_failure() {
    let failed = "      match failure(items):\n        some(f):\n          ";
    let chosen =
        "      match (open ? failure(items) : failure(other)):\n        some(f):\n          ";
    let item = "      match first:\n        some(i):\n          text i.title\n";
    for (reads, view) in [
        (true, format!("{failed}text f.message\n")),
        (true, format!("{failed}button \"Keep\" press=keep(f.message)\n")),
        (true, format!("{failed}Why(why=f.message)\n")),
        (true, format!("{chosen}text f.message\n")),
        (true, "      match reason:\n        some(f):\n          text f.message\n".into()),
        (true, "      text (match reason { case some(f) => f.message, case none => \"\" })\n".into()),
        (true, "      text (reason?.message ?? \"\")\n".into()),
        (true, "      text (stored?.message ?? \"\")\n".into()),
        (true, "      match stored:\n        some(f):\n          text f.message\n".into()),
        (true, format!("{failed}button \"Keep\" press=keep_failure(f)\n")),
        (true, format!("{failed}Shown(f=f)\n")),
        (false, format!("{failed}text f.code\n{item}")),
        (false, "      text `${failure(items)?.code ?? \"\"} ${first?.title ?? \"\"}`\n".into()),
        (false, "      text `${stored?.code ?? \"\"} ${(open ? first : last)?.title ?? \"\"}`\n".into()),
        (false, "      text `${stored?.code ?? \"\"} ${match first { case some(i) => i.title, case none => \"\" }}`\n".into()),
        (false, "      text `${failure(items)?.code ?? \"\"} ${items.map((i) => i.title).join(\",\")}`\n".into()),
        (false, format!("{failed}for i in items key=i.id:\n            text `${{f.code}} ${{i.title}}`\n")),
        (false, format!("{failed}match first:\n            some(i):\n              text `${{f.code}} ${{i.title}}`\n")),
    ] {
        let keep_failure = if view.contains("keep_failure") {
            "  action keep_failure(f: Failure):\n    kept = f.message\n"
        } else {
            ""
        };
        let shown = if view.contains("Shown") {
            "component Shown(f: Failure):\n  view:\n    text f.message\n"
        } else {
            ""
        };
        let compiled = contract::compile(&format!(
            r#"type Item = {{ id: string, title: string }}
source read(id: string) -> Item[]:
  url "https://feed.example/{{id}}"
component App:
  state open = false
  state kept = ""
  state stored: Failure? = none
  state list: Item[] = []
  resource items = read("a") as shape Item[] else empty()
  resource other = read("b") as shape Item[] else empty()
  resource rows = read(i.title) for i in list key=i.id as shape Item[]
  derive first = items.find((i) => i.id == "a")
  derive last = items.find((i) => i.id == "z")
  derive reason = open ? failure(items) : failure(other)
  action keep(why: string):
    kept = why
  action measure:
    let box = frame("measure")
    kept = `${{box.y}}`
  action store:
    stored = failure(items)
{keep_failure}  view:
    column:
      button "Measure" press=measure testId="measure"
{view}component Why(why: string):
  view:
    text why
{shown}"#
        ))
        .unwrap();
        let plan = crate::plan::Plan::new(&compiled);
        assert_eq!(super::failures(&plan).message, reads, "{view}");
    }
}

/// The second field of another record costs a page what its first field does.
#[test]
fn a_title_beside_a_failures_code_keeps_the_smaller_script() {
    let size = |field: &str| {
        let (_temp, mut request) = crate::regressions_tests::fixture(&format!(
            r#"type Item = {{ id: string, title: string }}
source read() -> Item[]:
  url "https://feed.example/items"
component App:
  resource items = read() as shape Item[] else empty()
  derive first = items.find((i) => i.id == "a")
  view:
    text `${{failure(items)?.code ?? ""}} ${{first?.{field} ?? ""}}`
"#
        ));
        request.development = false;
        let result = crate::build(&request);
        assert!(result.findings.is_empty(), "{:?}", result.findings);
        (std::fs::read_dir(&request.out).unwrap())
            .map(|file| file.unwrap().metadata().unwrap().len())
            .sum::<u64>()
    };
    assert_eq!(size("title"), size("id"));
}

#[test]
fn a_reply_without_fields_is_refused_in_the_engines_words() {
    let source = r#"type Empty = {}
source keep() -> Empty[]:
  url "https://feed.example/keep"
  method "POST"
component App:
  mutation kept as shape Empty[]
  view:
    text (match failure(kept) { case some(f) => f.message, case none => "" })
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = crate::plan::Plan::new(&compiled);
    let decode = super::decode(&plan, plan.mutations[0].ty, "v", None).unwrap();
    let array = "const array=v=>v;";
    crate::tests::run_js(&format!(
        r#"{array}const decode=v=>{decode};
        if(JSON.stringify(decode([{{}}]))!=='[[]]')throw Error('refused an empty record');
        let error;
        try{{decode([true])}}catch(e){{error=e.message}}
        if(error!=='expected an object, got a bool')throw Error(error);"#
    ));
}

#[test]
fn a_gate_that_reads_an_item_answer_through_a_derive_checks_for_changes() {
    let source = include_str!("../../apps/web-fixture/src3-items/app.contract").replace(
        "  action remove:",
        "  derive joined = answers.join(\",\")\n  resource next = read(joined) as shape string\n  action remove:",
    );
    let compiled = contract::compile(&source).unwrap();
    let plan = crate::plan::Plan::new(&compiled);
    let runtime = crate::mutation::plan_transaction(&plan);
    let wired = super::wire(&plan, runtime, &Default::default(), false, false).unwrap();
    assert!(wired.contains("before=state()"));
}

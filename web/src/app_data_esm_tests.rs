use super::*;

#[test]
fn local_ts_calls_bind_per_root_and_keep_import_aliases() {
    use std::fs;
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path().canonicalize().unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"example.meter","name":"Meter"},"packages":["local/one","local/two"]}"#,
    )
    .unwrap();
    for slug in ["one", "two"] {
        let dir = root.join("modules").join(slug);
        fs::create_dir_all(dir.join("web")).unwrap();
        fs::write(dir.join("web/index.mjs"), "export async function read(){}").unwrap();
        fs::write(
            dir.join("module.contract"),
            "module:\n  async read(label: string) -> string\n",
        )
        .unwrap();
    }
    let app = root.join("app.ts");
    let source = r#"import {read as first} from 'local/one'
import {other} from './local/one'
export async function lookup():Promise<
    string> {
    return other(await first({label:"begin"}))
}
//# sourceMappingURL=untrusted.map
"#;
    fs::write(
        root.join("untrusted.map"),
        r#"{"version":3,"sources":["wrong.ts"],"mappings":"AAAA"}"#,
    )
    .unwrap();
    fs::write(&app, source).unwrap();
    fs::create_dir(root.join("local")).unwrap();
    fs::write(
        root.join("local/one.ts"),
        "import {read as second} from 'local/two'\nexport function other(label:string){return second({label})}",
    ).unwrap();
    fs::write(
        root.join("app.contract"),
        r#"component App:
  resource result = lookup() as shape string else empty()
  view:
    text "Demo"
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&root.join("app.contract")).unwrap();
    let (_, m) = prepare(
        &root,
        &app,
        source.as_bytes().to_vec(),
        &["lookup".into()],
        &plan,
        &mut |p| p.canonicalize(),
        None,
    )
    .unwrap();
    let text = std::str::from_utf8(&m.assets[&m.asset_path]).unwrap();
    let mut maps = PrivateMaps::default();
    let (_, mapped) = prepare(
        &root,
        &app,
        source.as_bytes().to_vec(),
        &["lookup".into()],
        &plan,
        &mut |p| p.canonicalize(),
        Some(&mut maps),
    )
    .unwrap();
    assert_eq!(m.assets, mapped.assets);
    assert_eq!(maps.len(), 1);
    let entry = &maps[&m.asset_path];
    assert_eq!(
        entry["sha256"],
        format!("{:x}", Sha256::digest(text.as_bytes()))
    );
    let map = &entry["map"];
    assert!(map.get("sourcesContent").is_none());
    assert!(!map.to_string().contains("wrong.ts"));
    let sources = map["sources"].as_array().unwrap();
    for path in ["local/one.ts", "node_modules/local/one.ts"] {
        assert!(sources.iter().any(|s| s == path), "{sources:?}");
    }
    let verify = r#"
import { SourceMap } from 'node:module';
import assert from 'node:assert/strict';
const js = process.argv[1], source = process.argv[2], sm = new SourceMap(JSON.parse(process.argv[3]));
const lines = js.slice(0, js.indexOf('"begin"')).split('\n');
const entry = sm.findEntry(lines.length-1, lines.at(-1).length);
assert.equal(entry.originalSource, "app.ts");
assert.equal(entry.originalLine, 4);
assert.equal(entry.originalColumn, source.split('\n')[4].indexOf('"begin"'));
"#;
    let verify = std::process::Command::new("bun")
        .args(["-e", verify, text, source, &map.to_string()])
        .output()
        .unwrap();
    assert!(
        verify.status.success(),
        "{}",
        String::from_utf8_lossy(&verify.stderr)
    );
    let mut bound = Plan::new(&plan);
    bound.facts.app_module = m.clone();
    let loader = runtime(&bound).replace(
        &format!("import({})", quote(&format!("/{}", m.asset_path))),
        "Promise.resolve({bind})",
    );
    let check = r#"
function session(prefix) {
    const $modReady=Promise.resolve({
        call(pkg,op,[{label}]) { return label + "/" + prefix + "/" + pkg + "/" + op; }
    });
    LOAD
    return $appLoad();
}
const [a,b]=await Promise.all([session("a"),session("b")]);
if(await a.lookup() !== "begin/a/local/one/read/a/local/two/read" ||
   await b.lookup() !== "begin/b/local/one/read/b/local/two/read") throw Error("incorrect provider");
let finish,started,observed;
const first=new Promise(resolve=>{finish=resolve});
const called=new Promise(resolve=>{started=resolve});
const calls=[];
const $modReady=Promise.resolve({call(pkg,op,args,signal){
  calls.push(pkg); observed=signal; started(); return first;
}});
const resources=[{seq:1,pending:true}]; let hidden=false;
LOAD
$appPending.push([0,1,"lookup",[],null]);
appEsmRelease();
await called;
resources[0].seq=2;
appEsmRelease();
finish("late");
await Bun.sleep(1);
if(!observed?.aborted||calls.length!==1)throw Error("retired resource called a provider again");
"#.replace("LOAD",&loader);
    crate::tests::run_js(&format!("{text}\n{check}"));
    let wrong = source.replace("\"begin\"", "123");
    fs::write(&app, &wrong).unwrap();
    let Err(Refused::App(why)) = prepare(
        &root,
        &app,
        wrong.into_bytes(),
        &["lookup".into()],
        &plan,
        &mut |p| p.canonicalize(),
        None,
    ) else {
        panic!("expected the wrong argument type to fail")
    };
    assert!(why.contains("app.ts") && why.contains("number"), "{why}");
}

/// The page's own door takes the text that a plan has for bytes.
#[test]
fn a_page_passes_bytes_to_an_app_module_as_text() {
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path().canonicalize().unwrap();
    let source = "import {echo} from 'local/one'
export async function lookup(): Promise<string> {
    const data = await echo({data: new Uint8Array([0, 254, 255, 7])});
    return `${data instanceof Uint8Array} ${data.join('-')}`;
}
";
    std::fs::create_dir_all(root.join("modules/one/web")).unwrap();
    for (name, text) in [
        ("app.json", r#"{"app":{"id":"example.echo","name":"Echo"},"packages":["local/one"]}"#),
        ("modules/one/module.contract", "module:\n  async echo(data: bytes) -> bytes\n"),
        ("modules/one/web/index.mjs", "export async function echo(){}"),
        ("app.ts", source),
        ("app.contract", "component App:\n  resource result = lookup() as shape string else empty()\n  view:\n    text \"Demo\"\n"),
    ] {
        std::fs::write(root.join(name), text).unwrap();
    }
    let plan = contract::compile_path(&root.join("app.contract")).unwrap();
    let (_, module) = prepare(
        &root,
        &root.join("app.ts"),
        source.into(),
        &["lookup".into()],
        &plan,
        &mut |p| p.canonicalize(),
        None,
    )
    .unwrap();
    let text = std::str::from_utf8(&module.assets[&module.asset_path]).unwrap();
    let check = r#"
const app = bind(async (id, op, args) => {
    if (id + op + JSON.stringify(args) !== 'local/oneecho{"data":"AP7/Bw=="}') throw Error(JSON.stringify(args));
    return args.data;
});
if (await app.lookup() !== "true 0-254-255-7") throw Error(await app.lookup());
"#;
    crate::tests::run_js(&format!("{text}\n{check}"));
}

#[test]
fn a_standard_package_import_calls_the_module_the_page_loads() {
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path().canonicalize().unwrap();
    let write = |name: &str, text: &str| std::fs::write(root.join(name), text).unwrap();
    let package = format!("{}/location", "@exact");
    write(
        "app.json",
        &r#"{"app":{"id":"example.near","name":"Near"},"packages":["PACKAGE"],"grants":["geolocation"]}"#
            .replace("PACKAGE", &package),
    );
    let source = r#"import {getCurrentPosition} from 'PACKAGE'
export async function near():Promise<string> {
  const place = await getCurrentPosition()
  return place.coords === undefined ? place.status : "coords"
}
"#
    .replace("PACKAGE", &package);
    write("app.ts", &source);
    write(
        "app.contract",
        r#"component App:
  resource result = near() as shape string else empty()
  view:
    text "Demo"
"#,
    );
    let plan = contract::compile_path(&root.join("app.contract")).unwrap();
    let (_, m) = prepare(
        &root,
        &root.join("app.ts"),
        source.into(),
        &["near".into()],
        &plan,
        &mut |p| p.canonicalize(),
        None,
    )
    .unwrap();
    let text = std::str::from_utf8(&m.assets[&m.asset_path]).unwrap();
    let check = r#"
const app = bind((pkg, op) => Promise.resolve({status: pkg + "." + op, coords: null}));
if (await app.near() !== "location.getCurrentPosition") throw Error(await app.near());
const refused = await bind(async () => ({error: "GRANT_DENIED"})).near().catch(e => e.code);
if (refused !== "GRANT_DENIED") throw Error("a refusal arrived as a result: " + refused);
"#;
    crate::tests::run_js(&format!("{text}\n{check}"));
}

#[test]
fn the_turn_releases_its_jobs_beside_an_account_runtime() {
    let compiled = contract::compile(
        r#"component App:
  state label = "release();"
  resource hello = greet(label) as shape string else empty()
  action clear:
    label = ""
  task expiry when label == "release();":
    after(50, clear)
  view:
    text hello
"#,
    )
    .unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.app_module.exports.insert("greet".into());
    let account = "function accountFenceTurn(){release();}";
    let mut runtime = crate::mutation::plan_transaction(&plan);
    runtime.patch("/*account.runtime*/", account).unwrap();
    let runtime =
        crate::resource::sources::wire(&plan, runtime, &Default::default(), false, false).unwrap();
    let runtime = crate::admission::clock::wire(&plan, runtime, false, false, false).unwrap();
    let runtime = wire(&plan, runtime, true).unwrap();
    assert!(runtime.contains(account));
    assert!(runtime.contains(r#""release();""#));
    assert_eq!(
        runtime
            .matches("release();$appPending=saved?.jobs??[];")
            .count(),
        1
    );
}

#[test]
fn a_top_level_const_can_read_the_consts_above_it() {
    let admit = |source: &str| {
        let allocator = oxc_allocator::Allocator::default();
        let parsed = oxc_parser::Parser::new(&allocator, source, SourceType::ts()).parse();
        let semantic = oxc_semantic::SemanticBuilder::new()
            .with_build_nodes(true)
            .build(&parsed.program)
            .semantic;
        let link = |_: &str, _: Vec<String>| Ok("./m1.mjs".to_owned());
        transpile_and_admit(&semantic, Default::default(), link, None).map(|m| m.0)
    };
    let source = "const A = 40;\nexport const B = 7500, C = A * B;\nexport const D = Object.freeze({c: C, d: `${A}`});";
    assert!(admit(source).unwrap().contains("C = A * B"));
    for source in [
        "export const C = A * 2;\nconst A = 40;",
        "import {A} from './k';\nexport const C = A * 2;",
        "function A() {}\nexport const C = A;",
    ] {
        let refused = admit(source).unwrap_err();
        assert!(
            refused.contains("reads `A`, which is not a const declared above it"),
            "{refused}"
        );
    }
    let refused = admit("export const A = [1];\nexport const C = A;").unwrap_err();
    assert!(refused.contains("mutable collection"), "{refused}");
}

#[test]
fn seeded_grants_take_the_same_expressions_as_every_other_host() {
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path().canonicalize().unwrap();
    let write = |name: &str, text: &str| std::fs::write(root.join(name), text).unwrap();
    write("app.json", r#"{"app":{"id":"example.now","name":"Now"}}"#);
    write(
        "app.contract",
        "component App:\n  resource at = now() as shape number\n  view:\n    text \"Demo\"\n",
    );
    let plan = contract::compile_path(&root.join("app.contract")).unwrap();
    let mut admit = |constants: &str| {
        let source =
            format!("{constants}\nexport function now(): number {{ return Date.now(); }}\n");
        write("app.ts", &source);
        prepare(
            &root,
            &root.join("app.ts"),
            source.into(),
            &["now".into()],
            &plan,
            &mut |p| p.canonicalize(),
            None,
        )
        .map(|_| ())
        .map_err(|refused| match refused {
            Refused::App(why) => why,
            Refused::Tools(error) => error.to_string(),
        })
    };
    for constants in [
        "export const grants = [\"clock\", \"crypto.random\"].join(\"\\n\");",
        "const api = \"https://a.test\";\nexport const grants = `clock\\n` + [`net.fetch ${api}`].join();",
        "export const grants = [\"clock\"].join();\nconst again = grants;",
    ] {
        assert_eq!(admit(constants), Ok(()), "{constants}");
    }
    // No other constant can call `join`, and one that `grants` names is no exception.
    for (constants, reason) in [
        (
            "export const lines = [\"clock\"].join();",
            "stateful initializer",
        ),
        (
            "const lines = [\"clock\"].join();\nexport const grants = lines;",
            "standalone export const",
        ),
    ] {
        let refused = admit(constants).unwrap_err();
        assert!(refused.contains(reason), "{constants}: {refused}");
    }
}

#[test]
fn unchanged_owned_read_skips_copying_its_list_but_forcing_still_copies() {
    let compiled = contract::compile(
        r#"component App:
  state names = ["elm", "ash"]
  resource label = describe(names) as shape string
  view:
    text label
"#,
    )
    .unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.app_module = AppModule::owned(vec!["describe".into()]);
    let source = resource_row(&plan, &plan.resources[0]).unwrap();
    let check = r#"
const forced=new Set(), names=['elm','ash'];
let copies=0,s0=names;
names.slice=function(){copies++;return [...this]};
appEsmSync();
$appPending[0][3][0].reverse();
if(appEsmSync()||copies!==1)throw Error('copied a stable list '+copies);
forced.add(0);
appEsmSync();
if($appPending[0][3][0][0]!=='elm'||copies!==2)throw Error('reused a call argument');
forced.clear();
s0=[...names];
if(appEsmSync())throw Error('restarted an equal request');
const prior={...resources[0]};
s0=['oak'];
if(!appEsmSync()||$appPending[0][3][0][0]!=='oak')throw Error('missed a new list');
resources[0]=prior;
if(!appEsmSync())throw Error('a refused turn poisoned the next read');
resources[0].gate=()=>false;
appEsmSync();
resources[0].gate=()=>true;
if(!appEsmSync())throw Error('lost the read after reopening');
"#;
    crate::tests::run_js(&format!(
        "const r=new EventTarget(),resources=[{source}];{}{check}",
        runtime(&plan)
    ));
}

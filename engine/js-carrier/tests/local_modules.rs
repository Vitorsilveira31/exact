use exact_engine_api::Reply;
use exact_js_ibex::IbexAppCarrier;
use exact_js_ts_build::{build_with_default_tools, compile_to_ibc, BuildMode, BuildRequest};
use exact_plan::{Plan, Value};
use std::fs;
use std::path::Path;

fn fixture(modules: &[(&str, &str)]) -> tempfile::TempDir {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.meter","name":"Meter"},"packages":["local/one","local/two"]}"#,
    )
    .unwrap();
    for (slug, source) in modules {
        let module = app.join("modules").join(slug);
        fs::create_dir_all(&module).unwrap();
        fs::write(module.join("module.contract"), source).unwrap();
    }
    fs::write(
        app.join("app.contract"),
        r#"component App:
  resource result = lookup() as shape string else empty()
  view:
    text "Demo"
"#,
    )
    .unwrap();
    tmp
}

fn bundle(
    app: &Path,
    plan: &Plan,
) -> Result<exact_js_ts_build::BuiltBundle, exact_js_ts_build::BuildError> {
    build_with_default_tools(&BuildRequest {
        app_dir: app,
        entry_file: "app.ts",
        contract_dts: &contract::typescript(plan).unwrap(),
        expected_sources: &["lookup".into()],
        dep_root: None,
        grants: Default::default(),
        mode: BuildMode::Release,
    })
}

#[test]
fn named_imports_suspend_and_resume_on_the_declared_provider() {
    let op = "module:\n  async read(label: string) -> string\n";
    let root = fixture(&[("one", op), ("two", op)]);
    let app = root.path();
    let entry = app.join("app.contract");
    let ts = r#"
import {read as first} from "local/one";
import {read as second} from "local/two";
export async function lookup(): Promise<string> {
  const label = await first({label:"start"});
  return await second({label});
}
"#;
    fs::write(app.join("app.ts"), ts).unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    assert_eq!(plan.modules.len(), 2);
    let build = || bundle(app, &plan);
    let bundle = build().unwrap();
    let bytes = compile_to_ibc(&bundle).unwrap();
    let parallel = ts
        .replace(
            "const label = await first({label:\"start\"});",
            "const pair=await Promise.all([first({label:'a'}),second({label:'b'})]);",
        )
        .replace("return await second({label});", "return pair.join('-');");
    fs::write(app.join("app.ts"), parallel).unwrap();
    let both = IbexAppCarrier::from_plan(
        plan.clone(),
        compile_to_ibc(&build().unwrap()).unwrap(),
        Default::default(),
    )
    .unwrap();
    let mut active = both.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    let reqs = active.take_requests();
    assert_eq!(reqs.len(), 2);
    for r in reqs.iter().rev() {
        active
            .complete(r.id, Ok(Value::str(&r.package).to_bytes()))
            .unwrap();
    }
    assert_eq!(
        active.take_reply(),
        Some(Reply::Called(Ok(
            Value::str("local/one-local/two").to_bytes()
        )))
    );
    fs::write(app.join("app.ts"), ts.replace("\"start\"", "42")).unwrap();
    assert!(build().is_err());
    let mut carrier = IbexAppCarrier::from_plan(plan, bytes, Default::default()).unwrap();
    let args = Value::list(vec![]).to_bytes();
    assert!(matches!(
        carrier.call_reply("lookup", &args),
        Reply::Called(Err(_))
    ));
    for answer in [Err("timeout".into()), Ok(Value::Number(42.).to_bytes())] {
        let mut call = carrier.start_local_call("lookup", &args);
        let requests = call.take_requests();
        call.complete(requests[0].id, answer).unwrap();
        assert!(matches!(call.take_reply(), Some(Reply::Called(Err(_)))));
        assert!(call.take_requests().is_empty());
    }
    let mut call = carrier.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    for (pkg, label, answer) in [
        ("local/one", "start", "next"),
        ("local/two", "next", "done"),
    ] {
        assert_eq!(call.take_reply(), None);
        let requests = call.take_requests();
        let [r] = requests.as_slice() else {
            panic!("unexpected requests {requests:?}")
        };
        assert_eq!(r.package, pkg);
        assert_eq!(r.operation, "read");
        assert_eq!(
            Value::from_bytes(&r.args).unwrap(),
            Value::list(vec![Value::record(vec![Value::str(label)])])
        );
        call.complete(r.id, Ok(Value::str(answer).to_bytes()))
            .unwrap();
        assert!(call.complete(r.id, Err("duplicate".into())).is_err());
    }
    assert_eq!(
        call.take_reply(),
        Some(Reply::Called(Ok(Value::str("done").to_bytes())))
    );
}

#[test]
fn typed_arrays_cross_only_declared_byte_fields_as_canonical_strings() {
    let tmp = fixture(&[("one", "module:\n  async echo(data: bytes) -> bytes\n")]);
    let app = tmp.path();
    fs::write(app.join("barrel.ts"), "export * from 'local/one';").unwrap();
    fs::write(
        app.join("app.ts"),
        r#"
import {echo} from "./barrel";
export async function lookup(): Promise<string> {
    const bytes = await echo({data:new Uint8Array([0,254,255,7])});
    return bytes.join("-");
}
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    let bundle = bundle(app, &plan).unwrap();
    let carrier =
        IbexAppCarrier::from_plan(plan, compile_to_ibc(&bundle).unwrap(), Default::default())
            .unwrap();
    let mut call = carrier.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    assert_eq!(call.take_reply(), None);
    let requests = call.take_requests();
    let [r] = requests.as_slice() else {
        panic!("unexpected requests {requests:?}")
    };
    assert_eq!(
        Value::from_bytes(&r.args).unwrap(),
        Value::list(vec![Value::record(vec![Value::str("AP7/Bw==")])])
    );
    call.complete(r.id, Ok(Value::str("AP7/Bw==").to_bytes()))
        .unwrap();
    assert_eq!(
        call.take_reply(),
        Some(Reply::Called(Ok(Value::str("0-254-255-7").to_bytes())))
    );
}

/// Three megabytes cross to a host that takes arrays, in a script's usual memory. Text of the app
/// that looks like the place of an array stays text.
#[test]
fn a_host_that_takes_arrays_gets_bytes_beside_the_text() {
    let tmp = fixture(&[(
        "one",
        "type Page = { strips: bytes[], number: number }
type Scan = { pixels: bytes, pages: Page[], mask: bytes?, title: string }
module:
  async scan(photo: bytes, title: string) -> Scan
  async blank(size: number) -> bytes
  async name(title: string) -> string
",
    )]);
    let app = tmp.path();
    let source = r#"
import {blank, name, scan} from "local/one";
export async function lookup(): Promise<string> {
    const photo = new Uint8Array(3 << 20);
    for (let i = 0; i < photo.length; i++) photo[i] = i * 31 + (i >> 8);
    const {pixels, pages, mask, title} = await scan({photo, title: "@0"});
    if (pixels.length !== photo.length) return "length";
    for (let i = 0; i < photo.length; i++) if (pixels[i] !== photo[i]) return `byte ${i}`;
    const strips = pages.map((page) => page.strips.map((strip) => strip.join("-")).join(","));
    const empty = await blank({size: 0});
    return [title, mask, strips.join("|"), empty.length, await name({title: "@0"})].join(" ");
}
"#;
    fs::write(app.join("app.ts"), source).unwrap();
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    let code = compile_to_ibc(&bundle(app, &plan).unwrap()).unwrap();
    let carrier = IbexAppCarrier::from_plan(plan, code, Default::default())
        .unwrap()
        .with_local_arrays();
    let place = |n: usize| Value::str(&format!("@{n}"));
    let framed = |arrays: &[&[u8]], value: Value| {
        let mut frame = vec![0xfe];
        frame.extend((arrays.len() as u32).to_le_bytes());
        for bytes in arrays {
            frame.extend((bytes.len() as u32).to_le_bytes());
            frame.extend(*bytes);
        }
        frame.extend(value.to_bytes());
        frame
    };
    let arguments = |fields| Value::list(vec![Value::record(fields)]);
    let photo = Vec::from_iter((0..3 << 20).map(|i: usize| (i * 31 + (i >> 8)) as u8));
    let mut call = carrier.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    let mut answer = |operation, args: Vec<u8>, reply| {
        let requests = call.take_requests();
        let [request] = requests.as_slice() else {
            panic!(
                "{operation}: {} requests, {:?}",
                requests.len(),
                call.take_reply()
            )
        };
        assert_eq!(request.operation, operation);
        assert!(request.args == args, "{operation} got other arguments");
        call.complete(request.id, Ok(reply)).unwrap();
        call.take_reply()
    };
    // The fields of a record are in the order of their names.
    let sent = arguments(vec![place(0), place(0)]);
    let page = |strips| Value::record(vec![Value::Number(1.0), Value::list(strips)]);
    let pages = Value::list(vec![page(vec![place(1), place(2)]), page(vec![])]);
    let scan = Value::record(vec![Value::NONE, pages, place(0), place(0)]);
    let scan = framed(&[&photo, &[0, 255], &[]], scan);
    assert_eq!(answer("scan", framed(&[&photo], sent), scan), None);
    let sent = framed(&[], arguments(vec![Value::Number(0.0)]));
    assert_eq!(answer("blank", sent, framed(&[&[]], place(0))), None);
    let sent = arguments(vec![place(0)]).to_bytes();
    let text = "@0  0-255,| 0 plain";
    assert_eq!(
        answer("name", sent, Value::str("plain").to_bytes()),
        Some(Reply::Called(Ok(Value::str(text).to_bytes())))
    );

    // A frame that is cut short, or a place without an array, fails the call.
    let mut call = carrier.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    let id = call.take_requests()[0].id;
    let short = framed(&[&photo], Value::Unit)[..100].to_vec();
    call.complete(id, Ok(short)).unwrap();
    assert!(matches!(call.take_reply(), Some(Reply::Called(Err(_)))));
    let mut call = carrier.start_local_call("lookup", &Value::list(vec![]).to_bytes());
    let id = call.take_requests()[0].id;
    let scan = vec![Value::NONE, Value::list(vec![]), place(7), place(0)];
    call.complete(id, Ok(framed(&[&photo], Value::record(scan))))
        .unwrap();
    assert!(matches!(call.take_reply(), Some(Reply::Called(Err(_)))));
}

#[test]
fn a_failed_call_leaves_no_arrays_for_the_next_one() {
    let tmp = fixture(&[(
        "one",
        "module:\n  async scan(pages: bytes[], size: number) -> string\n  async name() -> string\n",
    )]);
    let app = tmp.path();
    let source = r#"
import {scan, name} from "local/one";
export async function lookup(): Promise<string> {
    const page = new Uint8Array([42]);
    const bad = {toJSON() { throw Error("cannot serialize"); }};
    for (const options of [
        {pages: [page, null as any], size: 1},
        {pages: [page], size: bad as any},
        {pages: [page], size: NaN},
        {pages: [page], size: 1, toJSON() { return undefined; }},
    ]) {
        try { await scan(options); return "accepted"; }
        catch { await name(); }
    }
    return "done";
}
"#;
    fs::write(app.join("app.ts"), source).unwrap();
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    let code = compile_to_ibc(&bundle(app, &plan).unwrap()).unwrap();
    let carrier = IbexAppCarrier::from_plan(plan, code, Default::default())
        .unwrap()
        .with_local_arrays();
    let empty = Value::list(vec![]).to_bytes();
    let mut call = carrier.start_local_call("lookup", &empty);
    for cause in ["bytes", "serialization", "validation", "missing JSON"] {
        let [request] = &call.take_requests()[..] else {
            panic!("expected name, got {:?}", call.take_reply());
        };
        assert_eq!(request.operation, "name");
        assert_eq!(request.args, empty, "{cause}");
        call.complete(request.id, Ok(Value::str("plain").to_bytes()))
            .unwrap();
    }
    assert_eq!(
        call.take_reply(),
        Some(Reply::Called(Ok(Value::str("done").to_bytes())))
    );
}

#[test]
fn type_only_import_has_no_runtime_bridge() {
    let tmp = fixture(&[(
        "one",
        "type Code = {value: string}\nmodule:\n  async echo() -> Code\n",
    )]);
    let app = tmp.path();
    fs::write(
        app.join("app.ts"),
        r#"
export type * from "local/one";
import type {Code} from "local/one";
export function lookup(): string {
    const code: Code = {value:"ok"};
    return code.value;
}
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    assert_eq!(plan.modules.len(), 0);
    let bundle = bundle(app, &plan).unwrap();
    assert_eq!(bundle.manifest.exports, ["lookup"]);
    assert!(bundle
        .manifest
        .modules
        .iter()
        .all(|m| !m.path.contains("local/")));
}

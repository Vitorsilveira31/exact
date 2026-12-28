use exact_js_ibex_compile::{compile_bundle, BundleInput};
use exact_linux_api::{encode, script, MotionWindow, Payload, Provider};

/// The bytecode of an app.ts whose function `name` sends a request.
pub(super) fn sends(name: &str) -> Vec<u8> {
    let source = format!(
        "import {{ fetch }} from \"exact:http\";
function {name}(word) {{ fetch(\"https://a.test/\" + word); return 6; }}
export {{ {name} }};"
    );
    let range = source.rfind("export {").unwrap()..source.len();
    let names = [(name.to_owned(), name.to_owned())];
    let input = BundleInput::admit(&source, range.clone(), &names).unwrap();
    let module = compile_bundle("app.bundle.mjs", &input.with_http(), Some(range)).unwrap();
    module
        .with_fetch_grants(&["net.fetch https://a.test".into()])
        .bytes
}

#[test]
fn seeded_only_an_app_that_sends_gets_the_presenter_with_a_client() {
    let (dir, plan) = super::app("web-fixture/data");
    script::describe(&dir, &plan, false, sends("other")).unwrap_err();
    let mut product = script::describe(&dir, &plan, false, sends("countLetters")).unwrap();
    let provider = product.provider(&plan);
    assert_eq!(provider, Provider::ScriptHttp);
    assert_eq!(provider.runner(), "exact-linux-script-http");
    assert_eq!(provider.base(), Provider::Script);
    let moving = Provider::MotionWindow(MotionWindow::ScriptHttp);
    assert_eq!(moving.runner(), "exact-linux-script-http-motion");
    assert_eq!(moving.base(), Provider::Script);
    let package = encode(&product, &plan).unwrap();
    script::decode_sending::<false>(&package, provider).unwrap();
    assert!(script::decode_for(&package, Provider::Script).is_err());
    product.payload = Some(Payload::Script(sends("other")));
    let changed = encode(&product, &plan).unwrap();
    assert!(script::decode_sending::<false>(&changed, provider).is_err());
    product.payload = Some(Payload::Script(Vec::new()));
    assert_eq!(product.provider(&plan), Provider::Script);
}

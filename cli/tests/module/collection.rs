//! Package calls of an app that keeps records in a collection.
use std::fs;

const TESTS: &str = r#"test "answered":
  answer call "getCurrentPosition" with {"status":"located","coords":{"latitude":37.5,"longitude":-122.25,"accuracy":80}}
  tap "find"
  tap "ask"
  expect text "place" == "Near 37.5"
  expect text "asked" == "located 1"
test "unanswered from app.ts":
  tap "find"
test "unanswered from Contract":
  tap "ask"
"#;

/// The collection is what selects the other engine, so each target runs with it and without.
#[test]
fn a_collection_leaves_package_calls_to_the_test() {
    if exact_js_ts_build::Tools::resolve().is_err() {
        return;
    }
    let collection = "type Note = { id: string, title: string }\ncollection notes: Note key id origin:\n  order (id)\n";
    let list = "      list virtualized=true height=96 estimated-item-height=48:\n        for n in notes:\n          row height=48:\n            text n.title\n";
    for (collection, list) in [("", ""), (collection, list)] {
        let tmp = tempfile::tempdir().unwrap();
        let app = tmp.path();
        let write = |name: &str, text: &str| fs::write(app.join(name), text).unwrap();
        write(
            "app.json",
            r#"{"app":{"id":"example.near","name":"Near"},"packages":["@exact/location"],"grants":["geolocation"],
"apple":{"permissions":{"NSLocationWhenInUseUsageDescription":"Shows what is near you."}},
"permissions":{"android.permission.ACCESS_COARSE_LOCATION":"Shows what is near you."}}"#,
        );
        write(
            "app.ts",
            r#"import { getCurrentPosition } from "@exact/location"
export async function near(label: string): Promise<{ text: string }> {
  const place = await getCurrentPosition()
  return { text: place.coords !== undefined ? `${label} ${place.coords.latitude}` : place.status }
}
"#,
        );
        let source = r#"use { getCurrentPosition, GeolocationResult } from "@exact/location"
type Found = { text: string }
COLLECTIONcomponent App:
  state answers = 0
  mutation place as shape Found
  mutation direct as shape GeolocationResult then answered
  action find:
    send place = near("Near")
  action ask:
    send direct = getCurrentPosition()
  action answered:
    answers = answers + 1
  view:
    column:
      button "Find me" press=find testId="find"
      button "Ask" press=ask testId="ask"
      text (match place { case some(p) => p.text, case none => "waiting" }) testId="place"
      text (match direct { case some(d) => `${d.status} ${answers}`, case none => "waiting" }) testId="asked"
"#;
        let source = source.replacen("COLLECTION", collection, 1) + list;
        write("app.contract", &source);
        write("app.test.contract", TESTS);
        for target in [&[][..], &["--target", "web"]] {
            let args = ["test"].iter().chain(target).map(|arg| arg.to_string());
            let out = exact_cli::run(&args.collect::<Vec<_>>(), app);
            let failures = |test: usize| &out.result["tests"][test]["failures"];
            let missing =
                "No double for \"getCurrentPosition\". Add an answer call or fail call step.";
            let context = format!("{target:?} {collection:?}: {:?}", out.findings);
            assert_eq!(failures(0), &serde_json::json!([]), "{context}");
            for test in [1, 2] {
                assert_eq!(failures(test), &serde_json::json!([missing]), "{context}");
            }
        }
    }
}

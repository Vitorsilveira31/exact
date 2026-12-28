use super::*;

#[test]
fn an_app_links_only_the_clipboard_calls_that_it_makes() {
    let fixture = root().join("modules/packages/clipboard/tests/paste");
    let source = fs::read_to_string(fixture.join("app.contract")).unwrap();
    assert_eq!(source.matches("send pasted = readText()").count(), 2);
    let writes = source.replace("send pasted = readText()", "writeText(text=\"copied\")");
    let asks = format!(
        r#"use hasProbableWebURL from "{}"
component App:
  mutation linked as shape bool
  action menu:
    send linked = hasProbableWebURL()
  view:
    button "Import" press=menu
"#,
        local::clipboard::PACKAGE_ID
    );
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    let compile = |source: &str, target: Target| {
        fs::write(&entry, source).unwrap();
        let compiled = contract::compile_path_ported_for_target(&entry, target.as_str()).unwrap();
        let contract::PortCompiled::Ordinary(plan, _) = compiled else {
            panic!("expected an ordinary app")
        };
        plan
    };
    for target in [Target::Ios, Target::Macos] {
        let manifest = app.path().join("app.json");
        fs::copy(fixture.join("app.json"), &manifest).unwrap();
        let (writer, plan) = (compile(&writes, target), compile(&source, target));
        for plan in [&writer, &plan] {
            assert!(exact_core_plan::clipboard_writer_required(plan));
        }
        assert!(!resolve(&writer, app.path(), target).unwrap().selected());
        let packages = resolve(&plan, app.path(), target).unwrap();
        let [reader] = &packages.providers[..] else {
            panic!("expected one provider")
        };
        let files = |reader: &Provider| -> Vec<_> {
            let names = reader.sources.iter().map(|path| path.file_name().unwrap());
            names
                .map(|name| name.to_str().unwrap().to_owned())
                .collect()
        };
        assert_eq!(files(reader), ["Module.swift", "ReadText.swift"]);
        // The generated interface leaves the writes to the host.
        assert!(reader.bindings.contains("readText") && !reader.bindings.contains("writeText"));

        let detector = resolve(&compile(&asks, target), app.path(), target).unwrap();
        let [detector] = &detector.providers[..] else {
            panic!("expected one provider")
        };
        assert_eq!(files(detector), ["Module.swift", "WebURL.swift"]);
        assert!(!detector.bindings.contains("readText"));

        let granted = fs::read_to_string(&manifest).unwrap();
        fs::write(&manifest, granted.replace(r#""clipboard.read", "#, "")).unwrap();
        assert!(resolve(&writer, app.path(), target).is_ok());
        let refusal = resolve(&plan, app.path(), target).err().unwrap();
        assert!(refusal.contains("clipboard.read"), "{refusal}");
    }
    // An app with collections has no Swift that answers a call.
    fs::copy(fixture.join("app.json"), app.path().join("app.json")).unwrap();
    let (writer, plan) = (compile(&writes, Target::Ios), compile(&source, Target::Ios));
    let refuses_the_read = |plan| {
        let refusals = crate::admit_ios_plan(plan, app.path(), true).unwrap_err();
        refusals.iter().any(|r| r.message.contains("readText"))
    };
    assert!(refuses_the_read(&plan) && !refuses_the_read(&writer));
}

#[test]
fn each_clipboard_write_links_only_its_own_files() {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    fs::copy(
        root().join("modules/packages/clipboard/tests/copy/app.json"),
        app.path().join("app.json"),
    )
    .unwrap();
    let write = ["Module.swift", "Write.swift"];
    for (name, call, own, sanitizes) in [
        ("writeText", r#"writeText(text="a")"#, None, false),
        (
            "writeText",
            r#"writeText(text="a", localOnly=true)"#,
            Some(vec!["WriteText.swift"]),
            false,
        ),
        (
            "writeHtml",
            r#"send copied = writeHtml(html="<b>a</b>")"#,
            Some(vec!["Sanitizer.swift", "WriteHtml.swift"]),
            true,
        ),
        (
            "writeUrl",
            r#"writeUrl(url="https://example.org")"#,
            Some(vec!["Address.swift", "WriteUrl.swift"]),
            false,
        ),
    ] {
        let source = format!(
            r#"use {name} from "{}"
component App:
  mutation copied as shape string
  action copy:
    {call}
  view:
    button "Copy" press=copy
"#,
            local::clipboard::PACKAGE_ID
        );
        fs::write(&entry, source).unwrap();
        for target in [Target::Ios, Target::Macos] {
            let compiled =
                contract::compile_path_ported_for_target(&entry, target.as_str()).unwrap();
            let contract::PortCompiled::Ordinary(plan, _) = compiled else {
                panic!("expected an ordinary app")
            };
            assert_eq!(writes_clipboard_html(&plan), sanitizes, "{call}");
            // The host writes a text without options itself.
            assert_eq!(
                exact_core_plan::clipboard_writer_required(&plan),
                own.is_none(),
                "{call}"
            );
            let packages = resolve(&plan, app.path(), target).unwrap();
            let linked = packages.providers.iter().flat_map(|provider| {
                let names = provider
                    .sources
                    .iter()
                    .map(|path| path.file_name().unwrap());
                names.map(|name| name.to_str().unwrap())
            });
            let linked: BTreeSet<_> = linked.collect();
            let expected = own.iter().flatten().copied();
            let expected: BTreeSet<_> = match own {
                Some(_) => expected.chain(write).collect(),
                None => expected.collect(),
            };
            assert_eq!(linked, expected, "{call} on {}", target.as_str());
        }
    }
}

#[test]
fn ordered_items_link_only_on_apple() {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    fs::copy(
        root().join("modules/packages/clipboard/tests/copy/app.json"),
        app.path().join("app.json"),
    )
    .unwrap();
    fs::write(
        &entry,
        format!(
            r#"use writeItems, ClipboardItem from "{}"
component App:
  state items: ClipboardItem[] = []
  mutation copied as shape bool
  action copy:
    send copied = writeItems(items=items)
  view:
    button "Copy" press=copy
"#,
            local::clipboard::PACKAGE_ID
        ),
    )
    .unwrap();
    for target in [Target::Ios, Target::Macos] {
        let compiled = contract::compile_path_ported_for_target(&entry, target.as_str()).unwrap();
        let contract::PortCompiled::Ordinary(plan, _) = compiled else {
            panic!()
        };
        let packages = resolve(&plan, app.path(), target).unwrap();
        let [provider] = &packages.providers[..] else {
            panic!()
        };
        assert_eq!(provider.sources.len(), 2);
        assert!(provider.sources[0].ends_with("ClipboardItems.swift"));
        assert!(provider.sources[1].ends_with("Write.swift"));
    }
    for target in ["linux", "android", "windows", "web"] {
        let error = contract::compile_path_ported_for_target(&entry, target)
            .and_then(|compiled| {
                let contract::PortCompiled::Ordinary(plan, map) = compiled else {
                    panic!()
                };
                contract::check_plan_target(&plan, target, Some(&map), &entry)
            })
            .unwrap_err();
        let reason = format!("{error:?}");
        assert!(
            reason.contains("writeItems") && reason.contains("copyText"),
            "{reason}"
        );
    }
}

#[test]
#[ignore = "needs the macOS and iOS simulator SDKs"]
fn clipboard_item_calls_check_bounds_and_compile_with_text_and_html() {
    use std::process::Command;
    let app = tempfile::tempdir().unwrap();
    let package = root().join("modules/packages/clipboard");
    let entry = app.path().join("app.contract");
    fs::copy(
        package.join("tests/paste/app.json"),
        app.path().join("app.json"),
    )
    .unwrap();
    let api = root().join("modules/apple-runtime");
    for (target, sdk, triple) in [
        (
            Target::Ios,
            "iphonesimulator",
            "arm64-apple-ios17.0-simulator",
        ),
        (Target::Macos, "macosx", "arm64-apple-macos14.0"),
    ] {
        let out = app.path().join(sdk);
        fs::create_dir(&out).unwrap();
        let swift = || {
            let mut cmd = Command::new("xcrun");
            cmd.current_dir(&out)
                .args([
                    "--sdk",
                    sdk,
                    "swiftc",
                    "-target",
                    triple,
                    "-swift-version",
                    "6",
                ])
                .args(["-parse-as-library", "-warnings-as-errors", "-I", ".", "-I"])
                .arg(package.join("swift/include"));
            cmd
        };
        for (module, files) in [
            ("ExactModules", &["ExactModules.swift"][..]),
            (
                "ExactAppModules",
                &["ExactAppModules.swift", "ExactSDK.swift"][..],
            ),
        ] {
            assert!(swift()
                .args([
                    "-emit-library",
                    "-static",
                    "-emit-module",
                    "-module-name",
                    module
                ])
                .args(files.iter().map(|file| api.join(file)))
                .status()
                .unwrap()
                .success());
        }
        let package_id = local::clipboard::PACKAGE_ID;
        let select = |other: &str| {
            fs::write(&entry, format!(r#"use writeItems, ClipboardItem, readText, ClipboardText, writeHtml, writeText from "{package_id}"
component App:
  state items: ClipboardItem[] = []
  mutation copied as shape bool
  mutation pasted as shape ClipboardText
  mutation html as shape string
  action copy:
    send copied = writeItems(items=items)
{other}
  view:
    button "Copy" press=copy
"#)).unwrap();
            let contract::PortCompiled::Ordinary(plan, _) =
                contract::compile_path_ported_for_target(&entry, target.as_str()).unwrap()
            else {
                panic!()
            };
            let packages = resolve(&plan, app.path(), target).unwrap();
            let [provider] = &packages.providers[..] else {
                panic!()
            };
            fs::write(out.join("Calls.swift"), &provider.bindings).unwrap();
            let mut cmd = swift();
            cmd.args(&provider.sources).arg("Calls.swift");
            cmd
        };
        let mut mixed = select(
            r#"    send pasted = readText()
    send html = writeHtml(html="<b>a</b>")
    writeText(text="b", localOnly=true)"#,
        );
        assert!(mixed
            .args(["-emit-library", "-static", "-o", "libMixed.a"])
            .status()
            .unwrap()
            .success());
        if target == Target::Macos {
            check_call_context(&out, swift());
            fs::write(out.join("Boundary.swift"), r#"
import Foundation
import ExactAppModules
import ExactModules
@main struct Boundary {
  @MainActor static func main() async throws {
    let writer = ExactClipboardModule(context: ExactModuleContext())
    let call = CallContext(sessionId: 1, generation: 1, owner: 1, requestId: 1,
      origin: .userGesture, userActivation: true, foreground: true)
    for (count, bytes) in [(257, 1), (1, 1048577)] {
      let card = ClipboardItem(text: "a", type: "x-exact/card", data: String(repeating: "a", count: bytes))
      let input = try JSONEncoder().encode(["items": Array(repeating: card, count: count)])
      do {
        _ = try await ExactClipboardInvoke(writer, "writeItems", call, input)
        fatalError("Oversized call succeeded")
      } catch ModuleCallError.invalidArgument {}
    }
  }
}
"#).unwrap();
            assert!(select("")
                .args([
                    "Boundary.swift",
                    "libExactAppModules.a",
                    "libExactModules.a",
                    "-o",
                    "bounds"
                ])
                .status()
                .unwrap()
                .success());
            assert!(Command::new(out.join("bounds")).status().unwrap().success());
        }
    }
}

#[test]
fn clipboard_png_from_typescript_links_the_sanitizer_without_the_command_writer() {
    let app = root().join("modules/packages/clipboard/tests/picture");
    let source = app.join("app.contract");
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&source, "ios").unwrap()
    else {
        panic!("expected an ordinary app")
    };
    let packages = resolve(&plan, &app, Target::Ios).unwrap();
    let [provider] = &packages.providers[..] else {
        panic!("expected one clipboard provider")
    };
    let files: BTreeSet<_> = provider
        .sources
        .iter()
        .map(|p| p.file_name().unwrap().to_str().unwrap())
        .collect();
    assert_eq!(
        files,
        BTreeSet::from(["Module.swift", "Sanitizer.swift", "WritePng.swift"])
    );
    assert!(provider.bindings.contains("writePng"));
    assert!(!provider
        .bindings
        .contains("transcode(bytes, toProvider: true)"));
    assert!(!provider.bindings.contains("writeHtml"));
    let mut product = crate::build::core_product::Selected::default();
    let manifest = serde_json::from_slice(&fs::read(app.join("app.json")).unwrap()).unwrap();
    product
        .select_app_providers(&plan, &manifest, true)
        .unwrap();
    assert!(product.config.clipboard_html);
    assert!(!product.config.clipboard_writer);
}

fn check_call_context(out: &Path, mut swift: std::process::Command) {
    let mut schema = exact_pkg_clipboard::schema();
    schema.streams.clear();
    schema
        .operations
        .retain(|op| matches!(op.name.as_str(), "hasProbableWebURL" | "readText"));
    let mut background = schema
        .operations
        .iter()
        .find(|op| op.name == "hasProbableWebURL")
        .unwrap()
        .clone();
    background.name = "cached".into();
    background.requires_foreground = false;
    schema.operations.push(background);
    let slices = schema
        .slices
        .iter()
        .map(|slice| slice.name.as_str())
        .collect::<Vec<_>>();
    let mut probe = String::from("import Foundation\nimport ExactAppModules\n");
    for file in codegen::generate_swift6_package(&schema, &slices, "ExactModules").unwrap() {
        probe.push_str(&file.content);
    }
    crate::build::native_views::calls::adapter(&schema, "ExactClipboard", "Probe", &mut probe);
    probe.push_str(r#"
final class Probe: ExactModule {
  var calls = 0
  func hasProbableWebURL(context: CallContext, args: ExactClipboard_HasProbableWebURLArgs) async throws -> Bool {
    calls += 1
    return true
  }
  func cached(context: CallContext, args: ExactClipboard_CachedArgs) async throws -> Bool {
    calls += 1
    return true
  }
  func readText(context: CallContext, args: ExactClipboard_ReadTextArgs) async throws -> ClipboardText {
    calls += 1
    return ClipboardText(text: nil)
  }
}
@main struct Check {
  @MainActor static func main() async throws {
    let probe = Probe(context: ExactModuleContext())
    @MainActor func check(_ name: String, _ foreground: Bool, _ press: Bool, _ allowed: Bool) async throws {
      let before = probe.calls
      let call = CallContext(sessionId: 1, generation: 1, owner: 1, requestId: 1,
        origin: press ? .userGesture : .app, userActivation: press, foreground: foreground)
      do {
        _ = try await ExactClipboardInvoke(probe, name, call, Data("{}".utf8))
        precondition(allowed, name)
      } catch ModuleCallError.declaredRefusal { precondition(!allowed, name) }
      precondition(probe.calls == before + (allowed ? 1 : 0), name)
    }
    try await check("hasProbableWebURL", false, false, false)
    try await check("hasProbableWebURL", true, false, true)
    try await check("readText", true, false, false)
    try await check("readText", false, true, false)
    try await check("readText", true, true, true)
    try await check("cached", false, false, true)
  }
}
"#);
    fs::write(out.join("Probe.swift"), probe).unwrap();
    assert!(swift
        .args([
            "Probe.swift",
            "libExactAppModules.a",
            "libExactModules.a",
            "-o",
            "probe"
        ])
        .status()
        .unwrap()
        .success());
    assert!(std::process::Command::new(out.join("probe"))
        .status()
        .unwrap()
        .success());
}

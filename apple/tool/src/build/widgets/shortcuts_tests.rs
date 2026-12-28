use super::*;

#[test]
fn swift_conformance_selects_one_shortcut_provider() -> Result<()> {
    let temp = tempfile::tempdir()?;
    let out = temp.path();
    let source = out.join("Editor.swift");
    let files = [source.clone()];
    let providers = [("Editor", files.as_slice()), ("Other", files.as_slice())];
    let select = || shortcut_provider(out, providers);
    let values = out.join("Editor.swiftconstvalues");
    fs::write(&values, r#"[{"conformances":["AppIntents.AppIntent"]}]"#)?;
    assert!(select()?.is_none());
    let provider = r#"[{"conformances":["AppIntents.AppShortcutsProvider"]}]"#;
    fs::write(&values, provider)?;
    assert_eq!(select()?, Some(providers[0]));
    let one: Value = serde_json::from_str(provider)?;
    fs::write(&values, json!([one[0], one[0]]).to_string())?;
    let error = select().unwrap_err().to_string();
    assert_eq!(error.matches("Editor").count(), 1, "{error}");
    assert!(error.contains("Combine"), "{error}");

    fs::write(&values, provider)?;
    fs::write(out.join("Other.swiftconstvalues"), provider)?;
    let error = select().unwrap_err().to_string();
    assert!(
        error.contains("Editor") && error.contains("Other"),
        "{error}"
    );

    // Removing the declaration must also retire the previous compiler output.
    fs::write(&source, "struct Editor {}")?;
    let mut flags = Vec::new();
    collect_shortcuts(out, "Editor", &files, &mut flags)?;
    assert!(flags.is_empty());
    assert_eq!(select()?, Some(providers[1]));
    Ok(())
}

fn dictation() -> Result<tempfile::TempDir> {
    let app = tempfile::tempdir()?;
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"use openEditor from "local/dictation"
component App:
  mutation answer as shape string
  action open:
    send answer = openEditor()
  view:
    button "Open" press=open
"#,
    )?;
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"org.example.dictation","name":"Dictation"},"packages":["local/dictation"],"host":{"ios":{"minimumOS":"18.0"}}}"#,
    )?;
    let package = app.path().join("modules/dictation");
    let ios = package.join("ios");
    fs::create_dir_all(&ios)?;
    fs::write(
        package.join("module.contract"),
        "module:\n  async openEditor() -> string\n",
    )?;
    fs::write(
        ios.join("Dictation.swift"),
        r#"import ExactAppModules
import struct ExactModules.CallContext

final class DictationModule: ExactModule {
  func openEditor(context: CallContext, args: LocalDictation_OpenEditorArgs) async throws -> String {
    "Editor"
  }
}
"#,
    )?;
    Ok(app)
}

#[test]
fn generated_intents_conflict_at_admission() -> Result<()> {
    let app = dictation()?;
    let dir = app.path();
    let provider = dir.join("modules/dictation/ios/Shortcuts.swift");
    let mut manifest = contract::Manifest::read(dir)?;
    manifest.json["widgets"] = json!([{
        "kind":"card","component":"Card","props":"Props","refresh":"card",
        "families":["systemSmall"],"preview":{"title":"Plan"},
        "configuration":{"title":"Plan","parameters":[{
            "name":"choice","type":"enum","title":"Choice","default":"one",
            "values":[{"value":"one","title":"One"},{"value":"two","title":"Two"}]
        }]}
    }]);
    fs::write(dir.join("app.json"), manifest.json.to_string())?;
    let source = dir.join("app.contract");
    let text = fs::read_to_string(&source)?.replace(
        "component App:",
        r#"type Props = { title: string }
type Entry = { date: number, props: Props }
type Options = { choice: string }
type Placement = { family: string, choice: string }
type Placed = { readAt: number?, placements: Placement[] }
component App:
  resource placed = placedWidgets(kind="card") as shape Placed
  derive card = [Entry(date=0, props=Props(title="Plan"))]"#,
    );
    fs::write(
        source,
        text + "component Card:\n  inject:\n    snapshot_configuration: Options\n  props:\n    title: string\n  view:\n    text title + snapshot_configuration.choice\n",
    )?;
    let admit = || {
        account_origin::tests::admit_origin(
            dir,
            &manifest,
            BuildAction::LinkPath {
                core: true,
                out: None,
            },
            Options::development(true),
            false,
        )
    };
    let comment = "/*\nstruct Sample: AppShortcutsProvider {}\n*/\n";
    fs::write(&provider, comment)?;
    admit()?;
    fs::write(
        &provider,
        format!(
            "{comment}import AppIntents\nstruct Shortcuts:\n  AppIntents.AppShortcutsProvider {{}}"
        ),
    )?;
    let compiled =
        contract::compile_path_ported_for_target(&dir.join("app.contract"), "ios").unwrap();
    let contract::PortCompiled::Ordinary(plan, _) = compiled else {
        panic!("expected ordinary plan");
    };
    let refusals = crate::admit::admit_ios_plan(&plan, dir, false).unwrap_err();
    let error = admit()
        .err()
        .expect("admitted conflicting intents")
        .to_string();
    assert!(
        refusals.iter().any(|r| error.contains(&r.message)),
        "{refusals:?}"
    );
    assert!(
        error.contains("LocalDictation") && error.contains("placedWidgets"),
        "{error}"
    );
    Ok(())
}

#[cfg(target_os = "macos")]
fn write_provider(ios: &Path, verb: &str) -> Result<()> {
    fs::write(
        ios.join("Intent.swift"),
        r#"import AppIntents

struct OpenDictation: AppIntent {
  static let title: LocalizedStringResource = "Open Dictation"
  static let openAppWhenRun = true

  func perform() async throws -> some IntentResult { .result() }
}
"#,
    )?;
    fs::write(
        ios.join("Shortcuts.swift"),
        format!(
            r#"import AppIntents

struct DictationShortcuts: AppShortcutsProvider {{
  static nonisolated var appShortcuts: [AppShortcut] {{
    AppShortcut(
      intent: OpenDictation(),
      phrases: ["{verb} with \(.applicationName)", "Dictate in \(.applicationName)"],
      shortTitle: "Open Dictation", systemImageName: "mic")
  }}
}}
"#
        ),
    )?;
    Ok(())
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "links a standalone iOS app twice with Xcode"]
fn linked_provider_refreshes_shortcut_phrases() -> Result<()> {
    let app = dictation()?;
    let source = app.path().join("app.contract");
    let ios = app.path().join("modules/dictation/ios");
    for verb in ["Start", "Begin"] {
        write_provider(&ios, verb)?;
        let product = build_path(Options::release(true), "dictation", &source, true)?;
        let path = product
            .bundle
            .join("Metadata.appintents/extract.actionsdata");
        assert!(path.is_file(), "missing {}", path.display());
        let data: Value = serde_json::from_slice(&fs::read(path)?)?;
        let action = &data["actions"]["OpenDictation"];
        assert_eq!(
            action["fullyQualifiedTypeName"],
            "LocalDictation.OpenDictation"
        );
        assert_eq!(action["openAppWhenRun"], true);
        let shortcut = &data["autoShortcuts"][0];
        assert_eq!(shortcut["actionIdentifier"], "OpenDictation");
        let phrases = shortcut["phraseTemplates"].as_array().unwrap();
        assert_eq!(phrases.len(), 2);
        assert_eq!(
            phrases[0]["key"],
            format!("{verb} with ${{applicationName}}")
        );
        assert_eq!(phrases[1]["key"], "Dictate in ${applicationName}");
    }
    Ok(())
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and extracts the same provider in two directories with Xcode"]
fn cached_shortcuts_follow_relative_outputs() -> Result<()> {
    let temp = tempfile::tempdir_in(".")?;
    let dir = Path::new(temp.path().file_name().unwrap());
    write_provider(dir, "Start")?;
    let files = [dir.join("Intent.swift"), dir.join("Shortcuts.swift")];
    let sdk = run(
        "xcrun",
        &strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]),
    )?;
    let triple = swift_link::triple(true, "18.0");
    let cache = native_views::reuse::cache_flags(&std::path::absolute(dir)?)?;
    let module = "LocalDictation";
    for name in ["first", "second"] {
        let out = dir.join(name);
        fs::create_dir(&out)?;
        let binary = out.join("Dictation.dylib");
        let mut args =
            swift_link::module_command(module, "6", &sdk, &triple, cache.iter().cloned());
        collect_shortcuts(&out, module, &files, &mut args)?;
        args.extend(files.iter().map(|f| f.display().to_string()));
        args.extend(strings(&[
            "-emit-library",
            "-o",
            &binary.display().to_string(),
        ]));
        crate::run_swift_in(Path::new("."), &args, dir)?;
        assert!(shortcut_provider(&out, [(module, files.as_slice())])?.is_some());
        IntentTarget {
            out: &out,
            sdk: &sdk,
            minimum_os: "18.0",
            triple: &triple,
            bundle: &out,
            executable: Some(&binary),
        }
        .write(module, module, &files)?;
        let data: Value = serde_json::from_slice(&fs::read(
            out.join("Metadata.appintents/extract.actionsdata"),
        )?)?;
        assert_eq!(
            data["autoShortcuts"][0]["phraseTemplates"]
                .as_array()
                .unwrap()
                .len(),
            2
        );
    }
    Ok(())
}

#[test]
fn existing_metadata_survives_a_shortcut_conflict() -> Result<()> {
    let app = tempfile::tempdir()?;
    let metadata = app.path().join("Metadata.appintents");
    fs::create_dir(&metadata)?;
    let actions = metadata.join("extract.actionsdata");
    fs::write(&actions, "existing")?;
    let error = write_shortcuts(app.path(), "Editor", || {
        fs::write(&actions, "{}")?;
        Ok(())
    })
    .unwrap_err();
    assert_eq!(fs::read_to_string(actions)?, "existing");
    assert!(error.to_string().contains("Editor"), "{error}");
    Ok(())
}

#[test]
fn empty_shortcuts_are_refused() -> Result<()> {
    let app = tempfile::tempdir()?;
    let error = write_shortcuts(app.path(), "Editor", || {
        let metadata = app.path().join("Metadata.appintents");
        fs::create_dir(&metadata)?;
        fs::write(
            metadata.join("extract.actionsdata"),
            r#"{"autoShortcuts":[]}"#,
        )?;
        Ok(())
    })
    .unwrap_err();
    assert!(
        error
            .to_string()
            .contains("No App Shortcuts extracted for Editor"),
        "{error}"
    );
    Ok(())
}

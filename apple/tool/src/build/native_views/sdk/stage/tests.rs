use super::*;
use serde_json::json;

#[test]
fn seeded_simulator_library_needs_no_external_build_or_embedding_steps() {
    let manifest = json!({
        "cxxLanguageStandard": "c++17",
        "dependencies": [],
        "products": [{"name":"MeterKit", "type":{"library":["automatic"]}}],
        "targets": [{"name":"MeterKit","type":"regular","resources":[],"settings":[
            {"tool":"cxx","kind":{"define":{"_0":"FAST"}}},
            {"tool":"cxx","kind":{"headerSearchPath":{"_0":"lib/include"}}},
            {"tool":"linker","kind":{"linkedLibrary":{"_0":"c++"}}},
        ],"exclude":[],"publicHeadersPath":"include"}]
    });
    let read = |manifest: &Value, name| library_manifest(manifest.clone(), name);
    let digest = read(&manifest, Some("MeterKit")).unwrap();
    let mut changed = manifest.clone();
    changed["cxxLanguageStandard"] = json!("c++20");
    assert_ne!(read(&changed, None).unwrap(), digest);
    let refused = read(&manifest, Some("Other")).unwrap_err();
    assert_eq!(refused, "Other is not its only product");
    let plain = r#"product "MeterKit" is not a plain static library"#;
    for (name, value) in [
        ("settings", json!([{"tool":"swift"}])),
        ("type", json!({"library":["dynamic"]})),
        ("type", json!({"executable":null})),
    ] {
        let mut changed = manifest.clone();
        changed["products"][0][name] = value;
        assert_eq!(read(&changed, None).unwrap_err(), plain);
    }
    let setting = |kind: &str, value: Value| json!([{"tool":"cxx","kind":{kind:{"_0":value}}}]);
    for (name, value, why) in [
        ("type", json!("binary"), r#"the type "binary""#),
        ("type", json!("macro"), r#"the type "macro""#),
        ("resources", json!([{"path":"Media"}]), "resources"),
        (
            "settings",
            setting("unsafeFlags", json!(["-I/opt"])),
            "the setting unsafeFlags",
        ),
        (
            "settings",
            setting("headerSearchPath", json!("../../../Shared")),
            "the setting headerSearchPath",
        ),
        (
            "publicHeadersPath",
            json!("../include"),
            "headers outside its folder",
        ),
        ("exclude", json!(["README.md"]), "exclusions"),
        ("path", json!("../Other"), "a path of its own"),
        ("sources", json!([".hidden.swift"]), "a list of its sources"),
        (
            "pluginUsages",
            json!([{"plugin":["Generate","tools"]}]),
            "a build plugin",
        ),
    ] {
        let mut changed = manifest.clone();
        changed["targets"][0][name] = value;
        let refused = read(&changed, None).unwrap_err();
        assert_eq!(refused, format!(r#"target "MeterKit" has {why}"#));
    }
}

#[test]
fn a_library_depends_on_pinned_packages_and_on_folders_of_the_app() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path().canonicalize().unwrap();
    let lock = root.join("Package.resolved");
    let read = |root: &Path, dependencies| {
        let mut manifest = json!({ "dependencies": dependencies });
        let folders = local_packages(&mut manifest, root, &lock)?;
        Ok::<_, String>((folders, manifest["dependencies"].take()))
    };
    let package = root.join("Packages/Lexicon");
    fs::create_dir_all(&package).unwrap();
    let local = |path: &Path| json!([{"fileSystem":[{"identity":"lexicon","path":path}]}]);
    let folder = PathBuf::from("Packages/Lexicon");
    assert_eq!(
        read(&root, local(&package)),
        Ok((vec![folder.clone()], local(&folder)))
    );
    std::os::unix::fs::symlink("/usr", root.join("Shared")).unwrap();
    for (root, other) in [
        (&package, root.clone()),
        (&root, root.join("None")),
        (&root, root.join("Shared/lib")),
    ] {
        let refused = read(root, local(&other)).unwrap_err();
        assert!(refused.ends_with(" is not in the app"), "{refused}");
    }
    std::os::unix::fs::symlink("Packages", root.join("Linked")).unwrap();
    let refused = read(&root, local(&root.join("Linked/Lexicon"))).unwrap_err();
    assert!(refused.starts_with("a symbolic link leads to"), "{refused}");
    assert!(read(&root, json!([{"registry":[{"identity":"records"}]}])).is_err());
    let git = json!([{"sourceControl":[{"identity":"records"}]}]);
    assert!(read(&root, git.clone()).is_err(), "no lock");
    let revision = json!({"revision":"a1","version":"1.0.0"});
    for (last, known) in [(&revision, true), (&json!({"version":"1.0.0"}), false)] {
        let pins = json!({"pins":[{"state":revision},{"state":last}]});
        fs::write(&lock, pins.to_string()).unwrap();
        assert_eq!(read(&root, git.clone()).is_ok(), known, "{last}");
    }
}

#[test]
fn seeded_a_c_source_includes_only_copied_files_and_those_of_the_sdk() {
    let dir = tempfile::tempdir().unwrap();
    let snapshot = dir.path().canonicalize().unwrap().join("inputs");
    let target = snapshot.join("InkKit/Sources/CInk");
    fs::create_dir_all(target.join("include")).unwrap();
    fs::write(target.join("include/Score.h"), "").unwrap();
    fs::write(dir.path().join("Outside.h"), "").unwrap();
    let source = target.join("include/Score.cpp");
    let read = |text: &str| {
        fs::write(&source, text).unwrap();
        outside(&source, &snapshot)
    };
    let absolute = dir.path().join("Outside.h").display().to_string();
    for text in [
        "#include \"Score.h\"\n#include <cmath>\n",
        "  # include \"../include/Score.h\"\n",
        "#if __has_include(<version>)\n#endif\n",
        "// include \"../../../../../Outside.h\"\nint include = 1;\n",
        "#include_all \"/None.h\"\n#define include /None.h\n",
        "// Test __has_include(\"/None.h\") first.\n",
    ] {
        assert_eq!(read(text), None, "{text}");
    }
    for (text, why) in [
        (
            "#include \"../../../../../Outside.h\"\n",
            "includes ../../../../../Outside.h from outside the package",
        ),
        (
            &format!("#import <{absolute}>\n"),
            &format!("includes {absolute} from outside the package"),
        ),
        (
            "#include <../lib/None.h>\n",
            "includes ../lib/None.h from outside the package",
        ),
        (
            "#if __has_include( \"../None.h\")\n",
            "includes ../None.h from outside the package",
        ),
        (
            "/* a */ # /* b */ include /* c */ \"/None.h\"\n",
            "includes /None.h from outside the package",
        ),
        (
            "/* a\n b */ #inc\\\nlude \"/None.h\"\n",
            "includes /None.h from outside the package",
        ),
        (
            "%:include </None.h>\n",
            "includes /None.h from outside the package",
        ),
        (
            "#include SCORE_HEADER\n",
            "includes a file that a macro names",
        ),
        ("asm(\".incbin model\");", "reads a file from assembly"),
        ("const char *path = __FILE__;", "uses its own location"),
    ] {
        assert_eq!(read(text).as_deref(), Some(why), "{text}");
    }
}

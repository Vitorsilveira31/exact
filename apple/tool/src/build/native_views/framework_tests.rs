use super::*;

/// Exercise the production graph for a simulator slice.
fn link_frameworks(app_dir: &Path, bundle: &Path) -> Result<Vec<String>, String> {
    let mut graph = sdk::Graph::default();
    graph.frameworks(&app_dir.join("modules/apple"), "iphonesimulator")?;
    let mut args = Vec::new();
    graph.link(bundle, "arm64-apple-ios17.0-simulator", &mut args)?;
    Ok(args)
}

#[test]
fn swift_package_sources_stay_out_of_the_app_module() {
    let app = tempfile::tempdir().unwrap();
    let base = app.path().join("modules/apple");
    let package = base.join("SDK/Tiles");
    fs::create_dir_all(package.join("Sources")).unwrap();
    fs::write(package.join("Package.swift"), "").unwrap();
    fs::write(package.join("Sources/Tiles.swift"), "").unwrap();
    fs::write(base.join("View.swift"), "").unwrap();
    assert_eq!(
        discover_swift_sources(app.path()).unwrap(),
        [base.join("View.swift").canonicalize().unwrap()]
    );
}

#[test]
fn only_link_the_selected_sdk_and_copy_its_resources() {
    let app = tempfile::tempdir().unwrap();
    let bundle = tempfile::tempdir().unwrap();
    let base = app.path().join("modules/apple/Frameworks");
    for sdk in ["iphoneos", "iphonesimulator"] {
        let dir = base.join(sdk).join("Tiles.framework");
        fs::create_dir_all(dir.join("Tiles.bundle")).unwrap();
        fs::write(dir.join("Tiles"), b"!<arch>\n").unwrap();
        fs::write(dir.join("Tiles.bundle/icon"), sdk).unwrap();
        fs::write(dir.join("internal.swift"), "").unwrap();
    }
    assert!(discover_swift_sources(app.path()).unwrap().is_empty());
    let args = link_frameworks(app.path(), bundle.path()).unwrap();
    assert!(args.ends_with(&["-framework".into(), "Tiles".into()]));
    assert_eq!(
        fs::read_to_string(bundle.path().join("Tiles.bundle/icon")).unwrap(),
        "iphonesimulator"
    );
    let duplicate = base.join("iphonesimulator/Other.framework/Tiles.bundle");
    fs::create_dir_all(&duplicate).unwrap();
    fs::write(duplicate.parent().unwrap().join("Other"), b"!<arch>\n").unwrap();
    assert!(link_frameworks(app.path(), bundle.path()).is_err());
}

#[cfg(target_os = "macos")]
#[test]
fn versioned_archives_own_resources_only_at_their_real_version() {
    use std::os::unix::fs::symlink;
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let base = root.join("Frameworks/macosx/StaticMap.framework");
    let version = base.join("Versions/A");
    let target = root.join("Contents/Resources");
    fs::create_dir_all(version.join("Resources/Map.bundle")).unwrap();
    fs::write(version.join("Resources/Map.bundle/marker"), "map").unwrap();
    fs::write(version.join("StaticMap"), b"!<arch>\n").unwrap();
    symlink("A", base.join("Versions/Current")).unwrap();
    symlink("Versions/Current/StaticMap", base.join("StaticMap")).unwrap();
    let link = || {
        let mut graph = sdk::Graph::default();
        graph.frameworks(root, "macosx")?;
        graph.link(&target, "arm64-apple-macos14", &mut vec![])
    };
    symlink("Versions/A/Resources", base.join("Resources")).unwrap();
    assert!(link().is_err());
    fs::remove_file(base.join("Resources")).unwrap();
    symlink("Versions/Current/Resources", base.join("Resources")).unwrap();
    link().unwrap();
    assert!(target.join("Map.bundle/marker").is_file());
    assert!(!root.join("Contents/Frameworks").exists());
}

#[cfg(target_os = "macos")]
#[test]
fn sdk_rejects_an_unloadable_framework_and_embeds_only_the_requested_slice() {
    use std::process::Command;
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let framework = "modules/apple/Frameworks/iphonesimulator/Tiles.framework";
    let dir = root.join(framework);
    let bundle = root.join("Demo.app");
    fs::create_dir_all(&dir).unwrap();
    fs::write(dir.join("Info.plist"),r#"<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Tiles</string><key>CFBundleIdentifier</key><string>dev.tiles</string><key>CFBundlePackageType</key><string>FMWK</string><key>CFBundleVersion</key><string>1</string></dict></plist>"#).unwrap();
    fs::write(root.join("tiles.c"), "int tiles(void) {return 7;}").unwrap();
    let output = format!("{framework}/Tiles");
    let binary = root.join(&output);
    let xcrun = |args: &[&str]| crate::run_in(root, "xcrun", &crate::strings(args)).unwrap();
    let sim = "iphonesimulator";
    let compile = |sdk, triple, id, dependency: Option<&str>| {
        let mut args = vec!["--sdk", sdk, "clang", "-target", triple, "-dynamiclib"];
        args.extend(["-install_name", id, "-o", &output, "tiles.c"]);
        if let Some(peer) = dependency {
            args.extend(["-Xlinker", "-needed_library", "-Xlinker", peer]);
        }
        xcrun(&args);
    };
    let link = || link_frameworks(root, &bundle);
    let id = "@rpath/Tiles.framework/Tiles";
    let triple = "arm64-apple-ios17.0-simulator";
    fs::write(
        root.join("Async.swift"),
        "public func load() async { await Task.yield() }",
    )
    .unwrap();
    let mut swift_args = vec![
        "--sdk",
        sim,
        "swiftc",
        "-target",
        "arm64-apple-ios13.0-simulator",
    ];
    swift_args.extend(["-emit-library", "-Xlinker", "-install_name", "-Xlinker", id]);
    swift_args.extend(["Async.swift", "-o", &output]);
    xcrun(&swift_args);
    link().unwrap();
    fs::remove_dir_all(bundle.join("Frameworks")).unwrap();
    compile(sim, triple, "/tmp/Tiles", None);
    assert!(link().unwrap_err().ends_with(id));
    compile("iphoneos", "arm64-apple-ios17.0", id, None);
    assert!(link().unwrap_err().contains("IOSSIMULATOR"));
    compile(sim, "arm64-apple-ios26.0-simulator", id, None);
    assert!(link().unwrap_err().contains("minimum"));
    for dependency in [
        "@rpath/Peer.framework/Peer",
        "@rpath/libswift_Concurrency.dylib",
    ] {
        compile(sim, triple, dependency, None);
        fs::rename(&binary, root.join("Peer")).unwrap();
        compile(sim, triple, id, Some("Peer"));
        assert!(link().unwrap_err().contains(dependency));
    }
    compile(sim, "x86_64-apple-ios17.0-simulator", id, None);
    assert!(link().unwrap_err().contains("no arm64 slice"));
    fs::rename(&binary, root.join("intel")).unwrap();
    compile(sim, triple, id, None);
    xcrun(&["lipo", "-create", &output, "intel", "-output", &output]);
    fs::create_dir_all(dir.join("Nested.framework")).unwrap();
    assert!(link().unwrap_err().contains("Nested.framework"));
    fs::remove_dir(dir.join("Nested.framework")).unwrap();
    fs::create_dir_all(dir.join("Icons.bundle")).unwrap();
    fs::write(dir.join("Icons.bundle/label"), "marker").unwrap();
    let args = link().unwrap();
    assert!(args.iter().any(|a| a == "@executable_path/Frameworks"));
    assert!(!bundle.join("Icons.bundle").exists());
    let staged = "Demo.app/Frameworks/Tiles.framework";
    let embedded = root.join(staged);
    assert!(embedded.join("Tiles").is_file());
    assert_eq!(
        xcrun(&["lipo", "-archs", &format!("{staged}/Tiles")]),
        "arm64"
    );
    assert_eq!(
        fs::read_to_string(embedded.join("Icons.bundle/label")).unwrap(),
        "marker"
    );
    sign_frameworks(&bundle, "-", false).unwrap();
    let verify = || {
        Command::new("/usr/bin/codesign")
            .arg("--verify")
            .arg(&embedded)
            .output()
            .unwrap()
            .status
            .success()
    };
    assert!(verify());
    fs::write(embedded.join("Icons.bundle/label"), "changed").unwrap();
    assert!(!verify());
    super::super::publication::prepare_bundle(&bundle).unwrap();
    assert!(!embedded.exists());
    let watch = bundle.join("Watch/Example.app");
    fs::create_dir_all(&watch).unwrap();
    super::super::publication::prepare_bundle(&bundle).unwrap();
    assert!(!watch.exists());
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: runs the Metal compiler"]
fn a_module_and_its_shared_folder_give_the_app_one_shader_library() {
    let module = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| {
        let path = module.path().join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    };
    let metal = "#include <metal_stdlib>\nusing namespace metal;\n";
    write("ios/Dot.h", "struct Dot { float x; float y; };\n");
    write(
        "ios/Wave.metal",
        &format!("{metal}#include \"Dot.h\"\nvertex float4 wave(uint i [[vertex_id]], constant Dot *d [[buffer(0)]]) {{ return float4(d[i].x, d[i].y, 0, 1); }}\n"),
    );
    write(
        "apple/Smooth.metal",
        &format!("{metal}kernel void smoothLevel(device float *v [[buffer(0)]], uint i [[thread_position_in_grid]]) {{ v[i] *= 0.5; }}\n"),
    );
    let shade = || {
        let mut graph = sdk::Graph::default();
        graph.select(&module.path().join("ios"))?;
        graph.shade(
            module.path(),
            "iphonesimulator",
            "arm64-apple-ios17.0-simulator",
        )
    };
    shade().unwrap();
    let library = fs::read(module.path().join("default.metallib")).unwrap();
    assert!(library.starts_with(b"MTLB"));
    for name in ["wave", "smoothLevel"] {
        assert!(
            library.windows(name.len()).any(|w| w == name.as_bytes()),
            "{name}"
        );
    }
    write("ios/Wave.metal", "kernel void wave() { ink }\n");
    let refused = shade().unwrap_err();
    assert!(
        refused.contains("Wave.metal:1:22") && refused.contains("ink"),
        "{refused}"
    );
    write("notes.txt", "");
    std::os::unix::fs::symlink("../notes.txt", module.path().join("ios/Notes.txt")).unwrap();
    write("ios/Wave.metal", "");
    write("ios/._Wave.metal", "Mac OS X attributes");
    shade().unwrap();
    std::os::unix::fs::symlink("Wave.metal", module.path().join("ios/Link.metal")).unwrap();
    assert!(shade().unwrap_err().contains("symlink"));
    super::super::publication::prepare_bundle(module.path()).unwrap();
    assert!(!module.path().join("default.metallib").exists());
}

#[cfg(all(target_os = "macos", target_arch = "aarch64"))]
#[test]
#[ignore = "links Swift runtime dependencies against the Mac and iOS SDKs"]
fn span_dependency_launches_from_the_product() {
    use crate::{run, strings};
    let cwd = std::env::current_dir().unwrap();
    let temp = tempfile::tempdir_in(&cwd).unwrap();
    let root = temp.path();
    let main = root.join("main.swift");
    let dependency = root.join("Dependency.swift");
    fs::write(&dependency, "func report() { print(Span<Int>.self) }").unwrap();
    for (sdk, target) in [
        ("macosx", "arm64-apple-macos15.0"),
        ("iphonesimulator", "arm64-apple-ios17.4-simulator"),
        ("iphoneos", "arm64-apple-ios17.4"),
    ] {
        let base = root.join(sdk);
        let mac = sdk == "macosx";
        let bin = if mac {
            base.join("MacOS")
        } else {
            base.clone()
        };
        fs::create_dir_all(&bin).unwrap();
        let exe = bin.join("Read");
        let path = exe.to_str().unwrap();
        let link = |span| {
            fs::write(&main, if span { "report()" } else { "print(42)" }).unwrap();
            let relative = exe.strip_prefix(&cwd).unwrap();
            let mut args = strings(&[
                "--sdk",
                sdk,
                "swiftc",
                "-target",
                target,
                "-no-stdlib-rpath",
                "-o",
                relative.to_str().unwrap(),
                main.to_str().unwrap(),
            ]);
            if span {
                args.push(dependency.display().to_string());
            }
            if sdk == "iphonesimulator" && span {
                let start = args.len() - 2;
                exact_native_cache::swift::incremental_jobs(
                    &base,
                    &base,
                    start..args.len(),
                    &mut args,
                )
                .unwrap();
            }
            if sdk == "iphoneos" {
                args.push("-gline-tables-only".into());
            }
            if mac {
                // A symbol with this spelling does not supply a run path.
                args.extend(strings(&[
                    "-Xlinker",
                    "-U",
                    "-Xlinker",
                    "@executable_path/../Frameworks",
                ]));
            }
            link_with_runtime(&mut args, relative, |args| {
                crate::run_in(root, "xcrun", args)
            })
            .unwrap();
            run("xcrun", &strings(&["otool", "-l", path])).unwrap()
        };
        assert!(!link(false).contains("LC_RPATH"));
        assert!(!base.join("Frameworks").exists());
        let commands = link(true);
        assert!(commands.contains("@rpath/libswiftCompatibilitySpan.dylib"));
        if mac {
            run("xcrun", &strings(&["strip", "-S", "-x", path])).unwrap();
            assert_eq!(run(path, &[]).unwrap(), "Span<Int>");
        }
        let rpath = if mac {
            "@executable_path/../Frameworks"
        } else {
            "@executable_path/Frameworks"
        };
        assert!(commands.contains(rpath));
        let library = base.join("Frameworks/libswiftCompatibilitySpan.dylib");
        assert!(library.is_file());
        if sdk == "iphoneos" {
            assert!(exact_toolchain::payload::unsigned_ios_file(&library, true));
            let uuid = |file: &str| {
                run("xcrun", &strings(&["dwarfdump", "--uuid", file]))
                    .unwrap()
                    .split_whitespace()
                    .nth(1)
                    .unwrap()
                    .to_owned()
            };
            assert_eq!(uuid(path), uuid(&format!("{path}.dSYM")));
        }
        sign_frameworks(&base, "-", false).unwrap();
    }
}

#[cfg(target_os = "macos")]
#[test]
fn mac_dependencies_can_use_either_checked_alias() -> crate::Result<()> {
    use std::os::unix::fs::symlink;
    let temp = tempfile::tempdir()?;
    let root = temp.path();
    let sdk = root.join("Frameworks/macosx");
    let triple = "arm64-apple-macos14.0";
    fs::write(root.join("map.c"), "int value(void) { return 1; }")?;
    for name in ["Tiles", "Maps"] {
        let dir = sdk.join(format!("{name}.framework"));
        let base = dir.join("Versions/A");
        fs::create_dir_all(base.join("Resources"))?;
        symlink("A", dir.join("Versions/Current"))?;
        for member in [name, "Resources"] {
            symlink(format!("Versions/Current/{member}"), dir.join(member))?;
        }
        fs::write(
            base.join("Resources/Info.plist"),
            serde_json::json!({
                "CFBundleExecutable":name,"CFBundlePackageType":"FMWK",
                "CFBundleIdentifier":format!("org.example.{name}")
            })
            .to_string(),
        )?;
    }
    let short = "@rpath/Tiles.framework/Tiles";
    let versioned = "@rpath/Tiles.framework/Versions/A/Tiles";
    let tiles = "Frameworks/macosx/Tiles.framework/Versions/A/Tiles";
    let maps = "Frameworks/macosx/Maps.framework/Versions/A/Maps";
    for (id, required, out) in [(short, versioned, "one"), (versioned, short, "two")] {
        let compile = |path, install, extra: &[&str]| {
            let mut args = crate::strings(&[
                "--sdk",
                "macosx",
                "clang",
                "-target",
                triple,
                "-dynamiclib",
                "map.c",
                "-o",
                path,
                "-install_name",
                install,
            ]);
            args.extend(crate::strings(extra));
            crate::run_in(root, "xcrun", &args)
        };
        compile(tiles, required, &[])?;
        compile(
            maps,
            "@rpath/Maps.framework/Maps",
            &["-Xlinker", "-needed_library", "-Xlinker", tiles],
        )?;
        compile(tiles, id, &[])?;
        let mut graph = sdk::Graph::default();
        graph.frameworks(root, "macosx")?;
        graph.link(&root.join(out).join("Resources"), triple, &mut vec![])?;
    }
    Ok(())
}

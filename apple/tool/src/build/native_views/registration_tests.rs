//! A host compiled once against public interfaces must use the current linked registrations.
use super::*;

fn packages(app: &Path, selected: &[&str], route: &str) -> Packages {
    macos(&provider_plan(app, selected, route), app).unwrap()
}

fn provider_plan(app: &Path, selected: &[&str], route: &str) -> Plan {
    let mut plan = contract::compile(&format!(
        r#"routes nav:
  home "/"
  open "/{route}" ?source: string = ""
component App:
  view:
    text top(nav).name
"#
    ))
    .unwrap();
    let manifest = serde_json::json!({
        "app":{"id":"dev.exact.orders","name":"Orders"},
        "packages":["local/one","local/two"],
        "protocol_handlers":[{"protocol":"orders","url":format!("/{route}?source=%s")}]
    });
    fs::write(app.join("app.json"), manifest.to_string()).unwrap();
    for slug in selected {
        let package = format!("local/{slug}");
        let tag = local::view_tag(&package, "order-card");
        plan.add_view(&tag, (&package, &package), false, &[], "");
        let module = app.join("modules").join(slug);
        fs::create_dir_all(module.join("macos")).unwrap();
        let op = if *slug == "one" { "read" } else { "init" };
        let name = codegen::pascal_slug(slug);
        let args = codegen::pascal_slug(op);
        fs::write(module.join("module.contract"),format!("module:\n  async {op}() -> string\n  stream samples: string lossless(2)\n  view order-card:\n    prop label: string\n    command focus() once\n")).unwrap();
        fs::write(
            module.join("macos/Provider.swift"),
            format!(
                r#"import ExactAppModules
import struct ExactModules.CallContext
final class {name}Module: ExactModule {{
  func `{op}`(context: CallContext, args: Local{name}_{args}Args) async throws -> String {{
    try await self.context.withSDKResult(context, facility: "orders") {{ reply in
      _ = reply.send("{slug}")
      return {{}}
    }}
  }}
  func samples(context: CallContext) -> AsyncStream<String> {{
    AsyncStream {{ items in
      items.yield("first")
      items.yield("{slug}")
      items.finish()
    }}
  }}
}}
"#
            ),
        )
        .unwrap();
    }
    plan
}

const HOST: &str = r#"import AppKit
import struct ExactModules.CallContext

extension ExactSDKHost: ModuleServiceLifetime {}

@main struct Host {
  @MainActor static func main() async throws {
    let owner = NSView()
    let manager = AppModuleHost.owned(by: owner)
    let services = ExactSDKHost(anchor: owner)
    manager.services = services
    let context = CallContext(sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app, userActivation: false, foreground: true)
    for (name, method) in [("one","read"), ("two","init")] {
      let id = "local/" + name
      let active = CommandLine.arguments.dropFirst(2).contains(name)
      let tag = "local-s3-" + name + "-order-card"
      precondition((exactAppModule(tag)?.1 == "order-card") == active)
      precondition((appModuleCommand(id + ".order-card.focus")?.0 == tag) == active)
      services.begin(context) { true }
      defer { services.retire(context.requestId) }
      do {
        let result = try await invokeAppModule(manager, id + "." + method, context, Data("{}".utf8))
        let response = try JSONDecoder().decode(String.self, from: result)
        precondition(active && response == name)
        var samples: [Data] = []
        let last = try await invokeAppModule(manager, id + ".samples", context, Data()) { sample in
          samples.append(sample)
          return true
        }
        precondition(samples.count == 2 && samples.last == last && last == result)
      } catch {
        precondition(!active)
      }
    }
    let url = appProtocolRoute("orders://42")
    precondition(url == "/" + CommandLine.arguments[1] + "?source=orders%3A%2F%2F42")
    var activeModules = 0
    manager.forEachModule { _ in activeModules += 1 }
    precondition(activeModules == CommandLine.arguments.count - 2)
    let window = NSView()
    AppModuleHost.move(from: owner, to: window)
    precondition(AppModuleHost.attached(to: owner) == nil)
    precondition(AppModuleHost.owned(by: window) === manager)
    var visits = 0
    manager.forEachModule { _ in
      visits += 1
      AppModuleHost.detach(from: window)
    }
    precondition(visits == 1 && AppModuleHost.attached(to: window) == nil)
    print("linked")
  }
}
"#;

#[test]
fn legacy_and_empty_hosts_use_the_existing_build() {
    assert!(!Packages::default().can_reuse_host());
    let temp = tempfile::tempdir().unwrap();
    let mut providers = packages(temp.path(), &["one"], "first");
    assert!(providers.can_reuse_host());
    providers.legacy.push("Legacy.swift".into());
    assert!(!providers.can_reuse_host());
}

#[test]
#[ignore = "compiles and runs three real Swift registrations on macOS"]
fn seeded_relink_adds_and_removes_providers_against_the_same_host_object() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let sdk = crate::run("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])).unwrap();
    let triple = "arm64-apple-macos14";
    let object = dir.join("Host.o");
    let public = dir.join("public");
    fs::create_dir(&public).unwrap();
    let mut baseline = None;
    for (route, selected) in [
        ("first", &["one"][..]),
        ("both", &["one", "two"][..]),
        ("last", &["two"][..]),
    ] {
        let out = dir.join(route);
        fs::create_dir(&out).unwrap();
        let providers = packages(dir, selected, route);
        let ctx = Build {
            out: &out,
            cache: dir,
            resources: &out,
            sdk: &sdk,
            sdk_name: "macosx",
            triple,
            has_exact_modules: false,
        };
        let mut sources = vec![];
        let links = providers.attach_development(&ctx, &mut sources).unwrap();
        let interface = out.join("ExactRegistration.swiftinterface");
        assert!(interface.is_file(), "missing registration interface");
        let text = fs::read_to_string(&interface).unwrap();
        assert!(
            !text.contains("LocalOne") && !text.contains("LocalTwo"),
            "{text}"
        );
        let inputs = sources
            .iter()
            .map(|path| {
                (
                    path.file_name().unwrap().to_owned(),
                    fs::read(path).unwrap(),
                )
            })
            .collect::<Vec<_>>();
        if let Some(first) = &baseline {
            assert_eq!(&(text, inputs), first);
        } else {
            baseline = Some((text, inputs));
            for name in ["ExactAppModules", "ExactModules", "ExactRegistration"] {
                let file = format!("{name}.swiftinterface");
                fs::copy(out.join(&file), public.join(file)).unwrap();
            }
            build_host(dir, &sdk, triple, &object, &public, sources);
        }
        let bin = out.join("order");
        let mut command = strings(&[
            "swiftc",
            "-sdk",
            &sdk,
            "-target",
            triple,
            object.to_str().unwrap(),
            "-o",
            bin.to_str().unwrap(),
        ]);
        command.extend(links);
        crate::run_swift(&command, dir).unwrap();
        let mut args = strings(&[route]);
        args.extend(strings(selected));
        assert_eq!(crate::run(bin.to_str().unwrap(), &args).unwrap(), "linked");
    }
}

#[test]
#[ignore = "compiles a development registration with the shared clipboard writer"]
fn clipboard_writer_keeps_providers_private_to_registration() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let out = dir.join("build");
    fs::create_dir(&out).unwrap();
    let sdk = crate::run("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])).unwrap();
    let ctx = Build {
        out: &out,
        cache: dir,
        resources: &out,
        sdk: &sdk,
        sdk_name: "macosx",
        triple: "arm64-apple-macos14",
        has_exact_modules: true,
    };
    let mut args = vec![];
    let mut link = vec![];
    crate::build::clipboard::attach(&out, &sdk, ctx.triple, dir, &mut args, Some(&mut link))
        .unwrap();
    assert!(link.iter().any(|s| s == "-lExactClipboardAdapter"));
    assert!(!args.iter().any(|s| s == "-lExactClipboardAdapter"));
    assert!(out
        .join("HostSDK/ExactClipboardAdapter/ExactClipboardAdapter.swiftmodule")
        .is_file());
    let mut sources = vec![];
    let links = packages(dir, &["one"], "first")
        .attach_development(&ctx, &mut sources)
        .unwrap();
    assert!(links.iter().any(|s| s == "-lExactRegistration"));
    assert!(out.join("ExactModules.swiftinterface").is_file());
    assert!(out.join("ExactRegistration.swiftinterface").is_file());
    let source = fs::read_to_string(out.join("AppModules.swift")).unwrap();
    assert!(!source.contains("LocalOne"));
}

fn build_host(
    dir: &Path,
    sdk: &str,
    triple: &str,
    object: &Path,
    public: &Path,
    sources: Vec<PathBuf>,
) {
    let harness = dir.join("Host.swift");
    fs::write(&harness, HOST).unwrap();
    let mut command = strings(&[
        "swiftc",
        "-parse-as-library",
        "-whole-module-optimization",
        "-swift-version",
        "5",
        "-sdk",
        sdk,
        "-target",
        triple,
        "-I",
        public.to_str().unwrap(),
        "-c",
        harness.to_str().unwrap(),
        "-o",
        object.to_str().unwrap(),
    ]);
    for source in sources {
        if matches!(
            source.file_name().unwrap().to_str().unwrap(),
            "NativeProviders.swift" | "AppModules.swift"
        ) {
            command.push(source.display().to_string());
        }
    }
    crate::run_swift(&command, dir).unwrap();
}

#[test]
#[ignore = "links two installed Swift registrations against the same host and SDK"]
fn seeded_installed_provider_cannot_import_a_removed_sibling() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let sdk = crate::run("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])).unwrap();
    let out = dir.join("work");
    let public = dir.join("sdk");
    fs::create_dir(&out).unwrap();
    fs::create_dir(&public).unwrap();
    let ctx = Build {
        out: &out,
        cache: dir,
        resources: &out,
        sdk: &sdk,
        sdk_name: "macosx",
        triple: "arm64-apple-macos14",
        has_exact_modules: false,
    };
    let mut template = packages(dir, &["one"], "template");
    template.routes.clear();
    template.enable_installed_abi();
    let mut sources = vec![];
    template.attach_development(&ctx, &mut sources).unwrap();
    let api = fs::read_to_string(out.join("ExactAppModules.swiftinterface")).unwrap();
    assert!(api.contains("func authenticate(") && api.contains("func request("));
    for name in ["ExactModules", "ExactAppModules"] {
        for file in [
            format!("{name}.swiftinterface"),
            format!("{name}.swiftmodule"),
            format!("lib{name}.a"),
        ] {
            fs::copy(out.join(&file), public.join(file)).unwrap();
        }
    }
    let interface = "ExactRegistration.swiftinterface";
    fs::copy(out.join(interface), public.join(interface)).unwrap();
    let host = dir.join("Host.o");
    build_host(dir, &sdk, ctx.triple, &host, &public, sources);
    fs::remove_file(public.join(interface)).unwrap();

    for (route, slug, missing) in [("other", "two", "LocalOne"), ("back", "one", "LocalTwo")] {
        let plan = provider_plan(dir, &[slug], route);
        let build = || macos(&plan, dir).unwrap().attach_installed(&ctx, &public);
        let provider = dir.join(format!("modules/{slug}/macos/Provider.swift"));
        let contents = fs::read_to_string(&provider).unwrap();
        fs::write(&provider, "let one: Int = \"1\"\nlet two = missing\n").unwrap();
        let before = fs::read(out.join("ExactModules.json")).unwrap();
        let error = build().unwrap_err();
        assert_eq!(before, fs::read(out.join("ExactModules.json")).unwrap());
        let place = format!("modules/{slug}/macos/Provider.swift");
        assert!(
            error.starts_with(&format!("{place}:1:16: error: ")),
            "{error}"
        );
        assert!(
            error.contains(&format!("\n{place}:2:11: error: ")),
            "{error}"
        );
        assert!(!error.contains("swiftc"), "{error}");
        fs::write(
            &provider,
            format!("{contents}\n#if canImport({missing})\n#error(\"stale sibling\")\n#endif\n"),
        )
        .unwrap();
        let links = build().unwrap();
        let receipt = fs::read(out.join("ExactModules.json")).unwrap();
        assert_eq!(
            Some(receipt),
            local::release(dir, &plan, Target::Macos).unwrap()
        );
        assert!(!links.iter().any(|s| s.contains(missing)
            || s.contains("libExactModules")
            || s.contains("libExactAppModules")));
        let bin = out.join("Orders");
        let mut cmd = strings(&[
            "swiftc",
            "-sdk",
            &sdk,
            "-target",
            ctx.triple,
            host.to_str().unwrap(),
            "-o",
            bin.to_str().unwrap(),
        ]);
        cmd.extend(links);
        for name in ["ExactModules", "ExactAppModules"] {
            cmd.push(public.join(format!("lib{name}.a")).display().to_string());
        }
        crate::run_swift(&cmd, dir).unwrap();
        assert_eq!(
            crate::run(bin.to_str().unwrap(), &strings(&[route, slug])).unwrap(),
            "linked"
        );
    }
    // With only the built-in writer left, the host still calls the app's route mapper.
    let empty = packages(dir, &[], "clipboard");
    let out = dir.join("clipboard");
    let ctx = Build {
        out: &out,
        resources: &out,
        has_exact_modules: true,
        ..ctx
    };
    let links = empty.attach_installed(&ctx, &public).unwrap();
    assert_eq!(
        links,
        [out.join("ExactRegistration.o").display().to_string()]
    );
}

#[test]
fn an_installed_provider_awaits_a_continuation_beside_the_sdk() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let sdk = crate::run("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])).unwrap();
    // The flags of an iOS pack, built for the Mac so that the test can run the result.
    let ctx = Build {
        out: dir,
        cache: dir,
        resources: dir,
        sdk: &sdk,
        sdk_name: "iphonesimulator",
        triple: "arm64-apple-macos14",
        has_exact_modules: false,
    };
    let flags = development_flags(ctx.sdk_name, dir, "");
    let runtime = root().join("modules/apple-runtime");
    for (name, sources) in [
        ("ExactModules", swift_link::module_runtime(ctx.triple)),
        (
            "ExactAppModules",
            vec![
                runtime.join("ExactAppModules.swift"),
                runtime.join("ExactSDK.swift"),
            ],
        ),
    ] {
        ctx.compile(name, &sources, &[], Product::PublicAPI, &flags)
            .unwrap();
    }
    let plan = provider_plan(dir, &["one"], "open");
    let provider = dir.join("modules/one/macos/Provider.swift");
    let mut source = fs::read_to_string(&provider).unwrap();
    source.push_str(
        r#"
import Foundation
@MainActor func answer() async -> String {
  await withCheckedContinuation { done in
    Task { @MainActor in done.resume(returning: "answered") }
  }
}
@_cdecl("probe") public func probe() {
  Task { @MainActor in
    print(await answer())
    exit(0)
  }
  dispatchMain()
}
"#,
    );
    fs::write(&provider, source).unwrap();
    let links = macos(&plan, dir)
        .unwrap()
        .attach_installed(&ctx, dir)
        .unwrap();
    let main = dir.join("main.c");
    fs::write(&main, "void probe(void); int main(void) { probe(); }").unwrap();
    let object = dir.join("main.o").display().to_string();
    let compile = ["clang", "-c", main.to_str().unwrap(), "-o", &object];
    crate::run("xcrun", &strings(&compile)).unwrap();
    let bin = dir.join("probe").display().to_string();
    let mut command = strings(&["swiftc", "-sdk", &sdk, "-target", ctx.triple, "-o", &bin]);
    command.push(object);
    command.extend(links);
    for name in ["ExactAppModules", "ExactModules"] {
        let archive = dir.join(format!("lib{name}.a")).display().to_string();
        command.extend(crate::build::swift_args(
            "-Xlinker",
            ["-force_load", &archive],
        ));
    }
    crate::run_swift(&command, dir).unwrap();
    assert_eq!(crate::run(&bin, &[]).unwrap(), "answered");
}

/// The Swift packages of a standalone iOS app in `modules/packages`.
fn package(app: &str) -> Packages {
    let app = root().join("modules/packages").join(app);
    let entry = app.join("app.contract");
    let compiled = contract::compile_path_ported_for_target(&entry, "ios").unwrap();
    let contract::PortCompiled::Ordinary(plan, _) = compiled else {
        panic!("expected a standalone app")
    };
    ios(&plan, &app).unwrap()
}

/// Another Xcode reads the interface of the installed SDK, not its compiled module.
#[test]
fn hinge_and_local_auth_compile_against_an_sdk_built_for_another_app() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let sdk_name = "iphonesimulator";
    let sdk = crate::run("xcrun", &strings(&["--sdk", sdk_name, "--show-sdk-path"])).unwrap();
    if crate::build::paths::sdk_version(&sdk).unwrap() < (27, 1) {
        return;
    }
    let ctx = |out| Build {
        out,
        cache: dir,
        resources: out,
        sdk: &sdk,
        sdk_name,
        triple: "arm64-apple-ios16.0-simulator",
        has_exact_modules: false,
    };
    let [built, public, out] = ["built", "public", "out"].map(|name| dir.join(name));
    for dir in [&built, &public, &out] {
        fs::create_dir(dir).unwrap();
    }
    let mut template = package("maps/tests/places");
    template.enable_installed_abi();
    let sources = &mut Vec::new();
    template.attach_development(&ctx(&built), sources).unwrap();
    for name in ["ExactModules", "ExactAppModules"] {
        let file = format!("{name}.swiftinterface");
        fs::copy(built.join(&file), public.join(file)).unwrap();
    }
    let auth = dir.join("auth");
    for (app, path) in [
        ("sensors/tests/page", &out),
        ("local-auth/tests/unlock", &auth),
    ] {
        package(app).attach_installed(&ctx(path), &public).unwrap();
    }
}

#[test]
fn a_hinge_reader_names_the_sdk_it_needs() {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let settings = |version: &str| {
        let text = format!(r#"{{"Version":"{version}"}}"#);
        fs::write(dir.join("SDKSettings.json"), text).unwrap();
    };
    let packages = package("sensors/tests/page");
    let ctx = Build {
        out: dir,
        cache: dir,
        resources: dir,
        sdk: dir.to_str().unwrap(),
        sdk_name: "iphonesimulator",
        triple: "arm64-apple-ios16.0-simulator",
        has_exact_modules: true,
    };
    for (version, refused) in [("26.5", true), ("27.0", true), ("27.1", false)] {
        settings(version);
        let error = packages.attach_installed(&ctx, dir).unwrap_err();
        let named = error.contains("iOS 27.1 SDK") && error.contains(version);
        assert_eq!(named, refused, "{version}: {error}");
    }
}

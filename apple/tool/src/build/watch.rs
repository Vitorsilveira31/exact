//! The watch app inside the iPhone app (LLP 1126.002 D7, D10).
use super::*;
#[path = "watch_modules.rs"]
mod modules;
use exact_apple_stamp::plist::PlistOptions;
use serde_json::{json, Value};

/// The first watchOS on arm64.
const MINIMUM_OS: &str = "26.0";

/// `Watch/<Name>.app`, from the name of the phone's bundle.
pub(crate) fn path(phone: &Path) -> PathBuf {
    Path::new("Watch").join(phone.file_name().unwrap_or_default())
}

struct Platform {
    sdk: &'static str,
    name: &'static str,
    target: &'static str,
    suffix: &'static str,
}

fn platform(simulator: bool) -> Platform {
    if simulator {
        Platform {
            sdk: "watchsimulator",
            name: "WatchSimulator",
            target: "aarch64-apple-watchos-sim",
            suffix: "-simulator",
        }
    } else {
        Platform {
            sdk: "watchos",
            name: "WatchOS",
            target: "aarch64-apple-watchos",
            suffix: "",
        }
    }
}

fn info(phone: &PlistOptions, platform: &Platform, independent: bool) -> Value {
    let mut info = json!({
        "CFBundleIdentifier": format!("{}.watchkitapp", phone.bundle_id),
        "CFBundleName": phone.bundle_name,
        "CFBundleDisplayName": phone.display_name.as_ref().unwrap_or(&phone.bundle_name),
        "CFBundleExecutable": phone.executable_name,
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": phone.short_version,
        "CFBundleVersion": phone.build_version,
        "CFBundleSupportedPlatforms": [platform.name],
        "DTPlatformName": platform.sdk,
        "MinimumOSVersion": MINIMUM_OS,
        "UIDeviceFamily": [4],
        "WKApplication": true,
        "WKCompanionAppBundleIdentifier": phone.bundle_id,
        "WKRunsIndependentlyOfCompanionApp": independent,
    });
    publication::declare_languages(&mut info, phone);
    info
}

fn bundle_info(phone: &Path) -> Result<Value> {
    let path = phone.join("Info.plist").display().to_string();
    let read = strings(&["-convert", "json", "-o", "-", &path]);
    let plist: Value = serde_json::from_str(&run("/usr/bin/plutil", &read)?)?;
    Ok(plist)
}

pub(super) fn sign_health(
    bundle: &Path,
    entitlements: &mut exact_apple_stamp::plist::Entitlements,
) -> Result<()> {
    if bundle.join("watch.plan").is_file() {
        let info = bundle_info(bundle)?;
        if info.get("NSHealthShareUsageDescription").is_some()
            || info.get("NSHealthUpdateUsageDescription").is_some()
        {
            entitlements.enable_device("device.health-read", None, false);
        }
    }
    Ok(())
}

/// What a built iPhone app gives its watch app: the names, the versions and the ID.
pub(crate) fn given(phone: &Path) -> Result<PlistOptions> {
    let plist = bundle_info(phone)?;
    let text = |key: &str| plist[key].as_str().map(str::to_owned);
    let need = |key: &str| text(key).ok_or_else(|| format!("the iPhone app has no {key}"));
    let mut given = PlistOptions::minimal(need("CFBundleIdentifier")?, need("CFBundleName")?);
    given.display_name = text("CFBundleDisplayName");
    given.executable_name = need("CFBundleExecutable")?;
    given.short_version = need("CFBundleShortVersionString")?;
    given.build_version = need("CFBundleVersion")?;
    Ok(given)
}

/// Refuse before the phone's link, which takes minutes.
pub(super) fn require_target(simulator: bool) -> Result<()> {
    let target = platform(simulator).target;
    let library = run(
        "rustc",
        &strings(&["--print", "target-libdir", "--target", target]),
    )?;
    reject_if!(!Path::new(library.trim()).is_dir() =>
        Failure::environment(format!("The watch app needs a Rust target. Run `rustup target add {target}`.")));
    Ok(())
}

fn session(platform: &Platform, product: &Product) -> Result<PathBuf> {
    let target = platform.target;
    let base = Path::new("target/skelios");
    let mut args = rust_archive_in(target, "target/skelios/rust-watch", "exact-apple-session");
    product.features(&mut args);
    args.push("--message-format=json-render-diagnostics".into());
    let mut cargo = catalogue::device_cargo(&root(), base, &mut args)?;
    cargo.env("WATCHOS_DEPLOYMENT_TARGET", MINIMUM_OS);
    core_product::run_archive(cargo, &args, "exact_apple_session")
}

fn query_archive(
    platform: &Platform,
    product: &Product,
    work: &Path,
    selected: &queries::Selection,
) -> Result<PathBuf> {
    let work = std::path::absolute(work)?;
    let directory = root().join("target/skelios/rust-watch");
    fs::create_dir_all(&directory)?;
    // Cargo releases its lock before we can copy the product shared by all apps.
    let lock = fs::OpenOptions::new()
        .write(true)
        .create(true)
        .truncate(false)
        .open(directory.join("queries.lock"))?;
    lock.lock()
        .map_err(|error| format!("lock the watch archive: {error}"))?;
    let mut args = queries::archive_args(
        platform.target,
        directory.to_str().ok_or("watch path is not UTF-8")?,
    );
    product.features(&mut args);
    let mut cargo = queries::command(
        &work,
        &directory,
        "exact-apple-session",
        "session",
        selected,
        &mut args,
    )?;
    cargo.env("WATCHOS_DEPLOYMENT_TARGET", MINIMUM_OS);
    let output = catalogue::run_recipe_command(&selected.data, cargo, "cargo", &args)?;
    let archive = core_product::artifact_archive(&output, queries::LIBRARY)
        .ok_or("Cargo reported no watch query archive")?;
    let staged = work.join("libexact_query_product.a");
    fs::copy(archive, &staged)?;
    Ok(staged)
}

/// Build the watch app into the phone's bundle, before the phone's signature seals it.
pub(super) fn package(ctx: &swift_link::SwiftLinkInputs<'_>, phone: &PlistOptions) -> Result<()> {
    let_or_return!(Some(entry) = &ctx.own.watch => Ok(()));
    let watch = Watch {
        entry,
        product: &plan(ctx.app_dir, entry)?,
        phone,
        simulator: ctx.options.simulator,
        artwork: Some((ctx.app_dir, ctx.manifest)),
    };
    let bundle = ctx.bundle.join(path(ctx.bundle));
    let work = ctx.out.join("watch");
    let archive = watch.product.query_archive(watch.simulator, &work)?;
    watch.build(&bundle, &work, ctx.swift_cache_root, archive)
}

pub struct Product {
    independent: bool,
    modules: modules::Modules,
    pub(crate) plan: exact_plan::Plan,
    pub(crate) queries: Option<queries::Selection>,
}

impl Product {
    fn features(&self, args: &mut Vec<String>) {
        self.modules.features(args, &self.plan);
        let mut flags = Vec::new();
        if self.queries.is_some() {
            flags.extend(["--cfg", "exact_live_queries"]);
        }
        if self.plan.root_settings_required() {
            flags.extend(["--cfg", "exact_root_settings"]);
        }
        if images::uses_images(&self.plan) {
            flags.extend(["--cfg", "exact_canvas_images", "--cfg", "exact_typography"]);
        }
        push_rustflags(args, &flags);
    }

    pub fn uses_purpose(&self, key: &str) -> bool {
        self.modules.purposes.contains_key(key)
    }

    pub(crate) fn provider_inputs(&self) -> impl Iterator<Item = &PathBuf> {
        self.modules.inputs()
    }

    pub(crate) fn simulator_info(&self, phone: &PlistOptions) -> Value {
        self.properties(phone, &platform(true))
    }

    fn properties(&self, phone: &PlistOptions, platform: &Platform) -> Value {
        let mut properties = info(phone, platform, self.independent);
        self.modules.properties(&mut properties);
        properties
    }

    pub(crate) fn query_archive(&self, simulator: bool, work: &Path) -> Result<Option<PathBuf>> {
        self.queries
            .as_ref()
            .map(|selected| {
                require_target(simulator)?;
                query_archive(&platform(simulator), self, work, selected)
            })
            .transpose()
    }
}

/// The standalone build and the simulator host use the same watch admission.
pub fn compile(
    app: &Path,
    entry: &contract::WatchEntry,
) -> std::result::Result<Product, Vec<contract::CompileError>> {
    let mut modules = modules::Modules::default();
    contract::watch::compile_with_providers(
        app,
        entry,
        |plan| {
            let manifest = contract::Manifest::read(app).map_err(|why| why.to_string())?;
            let package = queries::package(app, &manifest).ok_or(
                "To answer locally, declare a live Rust data crate in rust.module.package.",
            )?;
            if !manifest.data_actor().is_empty() {
                return Err("Remove dataActor to use Rust queries.".into());
            }
            if let Some(line) = contract::data_grants(app)?.lines().next() {
                return Err(format!("A watch app cannot serve `{line}` to its Rust data source. Leave out the watch app, or answer its resources without the grant."));
            }
            exact_engine_carrier::live::resource_queries(app, package, plan, false)
        },
        |plan, id| modules.select(app, plan, id),
    )
    .map(|(plan, queries)| Product {
        independent: entry.independent,
        plan,
        queries,
        modules,
    })
}

pub(crate) fn plan(app: &Path, entry: &contract::WatchEntry) -> Result<Product> {
    compile(app, entry).map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))
}

/// Build the watch app of an iPhone app on a simulator that does not carry it.
pub(crate) fn for_host(
    entry: &contract::WatchEntry,
    product: &Product,
    phone: &PlistOptions,
    out: &Path,
    archive: Option<PathBuf>,
) -> Result<PathBuf> {
    if archive.is_none() {
        require_target(true)?;
    }
    let out = std::path::absolute(out)?;
    let watch = Watch {
        entry,
        product,
        phone,
        simulator: true,
        artwork: None,
    };
    let bundle = out.join("Watch.app");
    if bundle.exists() {
        fs::remove_dir_all(&bundle)?;
    }
    watch.build(&bundle, &out.join("work"), &out, archive)?;
    Ok(bundle)
}

struct Watch<'a> {
    entry: &'a contract::WatchEntry,
    product: &'a Product,
    phone: &'a PlistOptions,
    simulator: bool,
    artwork: Option<(&'a Path, &'a contract::Manifest)>,
}

fn compile_icon(
    app: &Path,
    manifest: &contract::Manifest,
    platform: &Platform,
    bundle: &Path,
    properties: &mut Value,
) -> Result<()> {
    let mut options = PlistOptions {
        minimum_os: MINIMUM_OS.into(),
        device_family: vec![4],
        ..Default::default()
    };
    fs::create_dir_all(bundle)?;
    module_pack::compile_icon(manifest, app, platform.sdk, bundle, &mut options, false)?;
    if let Some(name) = options.asset_icon {
        properties["CFBundleIcons"] = json!({"CFBundlePrimaryIcon": {"CFBundleIconName": name}});
    }
    Ok(())
}

impl Watch<'_> {
    fn build(
        &self,
        bundle: &Path,
        work: &Path,
        swift_cache_root: &Path,
        archive: Option<PathBuf>,
    ) -> Result<()> {
        let Self {
            entry,
            product,
            phone,
            ..
        } = self;
        let platform = platform(self.simulator);
        let Product {
            plan,
            queries,
            modules,
            ..
        } = product;
        let archive = match archive {
            Some(path) => path,
            None => session(&platform, product)?,
        };
        let mut properties = product.properties(phone, &platform);
        if entry.syncs() {
            properties["ExactSend"] = json!(entry.watch_state);
            properties["ExactReceive"] = json!(entry.sync);
            properties["ExactApp"] = json!(plan.app_id);
        }
        if let Some((app, manifest)) = self.artwork {
            compile_icon(app, manifest, &platform, bundle, &mut properties)?;
        }
        publication::prepare_extension(bundle, &properties)?;
        fs::write(bundle.join("watch.plan"), plan.encode())?;
        fs::create_dir_all(work)?;
        let images = images::uses_images(plan);
        let (header, swift) = scene_headers(false, false, false, images, images, false);
        fs::write(work.join("Scene.h"), header)?;
        let scene = work.join("Scene.swift");
        fs::write(&scene, swift)?;

        let sdk = sdk_tool(
            "xcrun",
            &strings(&["--sdk", platform.sdk, "--show-sdk-path"]),
        )?;
        let triple = format!("arm64-apple-watchos{MINIMUM_OS}{}", platform.suffix);
        let executable = bundle.join(&phone.executable_name);
        let mut args = strings(&["--sdk", platform.sdk]);
        args.extend(swift_link::optimized_module(
            "ExactWatch",
            "5",
            &sdk,
            &triple,
        ));
        modules.link(work, swift_cache_root, &sdk, &triple, &mut args)?;
        let header = work.join("Watch.h");
        let mut declarations = fs::read_to_string(root().join("apple/include/Session.h"))?;
        declarations.push_str(native_views::calls::HEADER);
        fs::write(&header, declarations)?;
        let mut sources = vec!["WatchApp", "WatchDriver"];
        if images {
            args.extend(strings(&["-D", "WATCH_IMAGES"]));
        }
        if queries.is_some() {
            args.extend(strings(&["-D", "WATCH_QUERIES"]));
        }
        if entry.syncs() {
            args.extend(strings(&["-D", "WATCH_SYNC"]));
            sources.push("PhoneLink");
        }
        args.extend([
            "-I".into(),
            work.display().to_string(),
            "-import-objc-header".into(),
            header.display().to_string(),
            scene.display().to_string(),
        ]);
        args.extend(sources.iter().map(|name| {
            let file = root().join(format!("apple/watch/{name}.swift"));
            file.display().to_string()
        }));
        args.extend([
            archive.display().to_string(),
            "-Xlinker".into(),
            "-dead_strip".into(),
            "-o".into(),
            executable.display().to_string(),
        ]);
        let sections = if self.simulator && !modules.purposes.is_empty() {
            let manifest = contract::Manifest::default();
            let mut watch = exact_apple_stamp::plist::Entitlements::new(
                &manifest,
                &phone.bundle_id,
                exact_apple_stamp::SdkTarget::Simulator,
                false,
                false,
                false,
            )
            .watch_app(&manifest);
            sign_health(bundle, &mut watch)?;
            // Keep the linker's input files outside the signed phone bundle.
            Some(swift_link::entitle_simulator(
                &mut args,
                &work.join("Watch.app"),
                true,
                &watch,
            )?)
        } else {
            None
        };
        run_swift(&args, swift_cache_root)?;
        if let Some(sections) = sections {
            sections.remove()?;
        }
        publication::finish_extension(bundle, &executable, self.simulator)
    }
}

#[cfg(test)]
#[path = "watch_tests.rs"]
mod tests;

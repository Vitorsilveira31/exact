//! The app's own WidgetKit extension (LLP 1126.000 D11).
use super::*;
use exact_apple_stamp::{
    fs_confined::join_confined,
    plist::{Entitlements, PlistOptions},
};

/// The files of one extension: what Swift compiles, and what the bundle holds.
#[derive(Debug, Default, PartialEq)]
pub struct Files {
    pub swift: Vec<PathBuf>,
    pub catalogs: Vec<PathBuf>,
    copied: Vec<PathBuf>,
}

impl Files {
    pub fn copy_resources(&self, extension: &Path) -> Result<()> {
        for path in &self.copied {
            let to = extension.join(path.file_name().ok_or("a resource without a name")?);
            if path.is_dir() {
                images::copy_assets(path, &to)?;
            } else {
                fs::copy(path, to)?;
            }
        }
        Ok(())
    }

    // Check inside resource folders too, but pass each one whole to actool or the copy step.
    fn read(&mut self, folder: &Path, resource: bool) -> Result<()> {
        let mut entries = fs::read_dir(folder)?.collect::<std::io::Result<Vec<_>>>()?;
        entries.sort_by_key(|entry| entry.file_name());
        for entry in entries {
            let path = entry.path();
            let name = entry.file_name().to_string_lossy().to_ascii_lowercase();
            let end = name.rsplit_once('.').map_or("", |(_, end)| end);
            let refuse = |why: &str| Err(Failure::check(format!("{}: {why}", path.display())));
            let kind = entry.file_type()?;
            if kind.is_symlink() {
                return refuse(
                    "The build follows no symbolic link here. Put the file itself in the folder.",
                );
            }
            if !kind.is_file() && !kind.is_dir() {
                return refuse("Use a regular file or folder.");
            }
            if !resource && (name.starts_with('.') || name == "info.plist" || end == "entitlements")
            {
                continue;
            }
            if name == "package.swift"
                || matches!(
                    end,
                    "xcstrings"
                        | "storyboard"
                        | "xib"
                        | "metal"
                        | "intentdefinition"
                        | "m"
                        | "mm"
                        | "c"
                        | "cpp"
                        | "h"
                        | "framework"
                        | "xcframework"
                        | "dylib"
                        | "a"
                )
            {
                return refuse("The build does not compile this file. Use Swift sources, asset catalogs, localized resources or plain files.");
            }
            if resource {
                if kind.is_dir() {
                    self.read(&path, true)?;
                }
                continue;
            }
            match end {
                "swift" if kind.is_file() => self.swift.push(path),
                "xcassets" | "lproj" | "bundle" if kind.is_dir() => {
                    self.read(&path, true)?;
                    if end == "xcassets" {
                        self.catalogs.push(path);
                    } else {
                        self.copied.push(path);
                    }
                }
                "swift" | "xcassets" | "lproj" | "bundle" => {
                    return refuse(
                        "Use a file for Swift and a folder for a catalog or resource bundle.",
                    );
                }
                _ if ["Assets.car", "Metadata.appintents", "_CodeSignature", NAME]
                    .iter()
                    .any(|reserved| name.eq_ignore_ascii_case(reserved)) =>
                {
                    return refuse(
                        "The build reserves this name for the extension. Rename this one.",
                    )
                }
                _ if kind.is_dir() => self.read(&path, false)?,
                _ => self.copied.push(path),
            }
        }
        Ok(())
    }
}

pub(in crate::build) fn folder(manifest: &contract::Manifest) -> Option<&str> {
    let bundle = manifest.json.pointer("/host/ios/widgetBundle")?;
    bundle.as_str().or_else(|| bundle["folder"].as_str())
}

pub(crate) fn product(manifest: &contract::Manifest) -> Option<&str> {
    manifest
        .json
        .pointer("/host/ios/widgetBundle/product")?
        .as_str()
}

/// The source folder replaces the generated WidgetBundle and its entry point.
fn files(app: &Path, manifest: &contract::Manifest) -> Result<Option<Files>> {
    let_or_return!(Some(name) = folder(manifest) => Ok(None));
    for key in ["widgets", "live_activities", "controls"] {
        if manifest.json.get(key).is_some() {
            return Err(Failure::check(format!(
                "Both {key} and host.ios.widgetBundle define the widget extension. Move the {key} into `{name}`, or remove host.ios.widgetBundle."
            )));
        }
    }
    sources(app, name, "ios").map(Some)
}

pub(in crate::build) fn sources(app: &Path, name: &str, host: &str) -> Result<Files> {
    let folder = join_confined(app, name).map_err(|e| Failure::check(e.message))?;
    let mut files = Files::default();
    if folder.is_dir() {
        files.read(&folder, false)?;
        let mut names = std::collections::BTreeSet::new();
        for path in &files.copied {
            let name = path.file_name().ok_or("a resource without a name")?;
            if !names.insert(name.to_ascii_lowercase()) {
                return Err(Failure::check(format!(
                    "Two widget resources have the name {}. Rename one.",
                    name.to_string_lossy()
                )));
            }
        }
    }
    if files.swift.is_empty() {
        return Err(Failure::check(format!(
            "host.{host}.widgetBundle names `{name}`, which holds no Swift file. Name the folder beside app.json that holds the extension's `@main` WidgetBundle."
        )));
    }
    Ok(files)
}

pub(crate) fn check(app: &Path, manifest: &contract::Manifest) -> Result<()> {
    files(app, manifest).map(drop)
}

/// Use the same bundle identity, version and groups as the generated extension.
pub(super) fn package(
    ctx: &SwiftLinkInputs<'_>,
    opts: &PlistOptions,
    app: &Entitlements,
) -> Result<bool> {
    let_or_return!(Some(files) = files(ctx.app_dir, ctx.manifest)? => Ok(false));
    let extension = ctx.bundle.join(EXTENSION);
    let info = extension_info(opts, ctx.options.simulator);
    publication::prepare_extension(&extension, &info)?;
    files.copy_resources(&extension)?;
    catalogs(ctx, opts, &files.catalogs, &extension)?;

    let mut args = strings(&["--sdk", ctx.sdk_name]);
    args.extend(swift_link::optimized_module(NAME, "5", ctx.sdk, ctx.triple));
    source_paths(&mut args, ctx.swift_cache_root, ctx.sdk);
    if let Some(name) = product(ctx.manifest) {
        let build = native_views::local::Build {
            out: &ctx.out.join("WidgetSDK").join(name),
            cache: ctx.swift_cache_root,
            resources: &extension,
            sdk: ctx.sdk,
            sdk_name: ctx.sdk_name,
            triple: ctx.triple,
            has_exact_modules: false,
        };
        ctx.own
            .packages
            .attach_widget_product(name, &build, &mut args)
            .map_err(Failure::check)?;
    }
    fs::write(ctx.out.join("protocols.json"), INTENTS)?;
    collect(ctx, &mut args, "widget");
    args.extend(files.swift.iter().map(|file| file.display().to_string()));
    let executable = extension.join(NAME);
    args.extend(["-o".into(), executable.display().to_string()]);
    let sections = swift_link::link_extension(
        &mut args,
        &extension,
        ctx.options.simulator,
        &app.widget_extension(ctx.manifest),
    )?;
    let symbols = swift_link::device_symbols(&mut args, ctx.options);
    run_swift(&args, ctx.swift_cache_root)?;
    if let Some(path) = symbols {
        swift_link::save_dsym(
            &executable,
            &path.with_file_name(format!("{NAME}.appex.dSYM")),
        )?;
    }
    sections.remove()?;
    let system = (ctx.minimum_os, ctx.triple);
    extract(ctx, system, &extension, NAME, "widget", &files.swift)?;
    publication::finish_extension(&extension, &executable, ctx.options.simulator)?;
    Ok(true)
}

/// Compile the asset catalogs into the extension's `Assets.car`.
fn catalogs(
    ctx: &SwiftLinkInputs<'_>,
    opts: &PlistOptions,
    catalogs: &[PathBuf],
    extension: &Path,
) -> Result<()> {
    return_if!(catalogs.is_empty() => Ok(()));
    let mut args = module_pack::icon_args(ctx.sdk_name, ctx.minimum_os, &opts.device_family);
    args.extend(catalogs.iter().map(|path| path.display().to_string()));
    args.extend(["--compile".into(), extension.display().to_string()]);
    run("xcrun", &args).map(drop)
}

#[cfg(test)]
#[path = "own_tests.rs"]
mod tests;

//! Builds an app's Rust providers and connects each one to Kotlin (LLP 1172.008.003 D3).
use crate::game::check_needed;
use crate::hybrid_verify::native::{DIR, PLATFORM};
use crate::{
    verify::{self, elf},
    Result,
};
use exact_module_schema::{
    codegen,
    local::{
        self,
        rust::{
            self,
            build::{self, Provider},
        },
    },
    ModuleSchema, Target,
};
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeSet, HashSet},
    env, fs,
    path::Path,
};

pub(super) const KOTLIN: &str = include_str!("../../../../modules/android-runtime/RustModule.kt");
const NATIVE: &str = include_str!("../../../../modules/android-runtime/rust_module.rs");
const TARGET: &str = "aarch64-linux-android";
const PREFIX: &str = "lib/arm64-v8a/libexact_module_";

/// The root of the crate that Cargo builds. The provider keeps its own path in diagnostics.
const ENTRY: &str = r#"#[allow(dead_code)]
mod api;
#[path = "ModuleSource"]
mod implementation;
#[allow(dead_code)]
mod module;
mod native;

use native::{Env, Object};

#[unsafe(export_name = "ModuleClass_open")]
unsafe extern "system" fn open(env: Env, _: Object, folder: Object) -> i64 {
    unsafe { native::open::<api::Provider>(env, folder) }
}

#[unsafe(export_name = "ModuleClass_invoke")]
unsafe extern "system" fn invoke(
    env: Env,
    _: Object,
    provider: i64,
    operation: Object,
    arguments: Object,
    cancelled: Object,
) -> Object {
    unsafe {
        native::invoke::<api::Provider>(
            env, provider, api::arguments, operation, arguments, cancelled,
        )
    }
}

#[unsafe(export_name = "ModuleClass_cancel")]
unsafe extern "system" fn cancel(env: Env, _: Object, cancelled: Object) {
    unsafe { native::cancel(env, cancelled) }
}

#[unsafe(export_name = "ModuleClass_free")]
unsafe extern "system" fn free(_: Env, _: Object, provider: i64) {
    unsafe { native::free::<api::Provider>(provider) }
}
"#;

fn identifier(slug: &str) -> String {
    slug.replace('-', "_")
}

/// The name that the Java VM looks for has `_1` for an underscore of the package.
fn native_class(slug: &str) -> String {
    format!("Java_exact_local_{}_RustProvider", slug.replace('-', "_1"))
}

pub(super) struct Library {
    provider: Provider,
    api: String,
}

impl Library {
    /// None if the module's provider for Android is in Kotlin.
    pub(super) fn select(app: &Path, schema: &ModuleSchema) -> Result<Option<Self>> {
        if !rust::selected(schema, Target::Android) {
            return Ok(None);
        }
        let module = app.join("modules").join(local::slug(&schema.package_id)?);
        let inputs = rust::inputs(&module)?;
        Ok(Some(Self {
            provider: Provider::new(module.join("rust"), inputs)?,
            api: codegen::generate_rust_provider(schema).map_err(|error| {
                format!("{error}. To keep the declaration, add a Kotlin provider in android/")
            })?,
        }))
    }

    /// The class that calls the library and the function that every module has for its calls.
    pub(super) fn kotlin(&self) -> String {
        let slug = self.provider.package();
        let package = local::kotlin_package(&slug);
        format!(
            "package {package}

import exact.android.*
import java.nio.ByteBuffer

internal class RustProvider : exact.android.app.RustModule(\"{slug}\") {{
    external override fun open(folder: ByteArray): Long
    external override fun invoke(
        provider: Long, operation: ByteArray, arguments: ByteArray, cancelled: ByteBuffer,
    ): ByteArray?
    external override fun cancel(cancelled: ByteBuffer)
    external override fun free(provider: Long)
}}

internal suspend fun invokeExact(
    context: ExactModuleContext, operation: String, bytes: ByteArray, command: ExactCommand,
    emit: suspend (ByteArray, Boolean) -> Unit,
): ByteArray = context.service(RustProvider::class.java) {{ RustProvider() }}.call(context, operation, bytes)
"
        )
    }

    /// Put the library in `out`, for Android or for the computer that runs a test.
    pub(super) fn build(&self, cache: &Path, target: &str, out: &Path) -> Result<()> {
        // Another app that shares this cache can have a module of the same name.
        let app = self.provider.app().as_os_str();
        let key = Sha256::digest(app.as_encoded_bytes()).into();
        let (cache, _lease) = exact_native_cache::workspace(cache, key, 4)
            .map_err(|e| format!("{}: {e}", cache.display()))?;
        let slug = self.provider.package();
        let name = format!("libexact_module_{}", identifier(&slug));
        let tools = [
            "ANDROID_NDK_ROOT",
            "AR_aarch64_linux_android",
            "CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER",
            "CC_aarch64_linux_android",
            "CXX_aarch64_linux_android",
        ]
        .map(|name| (name, env::var_os(name)));
        let mut variables: Vec<_> = tools
            .iter()
            .filter_map(|(name, value)| Some((*name, value.as_deref()?)))
            .collect();
        // The unstripped library gives a crash report its lines.
        variables.extend([
            ("CARGO_PROFILE_RELEASE_DEBUG", "line-tables-only".as_ref()),
            ("CARGO_PROFILE_RELEASE_STRIP", "none".as_ref()),
        ]);
        // Play needs both, and an older NDK leaves them out.
        let link = ["-z,max-page-size=16384", "--build-id=sha1"];
        let link = link.map(|argument| format!("-Clink-arg=-Wl,{argument}"));
        let library = self.provider.build(&build::Library {
            // Not the slug alone, because Cargo's folder beside this one is `target`.
            stage: &cache.join(&name),
            target,
            kind: "cdylib",
            entry: &ENTRY.replace("ModuleClass", &native_class(&slug)),
            sources: &[
                ("api.rs", &self.api),
                ("module.rs", build::MODULE),
                ("native.rs", NATIVE),
            ],
            variables: &variables,
            arguments: if target == TARGET { &link } else { &[] },
        })?;
        let extension = library.extension().unwrap_or_default();
        let copy = out.join(name).with_extension(extension);
        fs::copy(&library, copy).map_err(|e| format!("{}: {e}", library.display()))?;
        Ok(())
    }
}

/// Build the library of each Rust module that the plan uses, with symbols, in `out`.
pub fn build_rust_modules(
    plan: &exact_plan::Plan,
    app: &Path,
    cache: &Path,
    out: &Path,
) -> Result<()> {
    build_modules(plan, app, cache, TARGET, out)
}

pub(crate) fn build_modules(
    plan: &exact_plan::Plan,
    app: &Path,
    cache: &Path,
    target: &str,
    out: &Path,
) -> Result<()> {
    let app = app.canonicalize().map_err(|e| e.to_string())?;
    fs::create_dir_all(cache).map_err(|e| format!("{}: {e}", cache.display()))?;
    for id in local::native_packages(plan)?.into_values() {
        if local::app_owned(id) {
            let schema = local::load(&app, id, Target::Android)?;
            if let Some(library) = Library::select(&app, &schema)? {
                library.build(cache, target, out)?;
            }
        }
    }
    Ok(())
}

pub(crate) fn is_library(entry: &str) -> bool {
    entry.starts_with(PREFIX) && entry.ends_with(".so")
}

/// The modules of the app itself that its plan names.
pub(crate) fn app_modules(plan: &exact_plan::Plan) -> BTreeSet<&str> {
    let ids = plan.package_extensions().into_values();
    ids.filter(|id| local::app_owned(id)).collect()
}

/// Check the staged directory of a Play build, because Play makes the APKs itself.
pub(crate) fn check_stage(
    stage: &Path,
    plan: &exact_plan::Plan,
    classes: &HashSet<String>,
    read: impl Fn(&str) -> Result<[String; 2]>,
) -> Result<()> {
    let mut names = Vec::new();
    for file in fs::read_dir(stage.join(DIR)).map_err(|e| e.to_string())? {
        let name = file.map_err(|e| e.to_string())?.file_name();
        names.push(format!("{DIR}{}", name.display()));
    }
    for name in names.iter().filter(|name| is_library(name)) {
        let data = fs::read(stage.join(name)).map_err(|e| format!("Cannot read {name}: {e}"))?;
        elf(&data).map_err(|e| format!("{name}: {e}"))?;
    }
    let names = names.iter().map(String::as_str);
    check_libraries(&app_modules(plan), names, classes, read)
}

/// A module in Rust needs its library and the class that calls it. No other library has a place.
/// `read` gives what a library needs and what it exports.
pub(crate) fn check_libraries<'a>(
    modules: &BTreeSet<&str>,
    entries: impl Iterator<Item = &'a str>,
    classes: &HashSet<String>,
    read: impl Fn(&str) -> Result<[String; 2]>,
) -> Result<()> {
    let mut libraries: BTreeSet<_> = entries.filter(|name| is_library(name)).collect();
    for id in modules {
        let slug = local::slug(id)?;
        let package = identifier(slug);
        let entry = format!("{PREFIX}{package}.so");
        let called = classes.contains(&format!("exact.local.{package}.RustProvider"));
        reject_if!(called != libraries.remove(&*entry) =>
            "{entry} disagrees with the provider in the DEX. Rebuild the app.");
        if !called {
            continue;
        }
        let [needed, exports] = read(&entry)?;
        check_needed(&entry, &needed, &PLATFORM)?;
        let mut exports: BTreeSet<_> = verify::export_names(&exports).collect();
        for call in ["open", "invoke", "cancel", "free"] {
            let name = format!("{}_{call}", native_class(slug));
            reject_if!(!exports.remove(&*name) =>
                "{entry} does not export {name}. Rebuild the app.");
        }
        // The Java VM looks for such a name in every library that it loads.
        exports.retain(|name| name.starts_with("Java_") || name.starts_with("JNI_On"));
        if let Some(name) = exports.first() {
            bail!("{entry} exports {name}, which Android can call without the app's module. Drop the crate or feature that defines it, or add a Kotlin provider in android/");
        }
    }
    if let Some(entry) = libraries.first() {
        bail!("{entry} belongs to no module of the app. Rebuild the app.");
    }
    Ok(())
}

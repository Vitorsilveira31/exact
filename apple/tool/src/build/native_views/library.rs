//! Builds an app's Rust provider and connects it to the module's Swift (LLP 1172.008.003 D3).
use super::local::Build;
use crate::build::swift_args;
#[cfg(target_os = "macos")]
use crate::build::world;
use exact_module_schema::{
    codegen,
    local::rust::build::{self, keep, Provider},
    ModuleSchema, Target,
};
use sha2::{Digest, Sha256};
use std::{
    collections::BTreeSet,
    fs,
    path::{Path, PathBuf},
};

const SWIFT: &str = include_str!("../../../../native-views/ModuleWorker.swift");
const WORKER: &str = include_str!("../../../../native-views/module_worker.rs");

const HEADER: &str = "\
#include <stddef.h>
#include <stdint.h>
struct exact_module_worker;
struct exact_module_worker *exact_module_ModuleName_open(const uint8_t *folder, size_t length);
void exact_module_ModuleName_call(struct exact_module_worker *worker, uint64_t ticket, const uint8_t *operation, size_t operation_length, const uint8_t *fields, size_t fields_length, void *owner, void (*reply)(void *owner, uint32_t status, const uint8_t *bytes, size_t length));
void exact_module_ModuleName_cancel(struct exact_module_worker *worker, uint64_t ticket);
void exact_module_ModuleName_close(struct exact_module_worker *worker);
";

/// The root of the crate that Cargo builds. The provider keeps its own path in diagnostics.
const ENTRY: &str = r#"#[allow(dead_code)]
mod api;
#[path = "ModuleSource"]
mod implementation;
mod json;
#[allow(dead_code)]
mod module;
mod worker;

use std::{ffi::c_void, slice};
use worker::{Answer, Reply, Worker};

unsafe fn text(bytes: *const u8, length: usize) -> String {
    if bytes.is_null() {
        return String::new();
    }
    String::from_utf8_lossy(unsafe { slice::from_raw_parts(bytes, length) }).into_owned()
}

#[unsafe(export_name = "exact_module_ModuleName_open")]
unsafe extern "C" fn open(folder: *const u8, length: usize) -> Box<Worker> {
    Box::new(Worker::open::<api::Provider>(unsafe { text(folder, length) }.into()))
}

#[unsafe(export_name = "exact_module_ModuleName_call")]
unsafe extern "C" fn call(
    worker: &Worker,
    ticket: u64,
    operation: *const u8,
    operation_length: usize,
    fields: *const u8,
    fields_length: usize,
    owner: *mut c_void,
    reply: Answer,
) {
    unsafe {
        worker.call(
            ticket,
            text(operation, operation_length),
            text(fields, fields_length),
            Reply::new(owner, reply),
        )
    }
}

#[unsafe(export_name = "exact_module_ModuleName_cancel")]
extern "C" fn cancel(worker: &Worker, ticket: u64) {
    worker.cancel(ticket)
}

#[unsafe(export_name = "exact_module_ModuleName_close")]
extern "C" fn close(_: Box<Worker>) {}
"#;

pub(super) struct Library {
    provider: Provider,
    api: String,
}

/// What the app's link and the module's Swift need from a built library.
pub(super) struct Built {
    pub(super) link: Vec<String>,
    pub(super) interface: PathBuf,
}

impl Library {
    pub(super) fn new(
        schema: &ModuleSchema,
        host: Target,
        directory: PathBuf,
        inputs: BTreeSet<PathBuf>,
    ) -> Result<Self, String> {
        Ok(Self {
            provider: Provider::new(directory, inputs)?,
            api: codegen::generate_rust_provider(schema).map_err(|error| {
                let folder = host.as_str();
                format!("{error}. To keep the declaration, add a Swift provider in {folder}/")
            })?,
        })
    }

    fn interface_name(module: &str) -> String {
        format!("ExactRust_{module}")
    }

    pub(super) fn swift(&self, module: &str) -> String {
        let source = SWIFT
            .replace("moduleName", module)
            .replace("module-folder", &self.provider.package());
        format!("internal import {}\n{source}", Self::interface_name(module))
    }

    pub(super) fn build(&self, module: &str, ctx: &Build<'_>) -> Result<Built, String> {
        let target = match ctx.sdk_name {
            "iphoneos" => "aarch64-apple-ios",
            "iphonesimulator" => "aarch64-apple-ios-sim",
            "macosx" => "aarch64-apple-darwin",
            other => return Err(format!("no Rust target for the {other} SDK")),
        };
        let minimum = ctx
            .triple
            .trim_start_matches("arm64-apple-ios")
            .trim_start_matches("arm64-apple-macos")
            .trim_end_matches("-simulator");
        let interface = ctx.out.join(format!("{module}Rust"));
        fs::create_dir_all(&interface).map_err(|e| e.to_string())?;
        keep(
            &interface.join("module.modulemap"),
            &format!(
                "module {} {{ header \"calls.h\" }}\n",
                Self::interface_name(module)
            ),
        )?;
        keep(
            &interface.join("calls.h"),
            &HEADER.replace("ModuleName", module),
        )?;
        // Another app that shares this cache can have a module of the same name.
        let app = self.provider.app().as_os_str();
        let key = Sha256::digest(app.as_encoded_bytes()).into();
        let (cache, _lease) = exact_native_cache::workspace(&ctx.cache.join("rust"), key, 4)
            .map_err(|e| format!("{}: {e}", ctx.cache.display()))?;
        let (archive, libraries) = self.archive(module, &cache, target, minimum)?;
        let object = ctx.out.join(format!("{module}Rust.o"));
        isolate(&archive, target, minimum, module, &object)?;
        let mut link = vec![object.display().to_string()];
        // A library name such as -language-mode can also be a Swift driver option.
        link.extend(swift_args("-Xlinker", libraries.split_whitespace()));
        Ok(Built { link, interface })
    }

    fn archive(
        &self,
        module: &str,
        cache: &Path,
        target: &str,
        minimum: &str,
    ) -> Result<(PathBuf, String), String> {
        // The compiler runs in the provider's folder, so it needs the whole path.
        let stage = cache.canonicalize().map_err(|e| e.to_string())?;
        let stage = stage.join(module);
        let libraries = stage.join(format!("libraries-{target}.txt"));
        crate::raise_open_file_limit();
        let oldest = if target.ends_with("-darwin") {
            "MACOSX_DEPLOYMENT_TARGET"
        } else {
            "IPHONEOS_DEPLOYMENT_TARGET"
        };
        let archive = self.provider.build(&build::Library {
            stage: &stage,
            target,
            kind: "staticlib",
            entry: &ENTRY.replace("ModuleName", module),
            sources: &[
                ("api.rs", &self.api),
                ("json.rs", build::JSON),
                ("module.rs", build::MODULE),
                ("worker.rs", WORKER),
            ],
            variables: &[(oldest, minimum.as_ref())],
            arguments: &[
                // Put the provider's own code in one member. The calls need it, so `isolate` takes
                // it all.
                "-Ccodegen-units=1".into(),
                format!("--print=native-static-libs={}", libraries.display()),
            ],
        })?;
        let libraries =
            fs::read_to_string(&libraries).map_err(|e| format!("{}: {e}", libraries.display()))?;
        Ok((archive, libraries))
    }
}

/// The app and each library have their own Rust standard library. Take the members that the four
/// calls need or that Rust marks, and hide every other name.
#[cfg(target_os = "macos")]
fn isolate(
    archive: &Path,
    target: &str,
    minimum: &str,
    module: &str,
    object: &Path,
) -> Result<(), String> {
    let calls = ["call", "cancel", "close", "open"].map(|n| format!("_exact_module_{module}_{n}"));
    // The linker would otherwise add the absolute archive path to its debug map.
    let mut select = vec!["-S", "-exported_symbol", UNWINDER];
    for call in &calls {
        select.extend(["-u", call, "-exported_symbol", call]);
    }
    // A program keeps these although no code names them, such as a function that runs as it opens.
    // With `-force_load` instead, the app could not drop the unused code of the standard library.
    let names = world::xcrun(&["nm", "-gUm", "--no-llvm-bc"], &[archive]);
    let names = names.map_err(|e| e.to_string())?;
    for line in names.lines().filter(|n| n.contains("[no dead strip]")) {
        select.extend(["-u", line.rsplit(' ').next().unwrap_or_default()]);
    }
    world::prelink(archive, target, Some(minimum), &select, object).map_err(|e| e.to_string())?;
    let mut bytes = fs::read(object).map_err(|e| format!("{}: {e}", object.display()))?;
    yield_unwinder(&mut bytes).ok_or_else(|| format!("{}: no {UNWINDER}", object.display()))?;
    fs::write(object, bytes).map_err(|e| format!("{}: {e}", object.display()))
}

#[cfg(target_os = "macos")]
const UNWINDER: &str = "_rust_eh_personality";

/// Apple's linker accepts three unwinders in one app, and C++ and Objective-C may need two. Make
/// this definition weak so the app and all its providers share one Rust unwinder.
#[cfg(target_os = "macos")]
fn yield_unwinder(object: &mut [u8]) -> Option<()> {
    const SYMBOLS: usize = 2;
    let word = |object: &[u8], at: usize| {
        let bytes = object.get(at..at + 4)?.try_into().ok()?;
        Some(u32::from_le_bytes(bytes) as usize)
    };
    let unwinder = format!("{UNWINDER}\0");
    let mut command = 32;
    for _ in 0..word(object, 16)? {
        if word(object, command)? != SYMBOLS {
            command += word(object, command + 4)?;
            continue;
        }
        let [symbols, count, names] = [8, 12, 16].map(|field| word(object, command + field));
        let (symbols, names) = (symbols?, names?);
        for symbol in (0..count?).map(|index| symbols + index * 16) {
            let name = names + word(object, symbol)?;
            let debugging = object.get(symbol + 4)? & 0xe0 != 0;
            if !debugging && object.get(name..)?.starts_with(unwinder.as_bytes()) {
                object[symbol + 6] |= 0x80;
                return Some(());
            }
        }
    }
    None
}

#[cfg(not(target_os = "macos"))]
fn isolate(_: &Path, _: &str, _: &str, module: &str, _: &Path) -> Result<(), String> {
    Err(format!(
        "{module} is written in Rust. Build the app on a Mac"
    ))
}

#[cfg(test)]
#[path = "library_tests.rs"]
mod tests;

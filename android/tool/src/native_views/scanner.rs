//! The camera view of `@exact/barcode-scanner`. ZXing reads its pictures.

use super::{libraries::Libraries, Result};
use exact_module_schema::{local, ModuleSchema};
use sha2::{Digest, Sha256};
use std::{collections::BTreeMap, path::Path};

pub(super) const ID: &str = local::scanner::PACKAGE_ID;
pub(super) const KOTLIN_PACKAGE: &str = "exact.modules.exact_barcode_scanner";

macro_rules! files {
    ($dir:literal: $($name:literal),*) => {
        [$(($name, include_str!(concat!(
            "../../../../modules/packages/barcode-scanner/android/", $dir, $name
        )))),*]
    };
}
/// An app without the view needs only the first one, for `getSupportedFormats`.
const SOURCES: [(&str, &str); 5] = files![
    "": "Formats.kt", "BarcodeScanner.kt", "Camera.kt", "Codes.kt", "Sightings.kt"
];
const PROJECT: [(&str, &str); 4] = files![
    "zxing/": "build.gradle", "settings.gradle", "gradle.lockfile", "gradle/verification-metadata.xml"
];
/// What the package and its library may add to an app's manifest.
const REVIEWED: [(&str, &str); 1] = files!["zxing/": "AndroidManifest.xml"];

/// Whether the app places the view.
pub(super) fn used(plan: &exact_plan::Plan) -> bool {
    let mut views = plan.views.iter();
    views.any(|view| plan.str(view.package) == local::SCANNER_PROVIDER)
}

/// The Kotlin files of a linked schema.
pub(super) fn sources(schema: &ModuleSchema) -> &'static [(&'static str, &'static str)] {
    if schema.views.is_empty() {
        &SOURCES[..1]
    } else {
        &SOURCES
    }
}

/// The package's row in the release record, with the digest of its sources and library.
pub(super) fn record(plan: &exact_plan::Plan) -> Result<(ModuleSchema, BTreeMap<String, String>)> {
    let mut hash = Sha256::new();
    for (_, text) in SOURCES.iter().chain(&PROJECT).chain(&REVIEWED) {
        hash.update(Sha256::digest(text));
    }
    let digest = format!("{:x}", hash.finalize());
    Ok((local::scanner::linked(plan)?, [(ID.into(), digest)].into()))
}

pub(super) fn link(libraries: &mut Libraries, dir: &Path, min_sdk: u32) -> Result<()> {
    libraries
        .link_package(ID, &PROJECT, REVIEWED[0].1, None, dir, min_sdk)
        .map_err(|e| format!("The barcode scanner links ZXing with Gradle on Android. {e}"))
}

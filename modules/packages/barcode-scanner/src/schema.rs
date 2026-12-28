//! A live camera view that reports the codes it sees (LLP 1172.008.000 §3.5).
use super::*;

pub const PACKAGE_ID: &str = "@exact/barcode-scanner";
/// The view for the web. `@decoder` stands for the address of the published [`DECODER`].
const WEB: &str = include_str!("../web/scanner.mjs");
/// The worker for browsers that cannot read codes. It needs `zxing-wasm` in the app.
pub const DECODER: &str = include_str!("../web/decoder.mjs");

const VIEW: &str = "core";
/// The slice of [`SUPPORTED`]. It needs no grant and links no camera.
const NAMES: &str = "formats";
const SUPPORTED: &str = "getSupportedFormats";
/// Declares the Swift module of an app that places no view.
const VIEWLESS: &str = "swift/Viewless.swift";

/// The names of the Barcode Detection API (<https://wicg.github.io/shape-detection-api/>).
const FORMATS: [&str; 13] = [
    "aztec",
    "codabar",
    "code_39",
    "code_93",
    "code_128",
    "data_matrix",
    "ean_8",
    "ean_13",
    "itf",
    "pdf417",
    "qr_code",
    "upc_a",
    "upc_e",
];

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("scanner interface");
    let mut schema = interface.schema;
    schema.kind = ModuleKind::FirstParty;
    schema.version = env!("CARGO_PKG_VERSION").into();
    schema.doc = "A live camera view that reports the codes it sees.".into();
    let enumeration = |name: &str, members: &[&str], doc: &str| EnumDecl {
        name: name.into(),
        members: members.iter().map(|&m| m.into()).collect(),
        doc: doc.into(),
    };
    schema.enums = vec![
        enumeration("BarcodeFormat", &FORMATS, "A kind of barcode."),
        enumeration(
            "FacingMode",
            &["environment", "user"],
            "The camera that looks away from the person, or at the person.",
        ),
        enumeration(
            "ScannerReason",
            &["denied", "missing", "failed"],
            "No permission, no camera, or a camera that does not start.",
        ),
    ];
    let provider = &mut schema.providers[0];
    provider.default_for_targets = vec![Target::Ios, Target::Macos, Target::Android, Target::Web];
    provider.targets = Target::ALL
        .into_iter()
        .map(|target| {
            let binding = match target {
                Target::Ios | Target::Macos => Some("AVCaptureMetadataOutput"),
                Target::Android => Some("CameraDevice"),
                Target::Web => Some("BarcodeDetector"),
                _ => None,
            };
            TargetSupport {
                target,
                supported: binding.is_some(),
                min_os: None,
                binding: binding.map(Into::into),
                refusal_reason: binding.is_none().then(|| {
                    "The live scanner runs on iOS, macOS, Android and the web. Offer a text field for the code here."
                        .into()
                }),
                predicates: vec![],
                receipt_class: ReceiptClass::Attended,
            }
        })
        .collect();
    let slice = &mut schema.slices[0];
    slice.link_unit = "exact_pkg_barcode_scanner_core".into();
    let mut names = SliceDecl {
        name: NAMES.into(),
        link_unit: "exact_pkg_barcode_scanner_formats".into(),
        grants: vec![],
        contributions: vec![BundleContribution::AdapterSources {
            target: Target::Android,
            paths: vec!["android/Formats.kt".into()],
        }],
        ..slice.clone()
    };
    slice.contributions.extend([
        BundleContribution::AndroidPermission {
            name: "android.permission.CAMERA".into(),
        },
        BundleContribution::AdapterSources {
            target: Target::Android,
            paths: vec![
                "android/BarcodeScanner.kt".into(),
                "android/Camera.kt".into(),
                "android/Codes.kt".into(),
                "android/Formats.kt".into(),
                "android/Sightings.kt".into(),
            ],
        },
    ]);
    for target in [Target::Ios, Target::Macos] {
        names
            .contributions
            .push(BundleContribution::AdapterSources {
                target,
                paths: vec![
                    "swift/Formats.swift".into(),
                    "swift/SupportedFormats.swift".into(),
                    VIEWLESS.into(),
                ],
            });
        slice
            .contributions
            .push(BundleContribution::AdapterSources {
                target,
                paths: vec![
                    "swift/BarcodeScanner.swift".into(),
                    "swift/Camera.swift".into(),
                    "swift/Formats.swift".into(),
                    "swift/Sightings.swift".into(),
                ],
            });
    }
    schema.slices.push(names);
    schema.operations[0].slice = NAMES.into();
    schema
}

/// The parts that the plan uses: the view, the list of formats, or both.
pub fn linked(plan: &exact_plan::Plan) -> Result<ModuleSchema, String> {
    let declaration = include_bytes!("../../../registry/declarations/barcode-scanner.json");
    let digest = crate::digest::sha256_hex(declaration);
    let request = |slice: &str| format!("schema:{slice}:{digest}");
    let views: Vec<_> = plan
        .views
        .iter()
        .filter(|v| plan.str(v.package) == SCANNER_PROVIDER)
        .collect();
    let calls: Vec<_> = plan
        .modules
        .iter()
        .filter(|m| plan.str(m.package) == SCANNER_PROVIDER)
        .collect();
    let mut schema = schema();
    let tag = view_tag(SCANNER_PROVIDER, &schema.views[0].name);
    let current = views.len() + calls.len() > 0
        && views.len() < 2
        && views
            .iter()
            .all(|v| plan.str(v.extension) == request(VIEW) && plan.str(v.tag) == tag)
        && calls
            .iter()
            .all(|m| plan.str(m.request) == request(NAMES) && plan.str(m.declared) == SUPPORTED);
    if !current {
        return Err(format!(
            "Recompile the app with the installed {PACKAGE_ID} schema."
        ));
    }
    if calls.is_empty() {
        schema.slices.retain(|s| s.name != NAMES);
        schema.operations.clear();
    }
    if views.is_empty() {
        schema.slices.retain(|s| s.name != VIEW);
        schema.views.clear();
    }
    Ok(schema)
}

/// The Swift files of a [`linked`] schema.
pub(super) fn sources(schema: &ModuleSchema, target: Target) -> BTreeSet<&str> {
    let slices = schema.slices.iter();
    slices
        .filter_map(|s| s.adapter_sources(target))
        .flatten()
        .map(String::as_str)
        .filter(|path| schema.views.is_empty() || *path != VIEWLESS)
        .collect()
}

/// The page's module for a [`linked`] schema. Only the view needs the address of the [`DECODER`].
pub fn web(schema: &ModuleSchema, decoder: &str) -> String {
    let mut source = format!("const FORMATS = {FORMATS:?};\n");
    if !schema.views.is_empty() {
        source += &WEB.replace("@decoder", decoder);
    }
    if !schema.operations.is_empty() {
        // The decoder reads every format where the browser cannot.
        source += &format!("export const {SUPPORTED} = async () => FORMATS;\n");
    }
    source
}

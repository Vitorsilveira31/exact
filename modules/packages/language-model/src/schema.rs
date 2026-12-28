//! Access to the system's local model (LLP 1133.016).
use super::*;

pub const PACKAGE_ID: &str = "@exact/language-model";
pub const STREAM: &str = "promptStreaming";
pub const DOWNLOAD: &str = "download";
const STATUS: &str = "status";
const PROMPT: &str = "prompt";

pub fn schema() -> ModuleSchema {
    let (interface, _) = parse::read(include_str!("../module.contract"), PACKAGE_ID)
        .expect("language model interface");
    let mut schema = interface.schema;
    schema.doc =
        "Check the on-device model and stream one answer without a network fallback.".into();
    native_targets(
        &mut schema,
        |target| match target {
            Target::Ios | Target::Macos => Some(("FoundationModels", None)),
            Target::Android => Some(("com.google.mlkit.genai.prompt.Generation", None)),
            _ => None,
        },
        "Use @exact/language-model on iOS, macOS or Android. On this host, omit local generation.",
    );
    for target in &mut schema.providers[0].targets {
        if matches!(target.target, Target::Ios | Target::Macos) {
            target.predicates.push(SupportPredicate {
                field: SLICE_PREDICATE.into(),
                allowed_values: vec![STATUS.into(), PROMPT.into()],
            });
            target.refusal_reason = Some("Use downloadModel only on Android. On Apple devices the system manages installation. Check availability instead.".into());
        }
    }
    schema.operations[0].slice = STATUS.into();
    schema.operations[1].slice = DOWNLOAD.into();
    schema.streams[0].slice = PROMPT.into();
    let core = schema.slices.pop().unwrap();
    for (slice, source) in [
        (STATUS, "Availability"),
        (PROMPT, "Prompt"),
        (DOWNLOAD, "Download"),
    ] {
        schema.slices.push(SliceDecl {
            name: slice.into(),
            link_unit: format!("exact_pkg_language_model_{slice}"),
            contributions: schema.providers[0]
                .targets
                .iter()
                .filter(|row| row.refusal_for_slice(slice).is_none())
                .map(|row| {
                    let target = row.target;
                    let (dir, ext) = if target == Target::Android {
                        ("android", "kt")
                    } else {
                        ("swift", "swift")
                    };
                    BundleContribution::AdapterSources {
                        target,
                        paths: vec![
                            format!("{dir}/Model.{ext}"),
                            format!("{dir}/{source}.{ext}"),
                        ],
                    }
                })
                .collect(),
            ..core.clone()
        });
    }
    schema
}

pub fn linked(plan: &exact_plan::Plan, id: &str) -> Result<ModuleSchema, String> {
    linked_slice(
        plan,
        id,
        schema(),
        &[
            (STATUS, &["availability"]),
            (PROMPT, &[STREAM]),
            (DOWNLOAD, &["downloadModel"]),
        ],
        include_bytes!("../../../registry/declarations/language-model.json"),
    )
}

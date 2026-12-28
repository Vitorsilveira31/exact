//! Hinge input is independent of viewport geometry (LLP 1245.000 S1).
use super::*;

pub const PACKAGE_ID: &str = "@exact/sensors";
pub const HINGE: &str = "hingeChanges";

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("sensors interface");
    let mut schema = interface.schema;
    schema.kind = ModuleKind::FirstParty;
    schema.version = env!("CARGO_PKG_VERSION").into();
    schema.doc = "Hinge status and opening angle in degrees.".into();
    let provider = &mut schema.providers[0];
    provider.default_for_targets = vec![Target::Ios, Target::Android];
    provider.targets = Target::ALL
        .into_iter()
        .map(|target| {
            let binding = match target {
                Target::Ios => Some("UIHingeInteraction"),
                Target::Android => Some("Sensor.TYPE_HINGE_ANGLE"),
                _ => None,
            };
            TargetSupport {
                target,
                supported: binding.is_some(),
                min_os: None,
                binding: binding.map(String::from),
                refusal_reason: binding.is_none().then(|| {
                    "Use hingeChanges on iOS or Android. Offer a page control here.".into()
                }),
                predicates: vec![],
                receipt_class: ReceiptClass::Unattended,
            }
        })
        .collect();
    let slice = &mut schema.slices[0];
    slice.link_unit = "exact_pkg_sensors_hinge".into();
    slice.contributions = [
        (Target::Ios, "swift/Hinge.swift"),
        (Target::Android, "android/Hinge.kt"),
    ]
    .map(|(target, path)| BundleContribution::AdapterSources {
        target,
        paths: vec![path.into()],
    })
    .into();
    schema
}

pub fn linked(plan: &exact_plan::Plan, id: &str) -> Result<ModuleSchema, String> {
    linked_slice(
        plan,
        id,
        schema(),
        &[("core", &[HINGE])],
        include_bytes!("../../../registry/declarations/sensors.json"),
    )
}

pub fn is_hinge(plan: &exact_plan::Plan, source: &str) -> bool {
    plan.module_named(source).is_some_and(|m| {
        provider_interface(plan.str(m.package)) == PACKAGE_ID && plan.str(m.declared) == HINGE
    })
}

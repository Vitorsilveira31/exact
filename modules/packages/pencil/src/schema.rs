use super::*;

pub const PACKAGE_ID: &str = "@exact/pencil";

const REFUSAL: &str = "Use pencil-interaction only on iOS. Offer tool buttons on this host.";

pub fn schema() -> ModuleSchema {
    let (interface, _) = parse::read(include_str!("../module.contract"), PACKAGE_ID)
        .expect("Pencil interaction interface");
    let mut schema = interface.schema;
    schema.kind = ModuleKind::FirstParty;
    schema.version = env!("CARGO_PKG_VERSION").into();
    schema.doc = "Apple Pencil double-tap and squeeze gestures on iPad.".into();
    schema.enums = vec![
        EnumDecl {
            name: "PencilPhase".into(),
            members: ["began", "changed", "ended", "cancelled"]
                .map(String::from)
                .into(),
            doc: "Double taps and discrete squeezes report ended.".into(),
        },
        EnumDecl {
            name: "PencilAction".into(),
            members: [
                "ignore",
                "switchEraser",
                "switchPrevious",
                "showColorPalette",
                "showInkAttributes",
                "showContextualPalette",
                "runSystemShortcut",
            ]
            .map(String::from)
            .into(),
            doc: "The preference in Settings when UIKit delivered this gesture.".into(),
        },
    ];
    let provider = &mut schema.providers[0];
    provider.default_for_targets = vec![Target::Ios];
    provider.targets = Target::ALL
        .into_iter()
        .map(|target| TargetSupport {
            target,
            supported: target == Target::Ios,
            min_os: None,
            binding: (target == Target::Ios).then(|| "UIPencilInteraction".into()),
            refusal_reason: (target != Target::Ios).then(|| REFUSAL.into()),
            predicates: vec![],
            receipt_class: ReceiptClass::Attended,
        })
        .collect();
    let slice = &mut schema.slices[0];
    slice.link_unit = "exact_pkg_pencil_core".into();
    slice
        .contributions
        .push(BundleContribution::AdapterSources {
            target: Target::Ios,
            paths: vec!["swift/Pencil.swift".into()],
        });
    schema
}

pub(super) fn provider(plan: &exact_plan::Plan, target: Target) -> Result<ModuleSchema, String> {
    if target != Target::Ios {
        return Err(REFUSAL.into());
    }
    let declaration = include_bytes!("../../../registry/declarations/pencil.json");
    if !standard_view(PACKAGE_ID).is_some_and(|v| v.placed(plan, declaration)) {
        return Err(format!(
            "Recompile the app with the installed {PACKAGE_ID} schema."
        ));
    }
    Ok(schema())
}

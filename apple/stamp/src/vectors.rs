//! The catalogue an iOS or macOS app reads holds plan-site drawings followed, only when needed,
//! by named Forma templates. All shapes use the same vector record format.
use exact_core_plan::icons::icon_of;
use exact_plan::Plan;
use exact_schema::{Icon, NodeType};
use std::collections::BTreeMap;

/// Each template with its token and the file that names it.
fn templates(plan: &Plan) -> impl Iterator<Item = (&str, &str, Icon<'_>)> {
    plan.icons.iter().filter_map(|row| {
        let icon = icon_of(plan, row)?;
        Some((plan.str(row.name), icon.apple_template()?, icon))
    })
}

pub fn needed(plan: &Plan) -> bool {
    plan.nodes
        .iter()
        .any(|n| n.node_type == NodeType::Svg as u8)
        || has_templates(plan)
}

pub fn has_templates(plan: &Plan) -> bool {
    templates(plan).next().is_some()
}

pub fn bake(plan: &Plan) -> Result<Vec<u8>, String> {
    with_templates(plan, exact_vector::bake_uikit(plan)?)
}

pub fn bake_appkit(plan: &Plan) -> Result<Vec<u8>, String> {
    with_templates(plan, exact_vector::bake_appkit(plan)?)
}

fn with_templates(plan: &Plan, mut bytes: Vec<u8>) -> Result<Vec<u8>, String> {
    fn put(out: &mut Vec<u8>, value: &[u8]) -> Result<(), String> {
        let length = u32::try_from(value.len()).map_err(|_| "icon exceeds the catalogue limit")?;
        out.extend(length.to_le_bytes());
        out.extend(value);
        Ok(())
    }
    let named = template_records(plan)?;
    if !named.is_empty() {
        bytes.extend(
            u32::try_from(named.len())
                .map_err(|_| "too many template icons")?
                .to_le_bytes(),
        );
        for (name, record) in named {
            put(&mut bytes, name.as_bytes())?;
            put(&mut bytes, &record)?;
        }
    }
    Ok(bytes)
}

/// The catalogue finds a template by its file name alone, so two shapes cannot share one.
fn template_records(plan: &Plan) -> Result<BTreeMap<&str, Vec<u8>>, String> {
    let mut shapes = BTreeMap::new();
    let mut records = BTreeMap::new();
    for (token, file, icon) in templates(plan) {
        if let Some((first, shape)) = shapes.insert(file, (token, icon)) {
            if shape != icon {
                return Err(format!(
                    "The icons `{first}` and `{token}` have different shapes in files named {file:?}. Rename one of the files, or give one icon a file of another name in the app's own design."
                ));
            }
            continue;
        }
        let record = exact_vector::lower::template(icon.view_box, icon.path, icon.even_odd)
            .and_then(|r| exact_vector::record::try_encode(&r))
            .map_err(|why| format!("icon {file:?}: {why}"))?;
        records.insert(file, record);
    }
    Ok(records)
}

/// Whether the catalogue can hold every template of the plan.
pub fn check_templates(plan: &Plan) -> Result<(), String> {
    template_records(plan).map(drop)
}

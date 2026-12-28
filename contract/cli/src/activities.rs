//! @ref LLP 1126.001 WP9 — validate nested facts even when the baked list is empty.
use super::BakeError;
use exact_plan::{Plan, TypeKind, TypesId};

pub(super) fn shape(plan: &Plan) -> Result<(), BakeError> {
    for resource in plan
        .resources
        .iter()
        .filter(|r| plan.str(r.source) == "exactActivities")
    {
        for id in plan.type_(resource.ty).fields.iter() {
            let field = plan.field(id);
            let name = plan.str(field.name);
            let valid = match name {
                "activities" => list_of(plan, field.ty, activity),
                "pushToStartActivities" => list_of(plan, field.ty, push_start),
                "pushToStartToken" => optional_text(plan, field.ty),
                _ => plan.type_(field.ty).kind == TypeKind::Bool,
            };
            if !valid {
                return Err(BakeError::Lint {
                    site: None,
                    id: "bake-activities-field",
                    message: format!("`{}`: exactActivities.{name} needs activities: Activity[], pushToStartActivities: PushStart[], pushToStartToken: option<string> or a bool fact; Activity fields are id, kind, state, activityState (string), token (option<string>); PushStart fields are kind, generation, shape (string)", plan.str(resource.name)),
                });
            }
        }
    }
    Ok(())
}

/// Whether the type is a list of records whose every field passes `item`.
fn list_of(plan: &Plan, id: TypesId, item: fn(&Plan, &str, TypesId) -> bool) -> bool {
    let list = plan.type_(id);
    let record = list.elem.map(|id| plan.type_(id));
    list.kind == TypeKind::List
        && record.is_some_and(|record| {
            record.kind == TypeKind::Record
                && record.fields.iter().all(|id| {
                    let field = plan.field(id);
                    item(plan, plan.str(field.name), field.ty)
                })
        })
}

fn activity(plan: &Plan, name: &str, ty: TypesId) -> bool {
    match name {
        "id" | "kind" | "state" | "activityState" => text(plan, ty),
        "token" => optional_text(plan, ty),
        _ => false,
    }
}

fn push_start(plan: &Plan, name: &str, ty: TypesId) -> bool {
    matches!(name, "kind" | "generation" | "shape") && text(plan, ty)
}

fn text(plan: &Plan, id: TypesId) -> bool {
    plan.type_(id).kind == TypeKind::String
}

fn optional_text(plan: &Plan, id: TypesId) -> bool {
    let ty = plan.type_(id);
    ty.kind == TypeKind::Option && ty.elem.is_some_and(|id| text(plan, id))
}

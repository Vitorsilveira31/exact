//! `resource frames = exactFrames() as shape Frames`, the updates of the window and how many were
//! late (LLP 1079.000).
use crate::{CompileError, SourceMap};
use contract_lower::LowerError;
use contract_syntax::{File, Span};
use exact_plan::{Plan, ResourcesId, ResourcesRow, TypeKind, FRAMES};

fn refusal(message: String, span: Span) -> CompileError {
    CompileError::from(LowerError {
        id: "frame-counts",
        message,
        span,
    })
}

/// Refuse arguments, a family or a shape that no host answers.
pub(crate) fn check(file: &File, plan: &Plan) -> Result<(), CompileError> {
    let mut rows = plan.resources.iter();
    let Some(row) = rows.find(|row| plan.str(row.source) == FRAMES && !answers(plan, row)) else {
        return Ok(());
    };
    let name = plan.str(row.name);
    let mut resources = file.components.iter().flat_map(|c| &c.resources);
    let site = resources.find(|r| r.source == FRAMES && r.name == name);
    Err(refusal(
        format!("write `resource {name} = {FRAMES}() as shape Frames`, with `type Frames = {{ updates: number, late: number }}`"),
        site.map_or(Span::default(), |r| r.span),
    ))
}

fn answers(plan: &Plan, row: &ResourcesRow) -> bool {
    let shape = plan.type_(row.ty);
    let mut fields = shape.fields.iter().map(|id| plan.field(id));
    shape.kind == TypeKind::Record
        && row.args.len == 0
        && row.each.len == 0
        && shape.fields.len != 0
        && fields.all(|field| {
            matches!(plan.str(field.name), "updates" | "late")
                && plan.type_(field.ty).kind == TypeKind::Number
        })
}

/// One refusal for each such resource on a host without a counter.
pub(crate) fn refusals(plan: &Plan, target: &str, map: Option<&SourceMap>) -> Vec<CompileError> {
    if target == "android" {
        return Vec::new();
    }
    let instead = match target {
        "ios" => " There `\"frame_health\": {\"mode\": \"core\"}` in app.json shows the late updates of a development build on the device.",
        _ => "",
    };
    let rows = (0..).zip(plan.resources.iter());
    rows.filter(|(_, row)| plan.str(row.source) == FRAMES)
        .map(|(id, row)| {
            let site = map.and_then(|map| map.resource_source(ResourcesId(id)));
            let mut error = refusal(
                format!("`{FRAMES}()` counts screen updates on Android only, not on {target}. Remove `{}` from an app that builds for {target}.{instead}", plan.str(row.name)),
                site.map_or(Span::default(), |(_, span)| span),
            );
            error.file = site.map(|(file, _)| file.into());
            error
        })
        .collect()
}

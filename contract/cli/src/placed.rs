//! `resource placed = placedWidgets(kind="…")`, the choices of the widgets on the Home Screen
//! (LLP 1126.000 D15).
use crate::{CompileError, Manifest, Parameter};
use contract_syntax::{Expr, File, Span};
use exact_plan::{Plan, TypeKind, TypesId, PLACED_WIDGETS};

pub(crate) fn refusal(message: String, span: Span) -> CompileError {
    CompileError::from(contract_lower::LowerError {
        id: "placed-widgets",
        message,
        span,
    })
}

/// The runner reads the argument without its name.
pub(crate) fn name_kinds(file: &mut File) -> Result<(), Vec<CompileError>> {
    let resources = file.components.iter_mut().flat_map(|c| &mut c.resources);
    let mut refused = Vec::new();
    for resource in resources.filter(|r| r.source == PLACED_WIDGETS) {
        match resource.args.as_mut_slice() {
            [Expr::NamedArg(name, kind, _)] if name == "kind" && matches!(**kind, Expr::Str(..)) => {
                resource.args = vec![(**kind).clone()];
            }
            _ => refused.push(refusal(
                format!("write `{PLACED_WIDGETS}(kind=\"…\")` with the `kind` of an entry of `widgets` in app.json"),
                resource.span,
            )),
        }
    }
    if refused.is_empty() {
        Ok(())
    } else {
        Err(refused)
    }
}

/// Why an iOS app that links another session cannot read its placed widgets.
pub const PLACED_ON_IOS: &str = "a standalone iOS app without a collection or canvas drawers";

/// The kinds that the app reads. Each has a `configuration`, and the resource its parameters.
/// `needs` names the app that this one would have to be, if it cannot read any.
pub fn placed_widgets(
    manifest: &Manifest,
    plan: &Plan,
    needs: Option<&str>,
) -> Result<Vec<String>, Vec<CompileError>> {
    let rows = plan.resources.iter();
    let mut rows = rows
        .filter(|row| plan.str(row.source) == PLACED_WIDGETS)
        .peekable();
    if rows.peek().is_none() {
        return Ok(Vec::new());
    }
    let refuse = |message: String| vec![refusal(message, Span::default())];
    if let Some(needs) = needs {
        return Err(refuse(format!(
            "`placedWidgets` needs {needs}. Remove the resource from this build."
        )));
    }
    let widgets = manifest.widgets().map_err(refuse)?;
    let mut kinds = std::collections::BTreeSet::new();
    for row in rows {
        let kind = exact_core_plan::host_facts::literal_target(plan, row).unwrap_or_default();
        let name = plan.str(row.name);
        let widget = widgets.iter().find(|widget| widget.kind == kind);
        let Some(configuration) = widget.and_then(|widget| widget.configuration.as_ref()) else {
            return Err(refuse(format!("resource `{name}`: no entry of `widgets` in app.json has the kind `{kind}` and a `configuration`")));
        };
        if configuration.parameters.iter().any(|p| p.name == "family") {
            return Err(refuse(format!("resource `{name}`: rename the widget parameter `family` to leave room for the widget size")));
        }
        let chosen = configuration.parameters.iter().map(|parameter| {
            let ty = if parameter.entity.is_some() {
                "string?"
            } else {
                "string"
            };
            format!("{}: {ty}", parameter.name)
        });
        let chosen = chosen.collect::<Vec<_>>().join(", ");
        if !reads(plan, row.ty, &configuration.parameters) {
            return Err(refuse(format!("resource `{name}`: `{PLACED_WIDGETS}(kind=\"{kind}\")` answers `{{ readAt: number?, placements: {{ family: string, {chosen} }}[] }}`")));
        }
        kinds.insert(kind.to_owned());
    }
    Ok(kinds.into_iter().collect())
}

/// Whether the shape takes every answer.
fn reads(plan: &Plan, ty: TypesId, parameters: &[Parameter]) -> bool {
    let elem = |ty: TypesId, kind| {
        let row = plan.type_(ty);
        row.elem.filter(|_| row.kind == kind)
    };
    let takes = |ty: TypesId, parameter: &Parameter| {
        let optional = elem(ty, TypeKind::Option);
        let text = plan.type_(optional.unwrap_or(ty));
        let known: Vec<_> = text
            .fields
            .iter()
            .map(|id| plan.str(plan.field(id).name))
            .collect();
        let mut values = parameter.values.iter();
        text.kind == TypeKind::String
            && optional.is_some() == parameter.entity.is_some()
            && (known.is_empty() || !values.any(|(value, _)| !known.contains(&value.as_str())))
    };
    let shape = plan.type_(ty);
    shape.kind == TypeKind::Record
        && shape
            .fields
            .iter()
            .map(|id| plan.field(id))
            .all(|field| match plan.str(field.name) {
                "readAt" => elem(field.ty, TypeKind::Option)
                    .is_some_and(|ty| plan.type_(ty).kind == TypeKind::Number),
                "placements" => elem(field.ty, TypeKind::List).is_some_and(|placement| {
                    let placement = plan.type_(placement);
                    let mut fields = placement.fields.iter().map(|id| plan.field(id));
                    plan.list_maximum(field.ty).is_none()
                        && placement.kind == TypeKind::Record
                        && fields.all(|field| {
                            let name = plan.str(field.name);
                            if name == "family" {
                                let ty = plan.type_(field.ty);
                                return ty.kind == TypeKind::String && ty.fields.len == 0;
                            }
                            let mut parameters = parameters.iter();
                            parameters.any(|p| p.name == name && takes(field.ty, p))
                        })
                }),
                _ => false,
            })
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn check(call: &str, shape: &str) -> Result<Vec<String>, String> {
        check_list(call, shape, "")
    }

    fn check_list(call: &str, shape: &str, bound: &str) -> Result<Vec<String>, String> {
        let source = format!("type Placement = {{ {shape} }}\ntype Placed = {{ readAt: number?, placements: Placement[{bound}] }}\ncomponent App:\n  resource placed = {call} as shape Placed\n  view:\n    text `${{placed.placements.length}}`\n");
        let manifest = Manifest {
            json: json!({"widgets": [
                {"kind": "forecast", "families": ["systemSmall"], "component": "Card",
                    "props": "Props", "refresh": "card", "preview": {},
                    "configuration": {"title": "Card", "parameters": [
                        {"name": "city", "type": "entity", "title": "City", "entity": "city"},
                        {"name": "unit", "type": "enum", "title": "Unit", "values": [
                            {"value": "c", "title": "C"}, {"value": "f", "title": "F"}]}]}},
                {"kind": "plain", "families": ["systemSmall"], "component": "Card",
                    "props": "Props", "refresh": "card", "preview": {}}],
                "intents": {"entities": {"city": {"title": "City", "rows": "cities"}}}}),
            ..Default::default()
        };
        let plan = crate::compile(&source).map_err(|error| error.to_string())?;
        placed_widgets(&manifest, &plan, None).map_err(|errors| errors[0].to_string())
    }

    #[test]
    fn a_resource_reads_the_choices_of_a_widget_that_offers_some() {
        let call = r#"placedWidgets(kind="forecast")"#;
        let error = check_list(call, "family: string", "1").unwrap_err();
        assert!(error.contains("placements:"), "{error}");
        for shape in [
            "family: string, city: string?, unit: string",
            r#"unit: enum<"c", "f">"#,
            "family: string",
        ] {
            assert_eq!(check(call, shape).unwrap(), ["forecast"], "{shape}");
        }
        let answers =
            "answers `{ readAt: number?, placements: { family: string, city: string?, unit: string }[] }`";
        for (call, shape, edit) in [
            (
                r#"placedWidgets("forecast")"#,
                "family: string",
                "write `placedWidgets(kind=",
            ),
            (
                "placedWidgets()",
                "family: string",
                "write `placedWidgets(kind=",
            ),
            (
                r#"placedWidgets(kind="plain")"#,
                "family: string",
                "the kind `plain` and a `configuration`",
            ),
            (call, "family: number", answers),
            (call, "city: string", answers),
            (call, "unit: string?", answers),
            (call, r#"unit: enum<"c">"#, answers),
            (call, "town: string?", answers),
        ] {
            let error = check(call, shape).unwrap_err();
            assert!(error.contains(edit), "{call} {shape}: {error}");
        }
    }
}

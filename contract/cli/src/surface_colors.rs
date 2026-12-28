//! `color(…)` as an argument of a surface, and the hosts that cannot pass it yet (LLP 1009 D3).
use crate::{CompileError, SourceMap};
use contract_syntax::Span;
use exact_core_plan::{surface_colour, surface_colour_value};
use exact_plan::Plan;

/// One refusal for each such argument that `target` cannot pass to its surface.
pub(crate) fn refusals(plan: &Plan, target: &str, map: Option<&SourceMap>) -> Vec<CompileError> {
    let mut errors = Vec::new();
    if !plan.has_surface_colors() {
        return errors;
    }
    for (index, node) in plan.nodes.iter().enumerate() {
        let args = node
            .surface
            .iter()
            .flat_map(|&id| plan.surface(id).args.iter());
        for arg in args {
            let Some(text) = surface_colour(plan, arg) else {
                continue;
            };
            let name = plan.str(plan.surface_arg(arg).name);
            let message = if !matches!(target, "web" | "android") {
                format!("`{name}=color(…)` passes a colour to a surface, which {target} does not do yet. The web and Android do. For {target}, keep the colours in the surface and pass a number or a boolean that says which to draw")
            } else if surface_colour_value(plan, text).is_none() {
                format!("`{name}=color(\"{text}\")` names a token that follows a mode or a dial, which a surface does not get yet. Name a token with one value, or with one for each scheme")
            } else {
                continue;
            };
            errors.push(CompileError::from(contract_lower::LowerError {
                id: "surface-color-target",
                span: map
                    .and_then(|map| map.node(index))
                    .map_or(Span::default(), |(_, (span, _))| span),
                message,
            }));
        }
    }
    errors
}

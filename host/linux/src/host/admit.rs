//! What a plan may ask of the CPU painter when no window can show the rest.
use exact_plan::{
    bytecode::{self, Instruction},
    BindingsRow, Plan,
};
use exact_schema::StyleId;

/// Refuse a style that the painter would not draw as written. `host` and `template` name the
/// caller and its app, and `also` holds the styles that only this caller draws.
pub(super) fn style(
    plan: &Plan,
    binding: &BindingsRow,
    style: StyleId,
    (host, template): (&str, &str),
    also: &[StyleId],
) -> Result<(), String> {
    use StyleId::*;
    let allow = |choices: &[&str], property: &str| {
        exact_core_plan::binding_closed_values(plan, binding, |value| {
            choices.contains(&value.as_str()?).then_some(())
        })
        .ok_or_else(|| format!("{host} {property} accepts only {}", choices.join(", ")))
    };
    match style {
        BorderStyleTop | BorderStyleRight | BorderStyleBottom | BorderStyleLeft => {
            allow(&["solid", "none"], "border-style")
        }
        Display => allow(&["block", "flex", "grid", "none"], "display"),
        TextAlign => allow(&["start", "end", "left", "center", "right"], "text-align"),
        OverflowX | OverflowY => allow(&["visible", "hidden", "clip"], "overflow-x or overflow-y"),
        PositionType => allow(&["static", "relative", "absolute"], "position"),
        Width | Height | MinWidth | MinHeight | MaxWidth | MaxHeight | AspectRatio | BoxSizing
        | PaddingTop | PaddingRight | PaddingBottom | PaddingLeft | MarginTop | MarginRight
        | MarginBottom | MarginLeft | Top | Right | Bottom | Left | PaddingInlineStart
        | PaddingInlineEnd | MarginInlineStart | MarginInlineEnd | InsetInlineStart
        | InsetInlineEnd => Ok(()),
        FlexDirection | FlexWrap | FlexGrow | FlexShrink | FlexBasis | JustifyContent
        | JustifyItems | AlignItems | AlignSelf | AlignContent | Order | RowGap | ColumnGap
        | GridAutoFlow | GridTemplateColumns | GridTemplateRows | GridColumn | GridRow => Ok(()),
        BorderWidthTop
        | BorderWidthRight
        | BorderWidthBottom
        | BorderWidthLeft
        | BorderColorTop
        | BorderColorRight
        | BorderColorBottom
        | BorderColorLeft
        | BorderRadiusTopLeft
        | BorderRadiusTopRight
        | BorderRadiusBottomLeft
        | BorderRadiusBottomRight => Ok(()),
        BackgroundColor | Opacity | ZIndex | ObjectFit | FontSize | TextColor | WhiteSpace
        | OverflowWrap => Ok(()),
        _ if also.contains(&style) => Ok(()),
        _ => Err(format!(
            "remove {} from {template}",
            style.name().replace('_', "-")
        )),
    }
}

/// The first thing that `find` names among the plan's instructions.
pub(super) fn instruction<T>(plan: &Plan, find: impl Fn(&Instruction) -> Option<T>) -> Option<T> {
    let mut found = None;
    plan.each_code(&mut |code| {
        if found.is_none() {
            found = bytecode::instructions_of(plan.code_at(code))
                .find_map(|step| find(&step.expect("validated Contract instruction")));
        }
    });
    found
}

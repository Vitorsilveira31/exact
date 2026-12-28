use super::STYLE_CHOICES;
use exact_plan::Plan;

pub(super) const TEXT_DRIVER: &str = "Some(exact_core_layout::driver_text_root)";

/// The layout driver a plan's product links, as the path the generated links name.
/// Each solver is linked where a display form names it: a literal's keyword, or a
/// closed alternative of a computed binding. An open domain names them all.
pub fn layout_link(p: &Plan) -> &'static str {
    let (flex, grid) = exact_core_plan::solvers::<STYLE_CHOICES>(p);
    let buttons = p.nodes.iter().any(|n| exact_core_plan::button_box(p, &n));
    driver(p, flex, grid, buttons, false, true).0
}

/// `fixed` is false for a product whose later plans can change the text of a lone text node.
pub(super) fn driver(
    p: &Plan,
    flex: bool,
    grid: bool,
    buttons: bool,
    tier2: bool,
    fixed: bool,
) -> (&'static str, u32) {
    if !exact_core_plan::needs_layout(p) {
        return ("None", 0);
    }
    if fixed && !tier2 && exact_core_plan::plain_text_root(p) {
        return (TEXT_DRIVER, exact_core_plan::TEXT_ROOT);
    }
    use exact_core_layout::FlexMode;
    let flex = if !flex {
        FlexMode::Off
    } else if exact_core_plan::flex_columns(p) {
        FlexMode::Full
    } else {
        FlexMode::Rows
    };
    (
        exact_core_layout::solver_link(flex, grid, buttons, tier2),
        0,
    )
}

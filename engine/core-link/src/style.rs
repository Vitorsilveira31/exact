//! The current engine's style parser, answering for one declaration. A generated
//! product never links it: the generator bakes its answers into the product's style
//! link, and only the dynamic loader calls it at run time.
//!
//! The kernel's row setter reads what a metric column decides from the process's one
//! switch (`exact_kernel_style::style::metrics::column`): a metric the compiler names
//! (`metrics::of`, `metrics::text`) and a base length (`scale::text`, under the theme
//! reader). No answer here comes from that read. [`parse`] refuses a value a column
//! decides; [`metric`], and the parser of a session's links, first write it as a named
//! column has it ([`in_column`]), and the setter then reads a value no column decides.
use super::{paint::PaintField, Declaration, Direction, StyleValue};
use exact_core_plan::{
    paint::AccentUse, presentation::UIKIT_GROUPED_ROW_INSET, supports_colour_roles, BindingKey,
};
use exact_kernel_style::style::{calc, cells, metrics::Column, roles, theme::typeface};
use exact_kernel_style::{ColorValue, StyleId, StyleProps};
use exact_plan::{BindingsRow, Plan, Value};

#[path = "box_values.rs"]
mod box_values;
#[cfg(exact_dials)]
#[path = "style_dials.rs"]
pub(crate) mod dials;
#[path = "math.rs"]
pub mod math;
#[cfg(exact_theme_modes)]
#[path = "style_modes.rs"]
pub(crate) mod modes;
#[path = "paint_values.rs"]
pub(crate) mod paint_values;
#[path = "theme_batch.rs"]
pub(crate) mod theme_batch;

pub(crate) fn line_height_reader(p: &Plan) -> &'static str {
    if exact_core_plan::LineHeights::needs_theme(p) {
        "Some(exact_core_plan::LineHeights::THEMED)"
    } else if p.bindings.iter().any(|b| {
        b.is_style(StyleId::LineHeight) && exact_core_plan::LineHeights::needs_writers(p, &b)
    }) {
        "Some(exact_core_plan::LineHeights::PLAIN)"
    } else {
        "Some(exact_core_plan::LineHeights::PLAIN_NO_WRITERS)"
    }
}

/// Parse represented fields with the same row setter as the current engine.
/// A valid row with additional context or precision stays outside the admission domain,
/// and so does a value a metric column decides: no column is given here.
pub fn parse(plan: &Plan, binding: &BindingsRow, value: &Value) -> Option<Declaration> {
    parse_with_roles(plan, binding, value, Roles::read(None))
}

fn safe_area(value: &Value, column: Column) -> Option<Declaration> {
    use exact_kernel_style::safe_area::Policy;
    let auto = exact_core_plan::vocab::safe_area_padding(column);
    Some(Declaration::Set(
        match Policy::from_plan(value.as_str()?, auto)? {
            Policy::Ignore(p) => StyleValue::Keyword(p.bits()),
            Policy::Padding(edges) => StyleValue::SafePadding(edges),
            Policy::Additional(waiver, edges) => StyleValue::SafeAdjustment(waiver.bits(), edges),
            Policy::Controller(waiver, edges) => {
                StyleValue::ControllerAdjustment(waiver.bits(), edges)
            }
        },
    ))
}

// Only UIKit reads a system role in a bound SVG paint. Tint roles still
// resolve against the nearest accent and a design override still wins.
fn vector_roles(plan: &Plan, b: &BindingsRow, column: Column, fallback: Roles) -> Roles {
    if column == Column::Ios
        && matches!(b.style_id(), Some(StyleId::Fill | StyleId::Stroke))
        && b.direct_text(plan).is_none()
    {
        Roles::Vector
    } else {
        fallback
    }
}

// A class can omit a list's padding on one arm, and a conditional label can choose
// a section margin. The product parses each arm instead of using the literal metric link.
pub(super) fn product_literal(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
    literal_colours: bool,
) -> Option<Declaration> {
    if b.is_style(StyleId::SafeArea) {
        return safe_area(value, column);
    }
    let allow_roles = if literal_colours {
        Roles::pairs(matches!(column, Column::Mac))
    } else {
        Roles::read(None)
    };
    let allow_roles = vector_roles(plan, b, column, allow_roles);
    // A Mac session opens in the web column.
    let session = if column == Column::Mac {
        Column::Web
    } else {
        column
    };
    let chosen = match value.as_str().filter(|_| !b.written) {
        Some(
            "-exact-grouped-list-bottom"
            | "-exact-grouped-cell-min-height"
            | "-exact-grouped-stack-min-height"
            | "-exact-grouped-row-min-height"
            | "-exact-grouped-stack-padding-block"
            | "-exact-grouped-row-padding-block",
        ) => Some(column),
        // A list writes these spaces as literals too, which the session's column decides.
        Some(
            "-exact-grouped-compact-list-top"
            | "-exact-grouped-section-top-header-first"
            | "-exact-grouped-section-top-first"
            | "-exact-grouped-section-top-header"
            | "-exact-grouped-section-top"
            | "-exact-grouped-compact-section-top"
            | "-exact-grouped-compact-padding-top"
            | "-exact-grouped-section-bottom"
            | "-exact-grouped-section-bottom-footer"
            | "-exact-grouped-compact-section-bottom",
        ) => {
            if column == Column::Mac {
                return appkit_metric(plan, b, value, session);
            }
            Some(session)
        }
        _ => None,
    };
    if let Some(column) = chosen {
        return metric_with_roles(plan, b, value, column, allow_roles);
    }
    let calculation = value.as_str().and_then(calc::math_function).is_some();
    if (calculation || b.written)
        && b.style_id().is_some_and(|id| {
            (is_length(id) && id != StyleId::LineHeight)
                || matches!(super::paint::field(id.name()), Some(PaintField::Corner(_)))
        })
    {
        return parse_in_column(plan, b, value, session);
    }
    parse_with_roles(plan, b, value, allow_roles)
}

pub(super) fn ios_literal(plan: &Plan, b: &BindingsRow, value: &Value) -> Option<Declaration> {
    let ink = || metric_literal_colours(plan, b, value, Column::Ios);
    product_literal(plan, b, value, Column::Ios, true)
        .or_else(|| grouped_ink(b).then(ink).flatten())
}

// The Mac host opens a session in the web column.
pub(super) fn appkit_literal(plan: &Plan, b: &BindingsRow, value: &Value) -> Option<Declaration> {
    let ink = || appkit_metric(plan, b, value, Column::Web);
    product_literal(plan, b, value, Column::Mac, true)
        .or_else(|| grouped_ink(b).then(ink).flatten())
        .filter(|d| !follows_view(d))
}

// A bound disabled state can select a grouped colour metric as well as a role.
fn grouped_ink(b: &BindingsRow) -> bool {
    !b.written && (b.is_style(StyleId::TextColor) || b.is_style(StyleId::TintColor))
}

pub(crate) fn parse_with_roles_and_themes(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    allow_roles: Roles,
) -> Option<(Declaration, Vec<Box<str>>)> {
    use exact_kernel_style::style::{metrics, scale, theme};
    // The setter reads a metric's name in the process's column, whoever wrote the row.
    if value.as_str().and_then(metrics::sheet).is_some() {
        return None;
    }
    #[cfg(exact_dials)]
    if let Some(ink) = dials::ink(plan, binding, value, allow_roles) {
        return Some((ink, Vec::new()));
    }
    // The column reader replaces scale names before the setter runs. A remaining
    // base name must read a fixed app length, or it could use the process scale.
    let (declaration, read) = theme::recorded(|| set(plan, binding, value, allow_roles));
    if read.iter().any(|name| {
        scale::is_base(name)
            && !matches!(exact_core_plan::theme_fixed_scalar(plan, name),
                Some((1, value)) if !scale::is_base(value))
    }) {
        return None;
    }
    let declaration = declaration?;
    #[cfg(exact_theme_modes)]
    let declaration = modes::vary(plan, binding, value, allow_roles, declaration, &read)?;
    Some((declaration, read))
}

pub(crate) fn parse_with_roles(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    allow_roles: Roles,
) -> Option<Declaration> {
    parse_with_roles_and_themes(plan, binding, value, allow_roles).map(|(decl, _)| decl)
}

/// `value` as `column` has it, where a column decides it: a metric the compiler names on
/// a row it implied, or the base lengths a row that takes a length names, whole or inside
/// a math function. `None` where no column decides the value or `column` gives it none.
pub(super) fn in_column(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
) -> Option<Value> {
    use exact_kernel_style::style::{metrics, scale, theme, StyleValue as K};
    let id = StyleId::from_bit(u32::from(b.id))?;
    let text = value.as_str()?;
    if let Some(metric) = metrics::sheet(text) {
        if b.written {
            return None;
        }
        let val = match (column, metric.row.name) {
            (Column::Ios, "grouped-row-inset" | "grouped-row-padding-end") => {
                metrics::MetricValue::Number(f64::from(UIKIT_GROUPED_ROW_INSET) + metric.inset)
            }
            _ => metric.value(column),
        };
        if column == Column::Mac && id == StyleId::BackgroundColor {
            // The named Mac surface is a tint over the window or sheet. Its
            // opaque fallback is for hosts that cannot resolve the name.
            let surface = match metric.row.name {
                "grouped-card-fill" => Some((
                    "-exact-secondary-grouped-background",
                    "light-dark(#00000008, #ffffff08)",
                )),
                "grouped-ground" | "grouped-page-ground" => {
                    Some(("-exact-grouped-background", "transparent"))
                }
                _ => None,
            };
            if let Some((role, default)) = surface {
                let themed = plan
                    .theme
                    .iter()
                    .any(|r| plan.str(r.role).eq_ignore_ascii_case(role));
                return Some(Value::str(if themed { role } else { default }));
            }
        }
        if matches!(val, metrics::MetricValue::Text("unset")) {
            return Some(Value::Option(None));
        }
        return Some(match metrics::as_written(id, val)? {
            K::Number(n) => Value::Number(n),
            K::Text(s) => Value::str(&s),
            K::Auto => Value::str("auto"),
            K::Percent(n) => Value::str(&format!("{n}%")),
            _ => return None,
        });
    }
    if !theme::admits(theme::Kind::Length, id) {
        return None;
    }
    // A name the design defines is the design's in every column.
    let base = |word: &str| {
        let value = scale::of(word, column)?;
        let own = plan.theme.iter().any(|row| plan.str(row.name) == word);
        (!own).then(|| scale::css(value))
    };
    let text = text.trim();
    base(text)
        .or_else(|| match exact_core_plan::theme_fixed_scalar(plan, text) {
            Some((1, name)) => base(name),
            _ => None,
        })
        .or_else(|| theme::math_with(text, base))
        .map(|text| Value::str(&text))
}

/// The colour roles that a declaration keeps. The link step gives any other role its pair.
#[derive(Clone, Copy, PartialEq, Eq)]
pub(crate) enum Roles {
    /// The scene names every role.
    Scene,
    Vector,
    /// The scene carries pairs. The engine resolves a role that follows `accent-color`, in a plan
    /// that sets one (LLP 1172.023.000).
    Accent {
        macos: bool,
    },
}

impl Roles {
    pub(super) const fn read(column: Option<Column>) -> Self {
        if supports_colour_roles(column) {
            return Self::Scene;
        }
        Self::pairs(matches!(column, Some(Column::Mac)))
    }

    const fn pairs(macos: bool) -> Self {
        let macos = macos || cfg!(exact_host_appkit);
        Self::Accent { macos }
    }

    /// Whether a colour's name stays a role, though the design has a colour for it.
    pub(super) fn keeps_name(self, plan: &Plan, name: &str) -> bool {
        self != Self::Scene && roles::role(name).is_some_and(|id| self.keeps(plan, id))
    }

    fn keeps(self, plan: &Plan, id: u8) -> bool {
        match self {
            Self::Scene => true,
            Self::Vector => {
                Self::pairs(false).keeps(plan, id)
                    || (!recoloured(plan, id)
                        && roles::role_of(id).is_some_and(|role| !role.ios.starts_with('@')))
            }
            Self::Accent { macos } => {
                accent_use(id, macos).is_some() && !recoloured(plan, id) && has_accent_scope(plan)
            }
        }
    }
}

fn has_accent_scope(plan: &Plan) -> bool {
    plan.bindings
        .iter()
        .any(|b| b.is_style(StyleId::AccentColor))
}

/// How a role follows `accent-color` on Apple's platforms; `None` for a role that does not.
fn accent_use(id: u8, macos: bool) -> Option<AccentUse> {
    let role = roles::role_of(id).filter(|_| roles::takes_accent(id, macos))?;
    Some(match role.name {
        "AccentColor" => AccentUse::Accent,
        "AccentColorText" => AccentUse::Ink,
        _ => {
            let tint = if macos { role.macos } else { role.ios };
            let share: f32 = tint
                .strip_prefix("@tint/")
                .map_or(Some(1.), |s| s.parse().ok())?;
            AccentUse::Share((share * 255.).round() as u8)
        }
    })
}

/// Whether the design gives a role that follows the accent a colour of its own.
fn recoloured(plan: &Plan, id: u8) -> bool {
    roles::role_of(id)
        .filter(|role| role.name != "AccentColor")
        .is_some_and(|role| fixed_role_pair(plan, role.name).is_some())
}

/// The pairs of the roles that [`Roles::Accent`] keeps.
pub(super) fn accent_pair(plan: &Plan, role: u8) -> Option<([u32; 2], AccentUse)> {
    let id = role.checked_sub(1)?;
    // No role follows the tint in two ways.
    let how = accent_use(id, false).or_else(|| accent_use(id, true))?;
    Some((resolve_role_pair(plan, id)?, how))
}

/// A terminal draws only these in an accent that follows a dial. Its own colours show for the rest.
fn terminal_accent(id: u8) -> bool {
    let role = roles::role_of(id).map(|role| role.name);
    matches!(role, Some("AccentColor" | "AccentColorText"))
}

/// [`accent_pair`] on a terminal.
pub(super) fn terminal_pair(plan: &Plan, role: u8) -> Option<([u32; 2], AccentUse)> {
    accent_pair(plan, role).filter(|_| role.checked_sub(1).is_some_and(terminal_accent))
}

/// Resolve `ColorValue::Role(id)` under literal-colour Apple links ([`Roles::Accent`]),
/// checking fixed literal `plan.theme` role overrides first (e.g. `AccentColor` in `app.forma`,
/// `LLP 1258.003` D3) before falling back to `roles::role_pair(id, Column::Apple)`.
pub(super) fn resolve_role_pair(plan: &Plan, role_id: u8) -> Option<[u32; 2]> {
    let info = roles::role_of(role_id)?;
    fixed_role_pair(plan, info.name).or_else(|| apple_pair(role_id))
}

/// Leave the window's system tint intact unless the app overrides the role.
pub fn app_accent(plan: &Plan) -> Option<[u32; 2]> {
    fixed_role_pair(plan, "AccentColor")
}

/// Whether the accent of the design changes while the app runs. [`app_accent`] is then its
/// colour at the default.
pub fn accent_follows_dial(plan: &Plan) -> bool {
    #[cfg(exact_dials)]
    return dials::accent(plan).is_some();
    #[cfg(not(exact_dials))]
    {
        let _ = plan;
        false
    }
}

pub(crate) fn fixed_role_pair(plan: &Plan, role: &str) -> Option<[u32; 2]> {
    #[cfg(exact_dials)]
    if role.eq_ignore_ascii_case("AccentColor") {
        if let Some(accent) = dials::accent(plan) {
            return colour_pair(plan, &accent);
        }
    }
    plan.theme
        .iter()
        .find(|r| r.slices.len == 0 && plan.str(r.role).eq_ignore_ascii_case(role))
        .and_then(|r| literal_role(plan, plan.str(r.name)))
}

fn literal_role(plan: &Plan, name: &str) -> Option<[u32; 2]> {
    colour_pair(plan, theme_colour_value(plan, name)?)
}

fn colour_pair(plan: &Plan, lit: &str) -> Option<[u32; 2]> {
    let mut patch = StyleProps::default();
    let b = BindingsRow {
        kind: exact_plan::BindingKind::Style,
        id: StyleId::TextColor as u16,
        expr: exact_plan::Code { offset: 0, len: 0 },
        written: true,
    };
    set_binding_style(&mut patch, &b, &Value::str(lit), plan).ok()?;
    match patch.text_color {
        ColorValue::Role(role) => resolve_role_pair(plan, role),
        colour => literal_pair(colour),
    }
}

/// Each fixed colour of the theme, by its name.
pub(super) fn theme_pairs(plan: &Plan) -> impl Iterator<Item = (&str, [u32; 2])> {
    plan.theme
        .iter()
        .filter(|r| r.kind == 0 && r.slices.len == 0)
        .map(|r| plan.str(r.name))
        .filter_map(|name| Some((name, literal_role(plan, name)?)))
}

pub(super) fn literal_pair(colour: ColorValue) -> Option<[u32; 2]> {
    fixed_or_pair(colour, |c| [c; 2], core::convert::identity)
}

pub(super) fn theme_colour_value<'p>(plan: &'p Plan, name: &str) -> Option<&'p str> {
    exact_core_plan::theme_colour_with(plan, name, own_colour)
}

/// Whether a token's text is a colour of its own, which no tint around it decides.
pub(crate) fn own_colour(css: &str) -> bool {
    #[cfg(exact_dials)]
    if exact_color::dial::follows(css) {
        return true;
    }
    exact_kernel_style::Color::parse(css).is_some()
        || matches!(
            ColorValue::parse_light_dark(css),
            Some(ColorValue::LightDark(..) | ColorValue::Wide(_))
        )
        || roles::role(css).is_some_and(|role| !roles::tint(role))
}

fn fixed_or_pair<T>(colour: ColorValue, fixed: fn(u32) -> T, pair: fn([u32; 2]) -> T) -> Option<T> {
    match colour {
        ColorValue::Fixed(c) => Some(fixed(c.0)),
        ColorValue::LightDark(l, d) => Some(pair([l.0, d.0])),
        ColorValue::Wide(_) => fixed_or_pair(colour.fallback(), fixed, pair),
        _ => None,
    }
}

fn apple_pair(role_id: u8) -> Option<[u32; 2]> {
    literal_pair(roles::role_pair(role_id, roles::Column::Apple))
}

fn palette_role(plan: &Plan, role: u8) -> Option<[u32; 3]> {
    let name = roles::role_of(role)?.name;
    let mut matches = plan
        .theme
        .iter()
        .filter(|r| plan.str(r.role).eq_ignore_ascii_case(name));
    if let Some(row) = matches.next() {
        if row.slices.len != 0 || matches.next().is_some() {
            return None;
        }
        let [light, dark] = literal_role(plan, plan.str(row.name))?;
        return Some([light, dark, 0]);
    }
    let [light, dark] = apple_pair(role)?;
    Some([light, dark, u32::from(role) + 1])
}

/// Pack a CSS `grid-column` / `grid-row` placement (`GridPlacement`) into two `u32` words
/// (`0 = Auto`, `(1<<30) | (line as u16)`, `(2<<30) | span`), refusing named lines (`LLP 1258.003` D3).
fn pack_grid_placement(text: &str) -> Option<[u32; 2]> {
    use exact_kernel_style::style::grid::{GridLine, GridPlacement};
    let parsed = GridPlacement::parse(text)?;
    let pack_line = |line: &GridLine| -> Option<u32> {
        match *line {
            GridLine::Auto => Some(0),
            GridLine::Line(n) if n != 0 => Some((1u32 << 30) | u32::from(n as u16)),
            GridLine::Span(n) if n != 0 => Some((2u32 << 30) | u32::from(n)),
            _ => None,
        }
    };
    Some([pack_line(&parsed.start)?, pack_line(&parsed.end)?])
}

#[cfg(exact_dials)]
fn is_auto(text: &str) -> bool {
    text.trim().eq_ignore_ascii_case("auto")
}

/// The row setter's answer for one declaration, read in whatever column the process
/// shows: only [`parse`] calls it, for a value no column decides.
fn set(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    allow_roles: Roles,
) -> Option<Declaration> {
    use exact_core::style_ir::{
        literal::{value_in, Literal},
        StylePropId,
    };
    use exact_kernel_style::{style::relative::Unit, RowValue, StyleId as K};
    let id = K::from_bit(u32::from(binding.id))?;
    if id == K::RotateAxis {
        return None;
    }
    // A host reads the accent of the built app once, so `auto` is the design's accent here.
    #[cfg(exact_dials)]
    let accent = (id == K::AccentColor && value.as_str().is_some_and(is_auto))
        .then(|| dials::accent(plan))
        .flatten()
        .map(|accent| Value::str(&accent));
    #[cfg(exact_dials)]
    let value = accent.as_ref().unwrap_or(value);
    if id == K::Rotate {
        let (axis, degrees) = super::paint::rotation(value)?;
        if unsets(binding.id, value) {
            return Some(Declaration::Paint(super::paint::PaintOp::clear_rotation()));
        }
        return Some(Declaration::Paint(super::paint::PaintOp::rotation(
            axis.map(f32::to_bits),
            degrees.to_bits(),
        )));
    }
    if matches!(id, K::Transition | K::LayoutTransition) {
        use super::paint::PaintOp;
        use exact_core_plan::presentation::{css_declaration, layout_duration, transition_text};
        let text = transition_text(value)?;
        return if text == "none" {
            Some(Declaration::Paint(PaintOp::skip_transition(
                id == K::LayoutTransition,
            )))
        } else if id == K::Transition {
            css_declaration(plan, binding, value)
        } else {
            Some(layout_duration(text).map_or(Declaration::Clear, |s| {
                Declaration::Paint(PaintOp::layout_duration(s.to_bits()))
            }))
        };
    }
    #[cfg(exact_theme_modes)]
    if id == K::Mode {
        let pin = exact_core_plan::modes::pin(plan, value.as_str()?);
        return Some(Declaration::Set(pin));
    }
    if id == K::ControlSize || id == K::ControlCornerStyle {
        let prop = if id == K::ControlSize {
            StylePropId::CONTROL_SIZE
        } else {
            StylePropId::CONTROL_CORNER_STYLE
        };
        return value_in(prop, Literal::Str(value.as_str()?), None).map(Declaration::Set);
    }
    if id == K::SafeArea {
        return safe_area(value, Column::Web);
    }
    if matches!(id, K::GridColumn | K::GridRow) {
        if matches!(value, Value::Option(None)) || unsets(binding.id, value) {
            return Some(Declaration::Clear);
        }
        let pair = match value {
            Value::Number(n) => pack_grid_placement(&exact_num::Shortest(*n).to_string()),
            _ => pack_grid_placement(value.as_str()?),
        }?;
        return Some(Declaration::Set(StyleValue::GridPlacement(pair)));
    }
    if exact_core_plan::grid_binding(binding) {
        let word = value.as_str()?;
        let offset = super::grid_template_id::<true>(plan, binding, word)?;
        super::grid::tracks(word)?;
        return Some(Declaration::Set(StyleValue::GridTracks(offset)));
    }
    if id == K::SymbolPalette {
        let mut patch = StyleProps::default();
        set_binding_style(&mut patch, binding, value, plan).ok()?;
        let RowValue::SymbolPalette(palette) = patch.get(id) else {
            return None;
        };
        let mut colors = Vec::new();
        for color in &palette.0 {
            colors.push(match *color {
                ColorValue::Role(role) => palette_role(plan, role)?,
                c => {
                    let [l, d] = literal_pair(c)?;
                    [l, d, 0]
                }
            });
        }
        return Some(Declaration::Palette(colors.into()));
    }
    let platform_fallback = |colour| match colour {
        ColorValue::Platform(id) if allow_roles != Roles::Scene => {
            Some(roles::platform(id)?.fallback)
        }
        c => Some(c),
    };
    if matches!(
        id,
        K::BackgroundImage | K::BoxShadow | K::TextShadow | K::Filter
    ) {
        use super::paint::{ShadowColour, ShadowLayer, ShadowList};
        use exact_kernel_style::svg::filter::FilterFn;
        if matches!(value, Value::Option(None)) || id == K::Filter && unsets(binding.id, value) {
            return Some(Declaration::Clear);
        }
        let mut patch = StyleProps::default();
        set_binding_style(&mut patch, binding, value, plan).ok()?;
        if id == K::BackgroundImage {
            return paint_values::gradient(&patch.background_image, || {
                value
                    .as_str()
                    .and_then(|text| plan.strings.iter().position(|s| s == text))
                    .map_or(0, |i| i as u32 + 1)
            })
            .map(Declaration::Gradient);
        }
        if !patch.mask.has(id) {
            return None;
        }
        let colour = |colour| match colour {
            None => Some(ShadowColour::Current),
            Some(ColorValue::Role(id)) if allow_roles != Roles::Scene => {
                Some(ShadowColour::Pair(resolve_role_pair(plan, id)?))
            }
            Some(c) => fixed_or_pair(
                platform_fallback(c)?,
                ShadowColour::Fixed,
                ShadowColour::Pair,
            ),
        };
        let alpha = |x, y, blur, ink| {
            Some(ShadowLayer {
                colour: colour(ink)?,
                geometry: [x, y, blur, 0.].map(f32::to_bits),
                inset: false,
                drop: true,
            })
        };
        if id == K::Filter {
            if let Some(radius) = paint_values::foreground_blur_radius(&patch.filter) {
                return Some(Declaration::Paint(super::paint::PaintOp::foreground_blur(
                    radius.to_bits(),
                )));
            }
            let [FilterFn::DropShadow(x, y, blur, ink)] = patch.filter.0.as_slice() else {
                return None;
            };
            let layer = alpha(*x, *y, *blur, *ink)?;
            return Some(Declaration::Shadows(ShadowList::new(Box::new([layer]))));
        }
        if id == K::TextShadow {
            let Some(s) = patch.text_shadow.shadow() else {
                return Some(Declaration::EmptyShadow);
            };
            let layer = alpha(s.offset.x, s.offset.y, s.blur * 0.5, s.color)?;
            return Some(Declaration::Shadows(ShadowList::text(Box::new([layer]))));
        }
        let layers = patch.box_shadow.shadows();
        if layers.is_empty() {
            return Some(Declaration::EmptyShadow);
        }
        let layers = layers
            .iter()
            .map(|s| {
                Some(ShadowLayer {
                    colour: colour(Some(s.color))?,
                    geometry: [s.offset.x, s.offset.y, s.blur, s.spread].map(f32::to_bits),
                    inset: s.inset,
                    drop: false,
                })
            })
            .collect::<Option<Box<[_]>>>()?;
        return Some(Declaration::Shadows(ShadowList::new(layers)));
    }
    if matches!(id, K::Animation | K::ExitAnimation) {
        return paint_values::parse_keyframe_anim(plan, id, value);
    }
    #[cfg(not(exact_core_product))]
    if id == K::Transform {
        use exact_kernel_style::svg::TransformList;
        // An `svg` part has its own grammar, and the vector catalogue reads it.
        let list = value
            .as_str()
            .filter(|text| TransformList::parse(text).is_some());
        return Some(list.map_or(Declaration::Clear, |text| {
            Declaration::TransformList(text.into())
        }));
    }
    if let Some(field) = super::paint::field(id.name()) {
        if matches!(value, Value::Option(None)) || unsets(binding.id, value) {
            return Some(Declaration::Clear);
        }
        if field == PaintField::ColorScheme {
            return super::parse_scalar_open(plan, binding, value);
        }
        #[cfg(any(not(exact_core_product), exact_vectors))]
        if field == PaintField::StrokeDasharray {
            // The vector catalogue has the dashes of a literal, so the scene carries none.
            return match super::literal_value(plan, binding) {
                Some(_) => Some(Declaration::Clear),
                None => super::parse_scalar_open(plan, binding, value),
            };
        }
        if field.is_timeline() {
            return paint_values::timeline(plan, binding, value).map(Declaration::Timeline);
        }
        return paint_values::parse(plan, binding, id, field, value, allow_roles)
            .map(Declaration::Paint);
    }
    let box_property = super::style_operand(id).filter(|&p| box_values::supports(p));
    // Read a computed percentage from its original text before the row setter
    // narrows it to f32. Authored dimensions still go through box_values.
    if box_property.is_some()
        && id.codec() == exact_kernel_style::StyleCodec::Dimension
        && value.as_str().is_some_and(|s| s.trim_end().ends_with('%'))
        && super::binding_closed_values(plan, binding, |_| Some(())).is_none()
    {
        return super::parse_scalar_open(plan, binding, value);
    }
    let keyword: Option<fn(&StyleProps) -> u16> = match id {
        K::WhiteSpace => Some(|p| p.white_space as u16),
        K::TextOverflow => Some(|p| p.text_overflow as u16),
        K::TextDecorationLine => Some(|p| p.text_decoration_line as u16),
        K::OverflowWrap => Some(|p| p.overflow_wrap as u16),
        K::Hyphens => Some(|p| p.hyphens as u16),
        K::TextWrapStyle => Some(|p| p.text_wrap_style as u16),
        K::WritingMode => Some(|p| p.writing_mode as u16),
        K::FieldSizing => Some(|p| p.field_sizing as u16),
        K::ContentTransition => Some(|p| p.content_transition as u16),
        K::TextBoxTrim => Some(|p| p.text_box_trim as u16),
        K::TextBoxEdge => Some(|p| p.text_box_edge as u16),
        K::FontStyle => Some(|p| p.font_style as u16),
        K::FontFamily => Some(|p| p.font_family),
        K::FontVariantNumeric => Some(|p| p.font_variant_numeric.into()),
        K::FontVariantCaps => Some(|p| p.font_variant_caps as u16),
        K::SymbolVariant => Some(|p| p.symbol_variant as u16),
        K::AllowsTightening => Some(|p| p.allows_tightening as u16),
        K::MaxTextSize => Some(|p| p.max_text_size as u16),
        K::TextAlign => Some(|p| p.text_align as u16 + 1),
        K::TextColor
        | K::TextDecorationColor
        | K::FontSize
        | K::LineHeight
        | K::FontWeight
        | K::Direction
        | K::PlaceholderColor
        | K::PointerEvents
        | K::ScrollbarWidth
        | K::OverscrollBehaviorY
        | K::ScrollSnapType
        | K::ScrollSnapStop
        | K::ScrollSnapAlign
        | K::AspectRatio
        | K::LetterSpacing
        | K::LineClamp
        | K::Fit => None,
        _ if box_property.is_some() => None,
        _ => return None,
    };
    // A bound grid loses a text's first-line baseline. An unset or invalid
    // keyword could change which solver the product needs.
    if id == K::Display && !matches!(value.as_str(), Some("block" | "flex" | "none")) {
        return None;
    }
    // A computed vertical axis can clip and cannot turn a box into a scroll view.
    let scrolls = matches!(value.as_str(), Some("auto" | "scroll"));
    let clips = matches!(value.as_str(), Some("visible" | "hidden" | "clip"));
    if (id == K::OverflowX && !scrolls || id == K::OverflowY) && !clips {
        return None;
    }
    // A placeholder keeps one pair, whatever accent is around it.
    let ink = value
        .as_str()
        .filter(|name| match id {
            K::TextColor => !allow_roles.keeps_name(plan, name),
            _ => id == K::PlaceholderColor,
        })
        .and_then(|name| (super::THEME.colour)(plan, name))
        .map(Value::str);
    let value = ink.as_ref().unwrap_or(value);
    if let Some(text) = value.as_str() {
        // Contextual lookups require a selected theme or a host colour receipt, except fixed
        // `family` theme tokens (`kind == 6`) resolved directly onto `plan.stacks`.
        let lower = text.to_ascii_lowercase();
        #[cfg(exact_theme_modes)]
        let ink = matches!(id, K::TextColor | K::PlaceholderColor)
            && exact_core_plan::modes::token(plan, text.trim()).is_some();
        #[cfg(not(exact_theme_modes))]
        let ink = false;
        let fixed_family_token = id == K::FontFamily
            && plan.theme.iter().any(|r| {
                r.kind == 6
                    && r.slices.len == 0
                    && plan.str(r.role).is_empty()
                    && plan.str(r.name) == text.trim()
            });
        if lower.contains("color(--")
            || text.contains("-exact-platform-color(")
            || (box_property.is_some_and(|p| {
                let whole = lower.trim();
                (p.border_width_side().is_none() || whole != "-exact-hairline")
                    && !exact_kernel_style::style::relative::is_system(whole)
            }) && lower.contains("-exact-")
                && !lower.contains("env(-exact-")
                && !lower.contains("var(--exact-safe-area-inset-")
                && !exact_kernel_style::style::env::reads_bar_inset(&lower)
                && !exact_kernel_style::style::env::reads_local_region(&lower)
                && !exact_kernel_style::style::env::reads_optional_insets(&lower)
                && !lower.contains(exact_kernel_style::style::env::KEYBOARD_BOTTOM))
            || (!fixed_family_token
                && !ink
                && exact_kernel_style::style::theme::names(text.trim())
                && roles::role(text).is_none())
        {
            return None;
        }
    }
    if id == K::FontFamily
        && value
            .as_str()
            .is_some_and(|s| exact_core_plan::inherits_family(binding, s))
    {
        return Some(Declaration::Set(StyleValue::Auto));
    }
    // A branch that leaves no value removes the declaration, as an authored clear does.
    if matches!(value, Value::Option(None)) || unsets(binding.id, value) {
        return Some(Declaration::Clear);
    }
    math::link_segments();
    let mut patch = StyleProps::default();
    if set_binding_style(&mut patch, binding, value, plan).is_err() {
        if id == K::PlaceholderColor {
            return None;
        }
        return Some(Declaration::invalid_value(
            &id.name().replace('_', "-"),
            value,
        ));
    }
    if !patch.mask.has(id) {
        return None;
    }
    if id == K::PlaceholderColor {
        let RowValue::ColorValue(colour) = patch.get(id) else {
            return None;
        };
        return literal_pair(colour).map(Declaration::PlaceholderColour);
    }
    if let Some(p) = box_property {
        return box_values::lower(p, id, &patch, value)
            .filter(|v| !p.scroll_spacing() || !matches!(v, StyleValue::Math(_)))
            .map(Declaration::Set);
    }
    let typed = match id {
        K::TextDecorationColor => match patch.text_decoration_color {
            None => return Some(Declaration::Clear),
            Some(ColorValue::Role(role)) => StyleValue::ColorPair(resolve_role_pair(plan, role)?),
            Some(c) => StyleValue::ColorPair(literal_pair(platform_fallback(c)?)?),
        },
        K::TextColor => match patch.text_color {
            ColorValue::Role(id) if allow_roles.keeps(plan, id) => StyleValue::ColorRole(id + 1),
            ColorValue::Role(id) => StyleValue::ColorPair(resolve_role_pair(plan, id)?),
            c => fixed_or_pair(
                platform_fallback(c)?,
                StyleValue::Color,
                StyleValue::ColorPair,
            )?,
        },
        K::PointerEvents => match patch.get(id) {
            RowValue::Enum(word @ ("auto" | "none")) => {
                StyleValue::Keyword(u16::from(word == "auto"))
            }
            _ => return None,
        },
        K::ScrollbarWidth
        | K::OverscrollBehaviorY
        | K::ScrollSnapType
        | K::ScrollSnapStop
        | K::ScrollSnapAlign => {
            let RowValue::Enum(word) = patch.get(id) else {
                return None;
            };
            value_in(super::style_operand(id)?, Literal::Str(word), None)?
        }
        K::AspectRatio => {
            let raw = match value {
                Value::Number(n) => Some(Literal::Number(*n)),
                _ => value.as_str().map(Literal::Str),
            };
            if let Some(ratio) = raw.and_then(|v| value_in(StylePropId::ASPECT_RATIO, v, None)) {
                return Some(Declaration::Set(ratio));
            }
            match patch.get(id) {
                RowValue::AspectRatio(r) => match (r.auto, r.ratio) {
                    (true, None) => StyleValue::Auto,
                    (false, Some([w, h])) => StyleValue::Ratio([w.to_bits(), h.to_bits()]),
                    (true, Some([w, h])) => StyleValue::AutoRatio([w.to_bits(), h.to_bits()]),
                    (false, None) => return None,
                },
                _ => return None,
            }
        }
        K::LetterSpacing => match patch.relative.get(id) {
            Some((Unit::Rem, n)) if n.is_finite() => StyleValue::Rem(n.to_bits()),
            Some((Unit::Em, n)) => StyleValue::Em(n.to_bits()),
            Some(_) => return None,
            None => StyleValue::Factor(patch.letter_spacing.to_bits()),
        },
        K::LineClamp => StyleValue::Integer(patch.line_clamp),
        K::Fit => StyleValue::Factor(patch.fit.to_bits()),
        // A relative row holds a provisional length until the host supplies its body size.
        K::LineHeight | K::FontSize => match patch.relative.get(id) {
            Some((Unit::FontMath(expr), _)) => {
                StyleValue::Math(math::intern(exact_kernel_style::Dimension::Compare(expr)))
            }
            Some((Unit::Viewport(axis), amount)) => StyleValue::Math(math::intern(
                exact_kernel_style::Dimension::Viewport(axis, amount),
            )),
            Some((Unit::Rem, n)) if n >= 0. && n.is_finite() => StyleValue::Rem(n.to_bits()),
            // A child inherits the length that `em` makes here, and the multiple of a bare number.
            Some((Unit::Em, n)) if n >= 0. && n.is_finite() => match id {
                K::LineHeight => StyleValue::Em(n.to_bits()),
                _ => StyleValue::Factor(n.to_bits()),
            },
            Some((Unit::LineGap, px)) => exact_core::style_ir::literal::line_gap(px)?,
            _ if id == K::LineHeight => match patch.line_height {
                exact_kernel_style::LineHeight::Normal => StyleValue::Auto,
                exact_kernel_style::LineHeight::Number(n) if n.is_finite() && n >= 0. => {
                    StyleValue::Factor(n.to_bits())
                }
                exact_kernel_style::LineHeight::Length(n) => {
                    exact_core::style_ir::literal::pixel_line_height(n)?
                }
                _ => return None,
            },
            Some((Unit::TextStyle(i), 1.)) => StyleValue::NamedFont(u16::from(i)),
            Some((Unit::TextStyleAtMost(i), cap)) => {
                StyleValue::CappedFont(u16::from(i), cap.to_bits())
            }
            Some(_) => return None,
            None => value_in(
                StylePropId::FONT_SIZE,
                Literal::Number(f64::from(patch.font_size)),
                None,
            )?,
        },
        K::FontWeight if (1..=1000).contains(&patch.font_weight) => {
            StyleValue::Keyword(patch.font_weight)
        }
        K::Direction => StyleValue::Direction(match patch.direction {
            exact_kernel_style::Direction::Ltr => Direction::Ltr,
            exact_kernel_style::Direction::Rtl => Direction::Rtl,
        }),
        _ => StyleValue::Keyword(keyword?(&patch)),
    };
    Some(Declaration::Set(typed))
}

/// What a column decides, for a session in `column`: a metric the compiler names or a
/// base length an author names, as that column has it. A product embeds only the
/// representable answers for its own literals, one for each column that has one.
pub fn metric(plan: &Plan, b: &BindingsRow, value: &Value, column: Column) -> Option<Declaration> {
    metric_with_roles(plan, b, value, column, Roles::read(Some(column)))
}

pub(super) fn appkit_metric(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
) -> Option<Declaration> {
    // The Mac form has no compact variant. Read the same margins as an ordinary
    // list, including the controller's opening gap for a section made by a loop.
    let ordinary = |name| metric_with_roles(plan, b, &Value::str(name), column, Roles::pairs(true));
    let column = match (column, b.written, value.as_str()) {
        (Column::Web, false, Some("-exact-grouped-compact-section-top")) => {
            return ordinary("-exact-grouped-section-top");
        }
        (Column::Web, false, Some("-exact-grouped-compact-section-bottom")) => {
            return ordinary("-exact-grouped-section-bottom");
        }
        (Column::Web, false, Some(text)) if text.starts_with("-exact-grouped-row-inset") => {
            Column::Mac
        }
        (
            Column::Web,
            false,
            Some(
                "-exact-grouped-card-fill"
                | "-exact-grouped-compact-list-top"
                | "-exact-grouped-heading-font"
                | "-exact-grouped-header-weight"
                | "-exact-grouped-header-color"
                | "-exact-grouped-symbol-tint"
                | "-exact-grouped-checkmark-tint"
                | "-exact-grouped-card-radius"
                | "-exact-grouped-separator-gap"
                | "-exact-grouped-card-inset"
                | "-exact-grouped-row-padding-end"
                | "-exact-grouped-row-padding-block"
                | "-exact-grouped-row-min-height"
                | "-exact-grouped-cell-min-height"
                | "-exact-grouped-value-wrap"
                | "-exact-grouped-page-ground"
                | "-exact-grouped-ground",
            ),
        ) => Column::Mac,
        _ => column,
    };
    metric_with_roles(plan, b, value, column, Roles::pairs(true))
}

pub(super) fn metric_literal_colours(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
) -> Option<Declaration> {
    metric_with_roles(plan, b, value, column, Roles::pairs(false))
}

pub(super) fn parse_in_column(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
) -> Option<Declaration> {
    if b.is_style(StyleId::SafeArea) {
        return safe_area(value, column);
    }
    let allow_roles = vector_roles(plan, b, column, Roles::read(Some(column)));
    // Terminal cells take pairs. The engine resolves the accent under the implied root scope.
    #[cfg(exact_dials)]
    let allow_roles = match column {
        Column::Terminal
            if plan.has_dials()
                && (value.as_str())
                    .and_then(|name| roles::role(name.trim()))
                    .is_some_and(terminal_accent)
                && has_accent_scope(plan) =>
        {
            Roles::pairs(false)
        }
        _ => allow_roles,
    };
    if !b.written && value.as_str() == Some("-exact-grouped-cell-min-height") {
        return metric_with_roles(plan, b, value, column, allow_roles);
    }
    let declared = match in_column(plan, b, value, column) {
        Some(written) => parse_metric(plan, b, value, &written, column, allow_roles),
        None => parse_with_roles(plan, b, value, allow_roles),
    };
    terminal_rows(b, value, column, declared?)
}

/// Every line of a terminal is one row, whatever the element's font.
fn terminal_rows(
    b: &BindingsRow,
    value: &Value,
    column: Column,
    declared: Declaration,
) -> Option<Declaration> {
    match (column, declared) {
        (Column::Terminal, Declaration::Set(StyleValue::Math(id))) if math::in_lines(id) => {
            let style = StyleId::from_bit(u32::from(b.id))?;
            let length = cells::terminal_length(style, math::dimension(id)?)?;
            box_values::dimension(super::style_operand(style)?, length, value).map(Declaration::Set)
        }
        (_, declared) => Some(declared),
    }
}

fn parse_metric(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    written: &Value,
    column: Column,
    allow_roles: Roles,
) -> Option<Declaration> {
    if b.id == StyleId::TextAlign as u16 && matches!(written, Value::Option(None)) {
        return Some(Declaration::Set(StyleValue::UNSET_ALIGNMENT));
    }
    // A template symbol can inherit its view's live tint even when text uses
    // literal colours. Keep explicit theme colours on the usual path.
    let symbol_tint = !b.written
        && matches!(
            value.as_str(),
            Some("-exact-grouped-symbol-tint" | "-exact-grouped-checkmark-tint")
        )
        && b.id == StyleId::TextColor as u16
        && written.as_str() == Some("AccentColor")
        && !plan
            .theme
            .iter()
            .any(|r| plan.str(r.role).eq_ignore_ascii_case("AccentColor"));
    let allow_roles = if symbol_tint {
        Roles::Scene
    } else {
        allow_roles
    };
    let parsed = parse_with_roles(plan, b, written, allow_roles)?;
    use exact_core::style_ir::StylePropId as P;
    use exact_kernel_style::style::metrics;
    let Declaration::Set(length @ (StyleValue::Length(_) | StyleValue::Points(_))) = &parsed else {
        return Some(parsed);
    };
    let id = StyleId::from_bit(u32::from(b.id))?;
    let resolved = match (value.as_str()?, super::style_operand(id)) {
        ("-exact-grouped-card-inset", Some(P::MARGIN_LEFT | P::MARGIN_RIGHT))
        | (
            "-exact-grouped-section-top-first" | "-exact-grouped-section-top",
            Some(P::MARGIN_TOP),
        ) => StyleValue::ControllerMargin(length.length(0).ok()??),
        (
            "-exact-grouped-compact-list-top" | "-exact-grouped-compact-padding-top",
            Some(P::PAD_TOP),
        ) if column == Column::Ios => StyleValue::ControllerMargin(length.length(0).ok()??),
        ("-exact-grouped-label-inset", Some(P::PAD_LEFT | P::PAD_RIGHT))
            if column == Column::Ios =>
        {
            let metrics::MetricValue::Number(card) =
                metrics::named("-exact-grouped-card-inset")?.ios
            else {
                return None;
            };
            StyleValue::ControllerPadding(
                exact_core::layout_seam::point_units(card as f32).ok()?,
                UIKIT_GROUPED_ROW_INSET * 64,
            )
        }
        (metrics::READABLE_ROW_INSET, _) if column == Column::Ios => {
            StyleValue::ReadableInset(length.length(0).ok()??)
        }
        _ => return Some(parsed),
    };
    Some(Declaration::Set(resolved))
}

pub(super) fn metric_with_roles(
    plan: &Plan,
    b: &BindingsRow,
    value: &Value,
    column: Column,
    allow_roles: Roles,
) -> Option<Declaration> {
    let id = StyleId::from_bit(u32::from(b.id))?;
    let is_paint = super::paint::field(id.name()).is_some();
    let length = !is_paint && super::style_operand(id)?.font_relative_length();
    let written = in_column(plan, b, value, column);
    // A ramp can be written directly or supplied by the selected column.
    if length {
        use exact_kernel_style::style::relative::{named_length, Unit};
        let text = written.as_ref().unwrap_or(value).as_str();
        if let Some(Unit::Ramp(index)) = text.and_then(named_length) {
            return Some(Declaration::Set(StyleValue::LengthRamp(index)));
        }
    }
    let written = written?;
    let row_length = length
        && !b.written
        && value
            .as_str()
            .and_then(exact_kernel_style::style::metrics::sheet)
            .is_some();
    let declared = parse_metric(plan, b, value, &written, column, allow_roles)?;
    match terminal_rows(b, value, column, declared)? {
        d @ Declaration::Clear => Some(d),
        d @ Declaration::Paint(_) if is_paint => Some(d),
        d @ Declaration::Set(StyleValue::Em(_)) if row_length => Some(d),
        d @ Declaration::Set(StyleValue::Rem(_)) if id == StyleId::FontSize => Some(d),
        d @ Declaration::Set(StyleValue::Math(_) | StyleValue::Em(_))
            if id == StyleId::LineHeight =>
        {
            Some(d)
        }
        d @ Declaration::Set(StyleValue::Math(sum)) if math::in_lines(sum) => Some(d),
        Declaration::Set(
            v @ (StyleValue::Length(_)
            | StyleValue::ControllerMargin(_)
            | StyleValue::ControllerPadding(..)
            | StyleValue::ReadableInset(_)
            | StyleValue::Points(_)
            | StyleValue::Calc(_)
            | StyleValue::Percent(_)
            | StyleValue::Auto
            | StyleValue::Keyword(_)
            | StyleValue::Factor(_)
            | StyleValue::Hairline
            | StyleValue::NamedFont(_)
            | StyleValue::CappedFont(..)
            | StyleValue::Color(_)
            | StyleValue::ColorPair(_)
            | StyleValue::ColorRole(_)),
        ) => Some(Declaration::Set(v)),
        _ => None,
    }
}

/// Whether `value` is a CSS-wide keyword that leaves row `id` unset.
pub(super) fn unsets(id: u16, value: &Value) -> bool {
    value.as_str().is_some_and(|text| {
        StyleId::from_bit(u32::from(id)).is_some_and(|style| {
            exact_kernel_style::StyleValue::text_unsets(text, style)
                || (style == StyleId::FontFamily
                    && ["revert", "revert-layer"]
                        .iter()
                        .any(|kw| text.trim().eq_ignore_ascii_case(kw)))
        })
    })
}

pub(super) fn bind_profiles(plan: &Plan) -> exact_kernel_style::style::profiled::DeclarationScope {
    exact_kernel_style::style::profiled::declarations(
        plan.profiles
            .iter()
            .map(|r| (plan.str(r.name), plan.str(r.src), plan.str(r.intent))),
    )
}

/// Parse one style binding of `plan` into `patch` without depending on `exact-runner`.
pub(super) fn set_binding_style(
    patch: &mut exact_kernel_style::StyleProps,
    binding: &BindingsRow,
    value: &Value,
    plan: &Plan,
) -> Result<exact_kernel_style::StyleId, ()> {
    use exact_kernel_style::{style, StyleCodec, StyleValue};
    if binding.written
        && value
            .as_str()
            .is_some_and(|t| style::metrics::sheet(t).is_some())
    {
        return Err(());
    }
    if let Some(text) = value.as_str() {
        if text.contains("-exact-platform-color(") && !plan.strings.iter().any(|s| s == text) {
            return Err(());
        }
    }
    let has_profile_fn = value.as_str().is_some_and(|t| {
        t.as_bytes()
            .windows(8)
            .any(|w| w.eq_ignore_ascii_case(b"color(--"))
    });
    let _profiles = (has_profile_fn || (!plan.theme.is_empty() && !plan.profiles.is_empty()))
        .then(|| bind_profiles(plan));
    let _theme = (!plan.theme.is_empty() && value.is_str()).then(|| theme_batch::bind(plan));
    let style = StyleId::from_bit(u32::from(binding.id)).ok_or(())?;
    let input = match value {
        Value::Number(n) => {
            if style == StyleId::FontFamily
                && (!n.is_finite()
                    || n.fract() != 0.0
                    || *n < 0.0
                    || (*n as usize) >= plan.stacks.len())
            {
                return Err(());
            }
            StyleValue::Number(*n)
        }
        v @ exact_plan::str_value!() => match v.text() {
            t if style == StyleId::FontFamily => {
                let family = t.trim();
                if family.eq_ignore_ascii_case("initial") {
                    StyleValue::Number(f64::from(StyleProps::default().font_family))
                } else if style::theme::names(family) {
                    StyleValue::Text(family.into())
                } else {
                    StyleValue::Number(f64::from(font_stack(plan, family).ok_or(())?))
                }
            }
            t if style.codec() == StyleCodec::Dimension
                && t.trim_matches(['\t', '\n', '\u{c}', '\r', ' '])
                    .eq_ignore_ascii_case("auto") =>
            {
                StyleValue::Auto
            }
            t => match t
                .strip_suffix('%')
                .and_then(|p| exact_num::parse_f64(p).ok())
            {
                Some(p) => StyleValue::Percent(p),
                None => StyleValue::Text(t.into()),
            },
        },
        _ => return Err(()),
    };
    patch.set_dynamic(style, &input).map_err(|_| ())?;
    if binding.written {
        patch.written.set(style);
    } else {
        patch.written.clear(style);
    }
    Ok(style)
}

fn stack_keys(plan: &Plan) -> impl Iterator<Item = (String, u16)> + '_ {
    plan.stacks.iter().enumerate().map(|(id, stack)| {
        let names = stack.members.iter().map(|m| {
            let member = plan.stack_member(m);
            match member.family {
                Some(f) => (true, plan.str(plan.familie(f).name)),
                None => (false, member.kind.name()),
            }
        });
        (typeface::family_key(names), id as u16)
    })
}

/// The stack for a family that a page computes: one that the plan holds, or a generic one.
pub fn font_stack(plan: &Plan, family: &str) -> Option<u16> {
    let key = typeface::family_key_of(family);
    if let Some((_, id)) = stack_keys(plan).find(|(k, _)| *k == key) {
        return Some(id);
    }
    exact_core_plan::generic_font_stack(family).map(|(_, index)| index)
}

#[cfg(test)]
thread_local! {
    pub(super) static THEME_BUILDS: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}

/// The theme as `tuple` of the design's modes has it. The first is the default.
fn plan_theme_table(
    plan: &Plan,
    tuple: usize,
    #[cfg_attr(not(exact_dials), allow(unused_variables))] read: theme_batch::Read,
) -> exact_kernel_style::style::theme::Table {
    #[cfg(test)]
    THEME_BUILDS.set(THEME_BUILDS.get() + 1);
    use exact_kernel_style::style::theme::{self, Kind};
    use std::borrow::Cow;
    let stacks: Vec<_> = stack_keys(plan).collect();
    let stack = |family: &str| {
        let key = typeface::family_key_of(family);
        stacks.iter().find(|(k, _)| *k == key).map(|(_, id)| *id)
    };
    let mut entries = Vec::new();
    #[cfg_attr(not(exact_dials), allow(unused_variables))]
    for (index, row) in plan.theme.iter().enumerate() {
        let Some(kind) = Kind::of(row.kind) else {
            continue;
        };
        let role = plan.str(row.role);
        if roles::role(role).is_some_and(roles::tint) {
            continue;
        }
        let varies = row.slices.len > 0;
        let raw = if varies {
            plan.str(plan.theme_slices[row.slices.start as usize + tuple].value)
        } else {
            plan.str(row.value)
        };
        let value = match kind {
            Kind::Type | Kind::Family => {
                typeface::entry(kind, raw, stack).map_or(Cow::Borrowed(raw), Cow::Owned)
            }
            #[cfg(exact_dials)]
            Kind::Color => {
                dials::read(plan, index, raw, read).map_or(Cow::Borrowed(raw), Cow::Owned)
            }
            _ => Cow::Borrowed(raw),
        };
        entries.push((plan.str(row.name), value, false, kind, varies));
        if kind == Kind::Color && !role.is_empty() {
            entries.push((role, Cow::Borrowed(raw), true, kind, varies));
        }
    }
    theme::kinded(
        entries
            .iter()
            .map(|(n, v, r, k, va)| (*n, v.as_ref(), *r, *k, *va)),
    )
}

// A calculation can keep its spelling when one of its theme inputs changes.
fn height_inputs(p: &Plan, b: &BindingsRow, v: &Value) -> Option<String> {
    use exact_kernel_style::style::theme;
    // Record the names before the host column substitutes its own base lengths.
    let (_, mut names) = theme::recorded(|| set(p, b, v, Roles::Scene));
    let word = v.as_str()?.trim();
    if names.is_empty() && word.bytes().all(|c| c.is_ascii_alphabetic()) && !word.is_empty() {
        names.push(word.into());
    }
    let mut guard = String::new();
    for name in names {
        // A later theme may give a keyword or a base length a new meaning.
        let scalar = exact_core_plan::theme_fixed_scalar(p, &name);
        guard.push_str(&format!(
            " && exact_core_plan::theme_fixed_scalar(p, {name:?}) == {scalar:?}"
        ));
    }
    Some(guard)
}

// A token can resolve to another binding's literal. Sort aliases after all
// authored values so the literal keeps its own declaration. A token that keeps a
// `role` never takes the colour that the design has for it, so it has no alias.
pub(super) fn guards(
    p: &Plan,
    b: &BindingsRow,
    v: &Value,
    role: bool,
    reads_plan: &mut bool,
) -> Option<impl Iterator<Item = (bool, String)>> {
    let id = StyleId::from_bit(u32::from(b.id))?;
    let mut alias = None;
    let number = |n: f64| {
        format!(
            "matches!(v, exact_plan::Value::Number(n) if n.to_bits() == {})",
            n.to_bits()
        )
    };
    let guard = match v {
        Value::Option(None) => "matches!(v, exact_plan::Value::Option(None))".into(),
        Value::Number(n) => number(*n),
        s if id == StyleId::LineHeight => {
            let word = s.as_str()?.trim_ascii();
            let inputs = height_inputs(p, b, v)?;
            *reads_plan |= !inputs.is_empty();
            format!("v.as_str().map(str::trim_ascii) == Some({word:?}){inputs}")
        }
        s => {
            let raw = s.as_str()?;
            let resolved = exact_core_plan::theme_fixed_value(p, id, raw)
                .filter(|_| !matches!(id, StyleId::Display | StyleId::ColorScheme));
            // Both layout and paint pass the base name to the column reader.
            // Share its arm with direct uses instead of emitting one per alias.
            let mut word = raw;
            alias = match &resolved {
                // A number always selects the same declaration as its literal.
                // Give both the same key in the set of generated arms.
                Some(Value::Number(n)) => Some((false, number(*n))),
                Some(value) => {
                    let text = value.as_str()?;
                    if exact_kernel_style::style::scale::is_base(text) {
                        word = text;
                    }
                    (text != word && !(role && own_colour(text)))
                        .then(|| (true, format!("v.as_str() == Some({text:?})")))
                }
                None => None,
            };
            format!("v.as_str() == Some({word:?})")
        }
    };
    Some(std::iter::once((false, guard)).chain(alias))
}

#[path = "lengths.rs"]
mod lengths;
pub use lengths::{loaded_input, record_texts};
#[path = "open_lengths.rs"]
mod open_lengths;
#[cfg(exact_route_results)]
#[path = "returned_lengths.rs"]
mod returned_lengths;
pub(super) use open_lengths::{lowers, moves_by_percent, open_lengths, Missing, Term};

#[path = "open_colours.rs"]
mod open_colours;
pub use open_colours::follows_view;
pub(super) use open_colours::{android, caret_follows_host, invalid_initial_colour, open_roles};

pub(super) fn is_length(id: StyleId) -> bool {
    super::style_operand(id).is_some_and(|p| {
        exact_core_plan::open_style_supported(p)
            && (matches!(id, StyleId::FontSize | StyleId::LineHeight) || p.font_relative_length())
    })
}

/// Whether the product's reader for live values cannot take this value of a length.
fn needs_link(plan: &Plan, binding: &BindingsRow, value: &Value) -> bool {
    let live = match StyleId::from_bit(binding.id.into()) {
        Some(StyleId::LineHeight) => exact_core_plan::themed_line_height,
        Some(id) if is_length(id) => exact_core_plan::parse_scalar_open,
        _ => return false,
    };
    live(plan, binding, value).is_none()
}

#[cfg(test)]
#[path = "style_tests.rs"]
mod tests;

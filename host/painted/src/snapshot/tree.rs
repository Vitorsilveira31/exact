//! The snapshot tree (LLP 1126.003 D2): each box at its frame in its
//! parent's, its full CSS paint geometry (fills, gradients, elliptical and
//! shaped corners, uniform or per-side solid/dashed/dotted borders, and
//! `clip-path`), each text node as the kernel's lines with families and
//! decorations, and the leaves (`time`, `image`/`symbol:`, `progress`).
//!
//! Colours are read from the kernel's unresolved `ColorValue`: a role is
//! carried as the Material role the reader's palette gives it, so the
//! launcher resolves it (`{"m": index, "a": percent}`); anything else as its
//! light and dark ARGB (`{"l", "d"}`).

use crate::paint::border::PathOp;
use crate::paint::text_spec;
use crate::presenter::palette;
use crate::text::markup::{STRIKE, UNDERLINE};
use crate::text::{Run, Shared};
use exact_kernel::gradient::{Geometry, Gradient};
use exact_kernel::style::roles;
use exact_kernel::svg::Seg;
use exact_kernel::{
    BorderStyle, ColorValue, Direction, FillRule, Kernel, NodeRef, NodeType, ObjectFit, Overflow,
    PropId, PropValue, StyleId, StyleMask, StyleProps, SymbolSet, TextAlign, TextDecorationLine,
    ViewId,
};
use exact_plan::{Plan, StackMemberKind};
use serde_json::{json, Map, Value};

pub(super) fn walk(kernel: &Kernel, plan: &Plan, roots: &[ViewId], text: &Shared) -> Value {
    let nodes: Vec<Value> = roots
        .iter()
        .filter_map(|&id| node(kernel, plan, text, id, (0.0, 0.0)))
        .collect();
    match <[Value; 1]>::try_from(nodes) {
        Ok([root]) => root,
        Err(nodes) => json!({ "x": 0, "y": 0, "children": nodes }),
    }
}

fn node(
    kernel: &Kernel,
    plan: &Plan,
    text: &Shared,
    id: ViewId,
    origin: (f32, f32),
) -> Option<Value> {
    let n = kernel.node(id)?;
    if n.node_type == NodeType::Head {
        return None;
    }
    let f = n.frame;
    let s = n.computed_style(StyleMask::EMPTY);
    let mut out = Map::new();
    out.insert("x".into(), num(f.x - origin.0));
    out.insert("y".into(), num(f.y - origin.1));
    out.insert("w".into(), num(f.width));
    out.insert("h".into(), num(f.height));
    let (radii, border_widths) = paint(kernel, &n, &s, &mut out);
    access(&n, &mut out);
    if let Some(privacy) = privacy_word(&n) {
        out.insert("privacy".into(), privacy.into());
    }
    if let Some(href) = n.props.str(PropId::Href).filter(|h| !h.is_empty()) {
        out.insert("href".into(), href.into());
    }
    match n.node_type {
        NodeType::Text => {
            if n.props.str(PropId::SemanticTag) == Some("time") {
                if let Some(at) = n
                    .props
                    .get(PropId::Datetime)
                    .and_then(PropValue::as_float)
                    .filter(|v| v.is_finite())
                {
                    let mut time = Map::new();
                    time.insert("datetime".into(), json!(at));
                    time.insert(
                        "format".into(),
                        n.props.str(PropId::TimeFormat).unwrap_or("").into(),
                    );
                    let align = n.computed_row(StyleId::TextAlign, |st| st.text_align);
                    match align {
                        TextAlign::Center => {
                            time.insert("align".into(), "center".into());
                        }
                        TextAlign::Right => {
                            time.insert("align".into(), "right".into());
                        }
                        TextAlign::End => {
                            time.insert("align".into(), "end".into());
                        }
                        _ => {}
                    }
                    out.insert("time".into(), Value::Object(time));
                }
            }
            out.insert(
                "lines".into(),
                Value::Array(lines(kernel, plan, text, &n, &s)),
            );
        }
        NodeType::Image => {
            out.insert(
                "image".into(),
                image_json(kernel, &n, &s, radii, border_widths),
            );
        }
        NodeType::Control if n.props.str(PropId::Type) == Some("progress") => {
            out.insert("progress".into(), progress_json(&n, &s, radii));
        }
        _ => {
            let children: Vec<Value> = n
                .children()
                .into_iter()
                .filter_map(|c| node(kernel, plan, text, c, (f.x, f.y)))
                .collect();
            if !children.is_empty() {
                out.insert("children".into(), Value::Array(children));
            }
        }
    }
    Some(Value::Object(out))
}

/// The box's own paint: its background, gradients, corner radii/outline,
/// uniform or per-side borders, `clip-path`, opacity, overflow clip, and
/// padding. Returns the CSS-reduced corner radii and visible border widths.
fn paint(
    kernel: &Kernel,
    n: &NodeRef<'_>,
    s: &StyleProps,
    out: &mut Map<String, Value>,
) -> ([(f32, f32); 4], [f32; 4]) {
    if let Some(bg) = s.background_color.filter(|c| visible(*c)) {
        out.insert("background".into(), color_json(bg));
    }
    let env = kernel.env_of(n.id);
    let raw_radii = crate::paint::border::resolve_radii(
        [
            s.border_radius_top_left.clone(),
            s.border_radius_top_right.clone(),
            s.border_radius_bottom_right.clone(),
            s.border_radius_bottom_left.clone(),
        ]
        .map(|d| d.resolve(&env)),
        &env,
        n.frame.width,
        n.frame.height,
    );
    let radii = crate::paint::border::reduced(raw_radii, n.frame.width, n.frame.height);
    let r = radii[0].0;
    if radii
        .iter()
        .all(|&(h, v)| (h - r).abs() <= 0.01 && (v - r).abs() <= 0.01)
    {
        if r > 0.0 {
            out.insert("radius".into(), num(r));
        }
    } else {
        out.insert(
            "radii".into(),
            Value::Array(
                radii
                    .iter()
                    .map(|&(h, v)| json!([num(h), num(v)]))
                    .collect(),
            ),
        );
    }
    let styles = [
        s.border_style_top,
        s.border_style_right,
        s.border_style_bottom,
        s.border_style_left,
    ];
    let raw_widths = s.border_widths();
    let widths = std::array::from_fn(|i| {
        if matches!(styles[i], BorderStyle::None | BorderStyle::Hidden) {
            0.0
        } else {
            raw_widths[i].max(0.0)
        }
    });
    if !s.rare.corner_shape.is_round() && radii.iter().any(|&(h, v)| h > 0.0 && v > 0.0) {
        let shape =
            crate::paint::Shape::elliptical((0.0, 0.0, n.frame.width, n.frame.height), radii)
                .with_corners(Some(s.rare.corner_shape));
        let mut ops = Vec::new();
        crate::paint::border::shape_path(&mut ops, &shape);
        out.insert("outline".into(), path_ops_json(&ops));
        if widths.iter().any(|w| *w > 0.0) {
            let inset_outline = |scale: f32| {
                let d = widths.map(|w| w * scale);
                let rect = (
                    d[3],
                    d[0],
                    (n.frame.width - d[3] - d[1]).max(0.0),
                    (n.frame.height - d[0] - d[2]).max(0.0),
                );
                let less =
                    |(a, b): (f32, f32), dx: f32, dy: f32| ((a - dx).max(0.0), (b - dy).max(0.0));
                let ir = crate::paint::border::reduced(
                    [
                        less(radii[0], d[3], d[0]),
                        less(radii[1], d[1], d[0]),
                        less(radii[2], d[1], d[2]),
                        less(radii[3], d[3], d[2]),
                    ],
                    rect.2,
                    rect.3,
                );
                let mut inner_ops = Vec::new();
                crate::paint::border::shaped_rect(
                    &mut inner_ops,
                    rect,
                    ir,
                    Some(&s.rare.corner_shape),
                );
                path_ops_json(&inner_ops)
            };
            out.insert("innerOutline".into(), inset_outline(1.0));
            if styles
                .iter()
                .any(|st| matches!(st, BorderStyle::Dashed | BorderStyle::Dotted))
            {
                out.insert("midOutline".into(), inset_outline(0.5));
            }
        }
    }
    if widths.iter().any(|w| *w > 0.0) {
        let current = n.computed_row(StyleId::TextColor, |st| st.text_color);
        let colors = s.border_colors(current);
        let uniform = widths.iter().all(|w| (*w - widths[0]).abs() <= 0.01)
            && colors.iter().all(|c| *c == colors[0])
            && styles.iter().all(|st| *st == styles[0]);
        if uniform {
            let style = border_style_name(styles[0]);
            let mut b = Map::new();
            b.insert("width".into(), num(widths[0]));
            b.insert("color".into(), color_json(colors[0]));
            if style != "solid" {
                b.insert("style".into(), style.into());
            }
            out.insert("border".into(), Value::Object(b));
        } else {
            let sides: Vec<Value> = (0..4)
                .map(|i| {
                    json!({
                        "width": num(widths[i]),
                        "color": color_json(colors[i]),
                        "style": border_style_name(styles[i]),
                    })
                })
                .collect();
            out.insert("borders".into(), Value::Array(sides));
        }
    }

    let layers = s.background_image.layers();
    if !layers.is_empty() && n.frame.width > 0.0 && n.frame.height > 0.0 {
        let padding_box = (
            widths[3],
            widths[0],
            (n.frame.width - widths[1] - widths[3]).max(0.0),
            (n.frame.height - widths[0] - widths[2]).max(0.0),
        );
        let grads: Vec<Value> = layers
            .iter()
            .map(|g| gradient_json(g, padding_box))
            .collect();
        out.insert("gradients".into(), Value::Array(grads));
    }

    if s.rare.clip_path.has_path() {
        let resolved = s.rare.clip_path.resolved(n.frame.width, n.frame.height);
        if resolved.draws_nothing() {
            out.insert("clipPath".into(), json!({ "empty": true }));
        } else {
            let ops: Vec<Value> = resolved
                .commands()
                .iter()
                .map(|(op, args)| {
                    let mut step = Vec::with_capacity(args.len() + 1);
                    step.push(Value::String(op.to_string()));
                    step.extend(args.iter().map(|&v| num(v)));
                    Value::Array(step)
                })
                .collect();
            out.insert(
                "clipPath".into(),
                json!({
                    "evenOdd": resolved.rule() == FillRule::Evenodd,
                    "ops": ops,
                }),
            );
        }
    }

    if s.opacity < 1.0 {
        out.insert("opacity".into(), num(s.opacity));
    }
    if matches!(s.overflow_x, Overflow::Hidden | Overflow::Clip)
        || matches!(s.overflow_y, Overflow::Hidden | Overflow::Clip)
    {
        out.insert("clip".into(), true.into());
    }
    if let Some((left, top, right, bottom)) = kernel.resolved_padding(n.key) {
        if [left, top, right, bottom].iter().any(|p| *p != 0.0) {
            out.insert(
                "padding".into(),
                json!([num(top), num(right), num(bottom), num(left)]),
            );
        }
    }
    (radii, widths)
}

fn border_style_name(st: BorderStyle) -> &'static str {
    match st {
        BorderStyle::None | BorderStyle::Hidden => "none",
        BorderStyle::Dashed => "dashed",
        BorderStyle::Dotted => "dotted",
        BorderStyle::Solid | BorderStyle::Inset => "solid",
    }
}

fn gradient_json(g: &Gradient, (px, py, pw, ph): (f32, f32, f32, f32)) -> Value {
    let (ramp, geometry, repeat) = if g.repeating {
        match (g.cycle(pw, ph, false), g.cycle(pw, ph, true)) {
            (Some((rl, geom)), Some((rd, _))) => {
                // If `cycle` collapsed a zero/microscopic period to an averaged solid colour,
                // preserve both light and dark collapsed colours.
                let collapsed = rl.stops.len() == 2
                    && g.stops.len() >= 2
                    && rl.stops[0].color == rl.stops[1].color
                    && rl.stops[0].color != g.stops[0].color;
                if collapsed {
                    return json!({
                        "kind": "solid",
                        "color": color_pair(rl.stops[0].color.resolve(false), rd.stops[0].color.resolve(true)),
                    });
                }
                (rl, geom, true)
            }
            _ => {
                let (rl, geom) = g.placed(pw, ph, false);
                let (rd, _) = g.placed(pw, ph, true);
                let collapsed = rl.stops.len() == 2
                    && g.stops.len() >= 2
                    && rl.stops[0].color == rl.stops[1].color
                    && rl.stops[0].color != g.stops[0].color;
                if collapsed {
                    return json!({
                        "kind": "solid",
                        "color": color_pair(rl.stops[0].color.resolve(false), rd.stops[0].color.resolve(true)),
                    });
                }
                (rl, geom, false)
            }
        }
    } else if g.needs_box() {
        let (ramp, geom) = g.placed(pw, ph, false);
        (ramp, geom, false)
    } else {
        (g.clone(), g.geometry(pw, ph), false)
    };

    if let Geometry::Radial { radii, .. } = geometry {
        if radii.0 <= 0.0 || radii.1 <= 0.0 {
            let last = ramp
                .stops
                .last()
                .map_or(ColorValue::Fixed(exact_kernel::Color::TRANSPARENT), |s| {
                    s.color
                });
            return json!({ "kind": "solid", "color": color_json(last) });
        }
    }

    let mut out = Map::new();
    match geometry {
        Geometry::Linear { start, end } => {
            out.insert("kind".into(), "linear".into());
            out.insert("x0".into(), num(start.0 + px));
            out.insert("y0".into(), num(start.1 + py));
            out.insert("x1".into(), num(end.0 + px));
            out.insert("y1".into(), num(end.1 + py));
            out.insert("repeat".into(), repeat.into());
        }
        Geometry::Radial { center, radii } => {
            out.insert("kind".into(), "radial".into());
            out.insert("cx".into(), num(center.0 + px));
            out.insert("cy".into(), num(center.1 + py));
            out.insert("rx".into(), num(radii.0));
            out.insert("ry".into(), num(radii.1));
        }
        Geometry::Conic { center, from } => {
            out.insert("kind".into(), "conic".into());
            out.insert("cx".into(), num(center.0 + px));
            out.insert("cy".into(), num(center.1 + py));
            out.insert("from".into(), num(from));
        }
    }

    let has_role = ramp
        .stops
        .iter()
        .any(|s| matches!(s.color, ColorValue::Role(_)));
    if !has_role && (ramp.interpolation(false).is_some() || ramp.interpolation(true).is_some()) {
        let fixed = |dark: bool| -> Value {
            Value::Array(
                ramp.resolved(dark)
                    .into_iter()
                    .map(|(at, c)| json!([num(at), argb_i64(c)]))
                    .collect(),
            )
        };
        out.insert("lightStops".into(), fixed(false));
        out.insert("darkStops".into(), fixed(true));
    } else {
        let stops: Vec<Value> = ramp
            .stops
            .iter()
            .map(|s| json!({ "at": num(s.at / 100.0), "color": color_json(s.color) }))
            .collect();
        out.insert("stops".into(), Value::Array(stops));
    }
    Value::Object(out)
}

fn image_json(
    kernel: &Kernel,
    n: &NodeRef<'_>,
    s: &StyleProps,
    radii: [(f32, f32); 4],
    widths: [f32; 4],
) -> Value {
    let src = n
        .props
        .str(PropId::ImageSource)
        .or_else(|| n.props.str(PropId::Src))
        .unwrap_or("");
    let fit = match s.object_fit {
        ObjectFit::Fill => "fill",
        ObjectFit::Contain => "contain",
        ObjectFit::Cover => "cover",
        ObjectFit::None => "none",
        ObjectFit::ScaleDown => "scale-down",
    };
    let (pl, pt, pr, pb) = kernel.resolved_padding(n.key).unwrap_or_default();
    let cx = widths[3] + pl;
    let cy = widths[0] + pt;
    let cw = (n.frame.width - widths[3] - widths[1] - pl - pr).max(0.0);
    let ch = (n.frame.height - widths[0] - widths[2] - pt - pb).max(0.0);
    let content_rect = (cx, cy, cw, ch);

    let outer = crate::paint::Shape::elliptical((0.0, 0.0, n.frame.width, n.frame.height), radii);
    let content_radii = outer.within(content_rect).radii;

    let env = kernel.env_of(n.id);
    let pos = s.object_position.resolve(&env);
    let x_px = pos.x.at_basis(&env, 0.0);
    let x_pct = (pos.x.at_basis(&env, 100.0) - x_px) / 100.0;
    let y_px = pos.y.at_basis(&env, 0.0);
    let y_pct = (pos.y.at_basis(&env, 100.0) - y_px) / 100.0;

    let text_color = n.computed_row(StyleId::TextColor, |st| st.text_color);
    let color = s.tint_color.unwrap_or(text_color);

    let mut out = Map::new();
    out.insert("src".into(), src.into());
    out.insert("fit".into(), fit.into());
    out.insert("color".into(), color_json(color));
    out.insert(
        "contentBox".into(),
        json!([num(cx), num(cy), num(cw), num(ch)]),
    );
    out.insert(
        "position".into(),
        json!([num(x_pct), num(x_px), num(y_pct), num(y_px)]),
    );
    if content_radii.iter().any(|&(rx, ry)| rx > 0.0 || ry > 0.0) {
        out.insert(
            "contentRadii".into(),
            Value::Array(
                content_radii
                    .iter()
                    .map(|&(h, v)| json!([num(h), num(v)]))
                    .collect(),
            ),
        );
    }
    if let Some(role) = src.strip_prefix("symbol:") {
        if let Some(sym) = exact_kernel::symbol_path_in(role, SymbolSet::Material) {
            let natural = crate::paint::look::symbol_natural(n);
            if let Some((rx, ry, rw, rh)) = exact_kernel::object::placed(
                natural,
                s.object_fit,
                &s.object_position,
                content_rect,
                &env,
            ) {
                let paths: Vec<Value> = sym
                    .d
                    .split(';')
                    .map(|part| svg_path_json(&exact_kernel::svg::parse_d(part)))
                    .collect();
                let vb = exact_kernel::object::view_box(sym.view_box);
                let weight = n.computed_row(StyleId::FontWeight, |st| st.font_weight);
                let rtl = n.computed_row(StyleId::Direction, |st| st.direction) == Direction::Rtl;
                out.insert(
                    "symbol".into(),
                    json!({
                        "paths": paths,
                        "viewBox": [num(vb[0]), num(vb[1]), num(vb[2]), num(vb[3])],
                        "filled": sym.filled,
                        "evenOdd": sym.even_odd,
                        "mirror": sym.mirror && rtl,
                        "weight": weight,
                        "rect": [num(rx), num(ry), num(rw), num(rh)],
                    }),
                );
            }
        }
    } else if s.mask.has(StyleId::TintColor) {
        out.insert("tint".into(), color_json(color));
    }
    Value::Object(out)
}

fn progress_json(n: &NodeRef<'_>, s: &StyleProps, radii: [(f32, f32); 4]) -> Value {
    let p = exact_kernel::Progress::of(n.props);
    let start = n.props.get(PropId::Start).and_then(PropValue::as_float);
    let end = n.props.get(PropId::End).and_then(PropValue::as_float);
    let indeterminate = n.props.get(PropId::Value).is_none() && start.is_none();
    let circular = n.frame.width > 0.0
        && n.frame.height > 0.0
        && radii
            .iter()
            .all(|&(rx, ry)| rx >= n.frame.width / 2.0 - 0.5 && ry >= n.frame.height / 2.0 - 0.5);
    let default_accent = ColorValue::Role(roles::role("AccentColor").unwrap_or_default());
    let color = if indeterminate {
        if s.mask.has(StyleId::TextColor) {
            s.text_color
        } else {
            s.accent_color.unwrap_or(default_accent)
        }
    } else if circular {
        if let Some(accent) = s.accent_color {
            accent
        } else if s.mask.has(StyleId::TextColor) {
            s.text_color
        } else {
            default_accent
        }
    } else {
        s.accent_color.unwrap_or(default_accent)
    };
    let mut out = Map::new();
    let value = if p.value.is_finite() { p.value } else { 0.0 };
    let max = if p.max.is_finite() && p.max > 0.0 {
        p.max
    } else {
        1.0
    };
    out.insert("value".into(), json!(value));
    out.insert("max".into(), json!(max));
    out.insert("color".into(), color_json(color));
    if indeterminate {
        out.insert("indeterminate".into(), true.into());
    }
    if circular {
        out.insert("circular".into(), true.into());
    }
    if let (Some(a), Some(b)) = (start, end) {
        if a.is_finite() && b.is_finite() && b > a {
            out.insert("start".into(), json!(a));
            out.insert("end".into(), json!(b));
            if let Some(fmt) = n.props.str(PropId::TimeFormat).filter(|f| !f.is_empty()) {
                out.insert("format".into(), fmt.into());
            }
        }
    }
    Value::Object(out)
}

fn privacy_word(n: &NodeRef<'_>) -> Option<&'static str> {
    let raw = n.props.str(PropId::Dataset)?;
    let parsed: Value = serde_json::from_str(raw).ok()?;
    match parsed.get("privacy").and_then(Value::as_str) {
        Some("public") => Some("public"),
        Some("private") => Some("private"),
        _ => None,
    }
}

/// What TalkBack reads (LLP 1126 D5): the node's label, role and heading
/// level, and whether it is hidden.
fn access(n: &NodeRef<'_>, out: &mut Map<String, Value>) {
    for (prop, key) in [
        (PropId::AccessibilityLabel, "label"),
        (PropId::AccessibilityRole, "role"),
    ] {
        if let Some(v) = n.props.str(prop).filter(|v| !v.is_empty()) {
            out.insert(key.into(), v.into());
        }
    }
    let level = n
        .props
        .str(PropId::AccessibilityHeadingLevel)
        .and_then(|l| l.parse::<u8>().ok());
    if let Some(level) = level {
        out.insert("heading".into(), level.into());
    }
    if n.props.str(PropId::AccessibilityElementsHidden) == Some("true") {
        out.insert("hidden".into(), true.into());
    }
}

/// The text node's lines as the kernel broke them, in the node's box: each
/// line's text, its box and baseline, and its runs' styles, families,
/// decorations, UTF-16 ranges and extents in the node's box.
fn lines(
    kernel: &Kernel,
    plan: &Plan,
    text: &Shared,
    n: &NodeRef<'_>,
    s: &StyleProps,
) -> Vec<Value> {
    let widths = s.border_widths();
    let (pl, pt, pr, _) = kernel.resolved_padding(n.key).unwrap_or_default();
    let mut left = widths[3] + pl;
    let top = widths[0] + pt + kernel.text_line_offset(n);
    let mut width = (n.frame.width - left - widths[1] - pr).max(0.0);
    if let Some(item) = kernel.text_item_box(n) {
        left += item.x;
        width = item.width;
    }
    let computed = n.computed_style(StyleMask::INHERITED);
    let mut spec = text_spec(&computed, "");
    spec.strut = Run::from_style("", exact_kernel::TextStyle::from_style(&computed));
    let spec = spec.shown(
        &n.text_runs(),
        exact_kernel::text::Markup::from_prop(n.props.str(PropId::Markup)),
    );
    if spec.is_empty() {
        return Vec::new();
    }
    let paragraph = text.borrow_mut().paragraph(&spec, Some(width));
    let inherited_dec = ancestor_decoration(kernel, n);
    let mut meta = Vec::new();
    run_meta(kernel, n, inherited_dec, &mut meta);
    let mut out = Vec::new();
    for line in paragraph.layout_runs() {
        // A clamp's or an overflow's ellipsis is glyphs with an empty range at
        // the line's original end (`Shaped::ellipsize`): the line's text is
        // what the kept glyphs cover, then "…", the last run in logical order
        // taking it.
        let kept = || line.glyphs.iter().filter(|g| g.start != g.end);
        let ellipsis = line.glyphs.iter().any(|g| g.start == g.end);
        let Some(start) = kept().map(|g| g.start as usize).min() else {
            continue;
        };
        let end = kept().map(|g| g.end as usize).max().unwrap_or(start);
        let Some(shown) = line.text.get(start..end) else {
            continue;
        };
        let x = line
            .glyphs
            .iter()
            .map(|g| g.x)
            .fold(f32::INFINITY, f32::min);
        // Each canonical run's byte range in this line, in logical order.
        let mut spans: Vec<(usize, usize, usize)> = Vec::new();
        let mut logical: Vec<_> = kept().collect();
        logical.sort_by_key(|g| g.start);
        for g in logical {
            let (a, b) = (g.start as usize - start, g.end as usize - start);
            match spans.last_mut() {
                Some((run, _, e)) if *run == g.run(line.run_base) => *e = (*e).max(b),
                _ => spans.push((g.run(line.run_base), a, b)),
            }
        }
        let units = |bytes: usize| {
            shown
                .get(..bytes)
                .map_or(bytes, |p| p.encode_utf16().count())
        };
        let last = spans.len().saturating_sub(1);
        let runs: Vec<Value> = spans
            .iter()
            .enumerate()
            .filter_map(|(i, &(run, a, b))| {
                let r = paragraph.runs().get(run)?;
                let takes = ellipsis && i == last;
                let glyphs = || {
                    line.glyphs
                        .iter()
                        .filter(move |g| g.run(line.run_base) == run || (takes && g.start == g.end))
                };
                let size = glyphs().next().map_or(r.size, |g| g.font_size);
                let from = glyphs().map(|g| g.x).fold(f32::INFINITY, f32::min);
                let to = glyphs()
                    .map(|g| g.x + g.w)
                    .fold(f32::NEG_INFINITY, f32::max);
                let run_info = meta
                    .get(run)
                    .or_else(|| (meta.len() == 1).then(|| &meta[0]))
                    .copied();
                let color = run_info.map(|(c, _)| c);
                let dec =
                    run_info.map_or(inherited_dec, |(_, d)| d) | (r.mark & (UNDERLINE | STRIKE));
                let (family, font_asset) = resolve_font(plan, r.family, r.weight, r.italic);
                let mut item = Map::new();
                item.insert("x".into(), num(left + from));
                item.insert("width".into(), num(to - from));
                item.insert("start".into(), json!(units(a)));
                item.insert("end".into(), json!(units(b) + usize::from(takes)));
                item.insert("size".into(), num(size));
                item.insert("weight".into(), json!(r.weight));
                item.insert("italic".into(), json!(r.italic));
                item.insert("tabular".into(), json!(r.font_variant_numeric & 1 != 0));
                item.insert("letterSpacing".into(), num(r.letter_spacing));
                item.insert("color".into(), color.map(color_json).unwrap_or(Value::Null));
                if dec & UNDERLINE != 0 {
                    item.insert("underline".into(), true.into());
                }
                if dec & STRIKE != 0 {
                    item.insert("strike".into(), true.into());
                }
                if family != "sans-serif" {
                    item.insert("family".into(), family.into());
                }
                if let Some(asset) = font_asset {
                    item.insert("fontAsset".into(), asset.into());
                }
                Some(Value::Object(item))
            })
            .collect();
        let text = if ellipsis {
            format!("{shown}\u{2026}")
        } else {
            shown.to_owned()
        };
        out.push(json!({
            "text": text,
            "x": num(left + x),
            "top": num(top + line.line_top),
            "height": num(line.line_height),
            "baseline": num(top + line.line_y),
            "width": num(line.line_w),
            "rtl": line.rtl,
            "runs": runs,
        }));
    }
    out
}

fn decoration_bits(line: TextDecorationLine) -> u8 {
    match line {
        TextDecorationLine::None => 0,
        TextDecorationLine::Underline => UNDERLINE,
        TextDecorationLine::LineThrough => STRIKE,
        TextDecorationLine::UnderlineLineThrough => UNDERLINE | STRIKE,
    }
}

/// CSS Text Decoration 3 §2.1: decorations declared on ancestor boxes propagate
/// through descendant visible text.
fn ancestor_decoration(kernel: &Kernel, n: &NodeRef<'_>) -> u8 {
    let mut bits = 0u8;
    let mut cur = n.parent;
    while let Some(id) = cur {
        let Some(node) = kernel.node(id) else { break };
        bits |= decoration_bits(node.style.text_decoration_line);
        cur = node.parent;
    }
    bits
}

/// Each canonical run's unresolved colour and accumulated decoration bits,
/// in the paragraph's run order.
fn run_meta(kernel: &Kernel, n: &NodeRef<'_>, inherited_dec: u8, out: &mut Vec<(ColorValue, u8)>) {
    let dec = inherited_dec | decoration_bits(n.style.text_decoration_line);
    if n.props.str(PropId::Text).is_some() {
        out.push((n.text_color(), dec));
        return;
    }
    for child in n.children() {
        let Some(child) = kernel.node(child) else {
            continue;
        };
        if child.node_type == NodeType::Text {
            run_meta(kernel, &child, dec, out);
        } else if child.inline_box().is_some() {
            out.push((ColorValue::Fixed(exact_kernel::style::Color(0)), dec));
        }
    }
}

/// Resolve a plan font stack id into its generic family (`sans-serif`, `serif`,
/// `monospace`) and, when the stack names a bundled `@font-face`, the best
/// matching face's asset source path for `(weight, italic)`.
fn resolve_font<'a>(
    plan: &'a Plan,
    family_index: u16,
    weight: u16,
    italic: bool,
) -> (&'static str, Option<&'a str>) {
    let Some(stack) = plan.stacks.get(family_index as usize) else {
        return ("sans-serif", None);
    };
    let mut generic: Option<&'static str> = None;
    let mut asset: Option<&'a str> = None;
    for member_id in stack.members.iter() {
        let member = plan.stack_member(member_id);
        match member.kind {
            StackMemberKind::Family => {
                if asset.is_none() {
                    if let Some(fid) = member.family {
                        let fam = plan.familie(fid);
                        if fam.faces.len > 0 {
                            let best = fam.faces.iter().map(|i| plan.face(i)).min_by_key(|face| {
                                let style_penalty = u32::from(face.italic != italic) * 1000;
                                let weight_dist =
                                    if weight >= face.weight && weight <= face.weight_max {
                                        0
                                    } else {
                                        u32::from(weight.abs_diff(face.weight))
                                            .min(u32::from(weight.abs_diff(face.weight_max)))
                                    };
                                style_penalty + weight_dist
                            });
                            if let Some(face) = best {
                                asset = Some(plan.str(face.source));
                            }
                        }
                    }
                }
            }
            StackMemberKind::Serif | StackMemberKind::UiSerif => {
                generic.get_or_insert("serif");
            }
            StackMemberKind::Monospace | StackMemberKind::UiMonospace => {
                generic.get_or_insert("monospace");
            }
            StackMemberKind::SansSerif
            | StackMemberKind::UiSansSerif
            | StackMemberKind::SystemUi
            | StackMemberKind::UiRounded => {
                generic.get_or_insert("sans-serif");
            }
        }
    }
    (generic.unwrap_or("sans-serif"), asset)
}

fn path_ops_json(ops: &[PathOp]) -> Value {
    Value::Array(
        ops.iter()
            .map(|op| match *op {
                PathOp::Move(x, y) => json!(["M", num(x), num(y)]),
                PathOp::Line(x, y) => json!(["L", num(x), num(y)]),
                PathOp::Cubic(a, b, c, d, x, y) => {
                    json!(["C", num(a), num(b), num(c), num(d), num(x), num(y)])
                }
                PathOp::Close => json!(["Z"]),
            })
            .collect(),
    )
}

fn svg_path_json(path: &exact_kernel::svg::Path) -> Value {
    Value::Array(
        path.0
            .iter()
            .map(|seg| match *seg {
                Seg::Move(x, y) => json!(["M", num(x), num(y)]),
                Seg::Line(x, y) => json!(["L", num(x), num(y)]),
                Seg::Cubic(a, b, c, d, x, y) => {
                    json!(["C", num(a), num(b), num(c), num(d), num(x), num(y)])
                }
                Seg::Close => json!(["Z"]),
            })
            .collect(),
    )
}

fn visible(c: ColorValue) -> bool {
    c.resolve(false).a() != 0 || c.resolve(true).a() != 0
}

fn argb_i64(c: exact_kernel::Color) -> i64 {
    let [r, g, b, a] = crate::paint::rgba(c);
    i64::from(u32::from_be_bytes([a, r, g, b]) as i32)
}

fn color_pair(light: exact_kernel::Color, dark: exact_kernel::Color) -> Value {
    json!({ "l": argb_i64(light), "d": argb_i64(dark) })
}

fn color_json(c: ColorValue) -> Value {
    if let ColorValue::Role(id) = c {
        if let Some((material, percent)) =
            roles::role_of(id).and_then(|role| palette::material_of(role.name))
        {
            return json!({ "m": material as usize, "a": percent });
        }
    }
    color_pair(c.resolve(false), c.resolve(true))
}

fn num(v: f32) -> Value {
    if !v.is_finite() {
        return json!(0.0);
    }
    // Hundredths of a point: more is noise, and the tree stays small.
    json!(((v as f64) * 100.0).round() / 100.0)
}

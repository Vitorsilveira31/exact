//! The extent of a row and of the boxes around it, as far as the plan fixes them.
use super::*;
use exact_core::SmallSort;

fn fixed_height(p: &Plan, id: NodesId) -> bool {
    style(p, id, StyleId::Height).is_some_and(|b| every_value(p, &b, |v| fixed(v).is_some()))
}

fn matching_height_limit(p: &Plan, id: NodesId, limit: StyleId) -> bool {
    let units = |key| {
        let b = unique_style_binding(p, id, key).filter(|b| b.written)?;
        layout_units(&unthemed_literal(p, &b)?)
    };
    units(limit).is_some_and(|n| units(StyleId::Height) == Some(n))
}

fn placed_by_parent(b: &BindingsRow) -> bool {
    !(b.kind == BindingKind::Prop
        && matches!(
            PropId::from_wire(b.id),
            Some(
                PropId::SemanticTag
                    | PropId::Popover
                    | PropId::NavigationKey
                    | PropId::NavigationSplit
            )
        ))
}

fn block_binding<const COMPONENTS: bool>(p: &Plan, id: NodesId, b: &BindingsRow) -> bool {
    if b.kind == BindingKind::Prop {
        return placed_by_parent(b);
    }
    b.id != StyleId::Display as u16
        || local_values::<COMPONENTS>(p, id, b, |v| v.as_str() == Some("block"))
}

fn flow_block<const COMPONENTS: bool>(p: &Plan, id: NodesId) -> bool {
    matches!(
        NodeType::from_wire(p.node(id).node_type),
        Some(NodeType::View | NodeType::List)
    ) && !enabled(p, id)
        && bindings(p, id).all(|b| match b.style_id() {
            Some(StyleId::SafeArea) => false,
            Some(StyleId::PositionType) => local_values::<COMPONENTS>(p, id, &b, |v| {
                matches!(v.as_str(), Some("static" | "relative"))
            }),
            _ => block_binding::<COMPONENTS>(p, id, &b),
        })
}

// A border style alone can consume the default width inside the declared height.
fn exact_block_heights<const COMPONENTS: bool>(p: &Plan, id: NodesId) -> Option<Vec<i32>> {
    use StyleId::*;
    let in_flow = match crate::sites::enclosing(p, id) {
        Some(outer) => flow_block::<COMPONENTS>(p, outer),
        // A component body or slot fill can mount in a flex container without a declared parent.
        None => p.node(id).arm.is_none(),
    };
    if !in_flow || !flow_block::<COMPONENTS>(p, id) {
        return None;
    }
    let mut heights = Vec::new();
    for (key, b) in style_bindings(p, id) {
        match key {
            Height
                if local_values::<COMPONENTS>(p, id, &b, |v| {
                    layout_units(v).is_some_and(|u| {
                        heights.push(u);
                        true
                    })
                }) => {}
            MinHeight | MaxHeight if matching_height_limit(p, id, key) => {}
            Height | MinHeight | MaxHeight | PaddingTop | PaddingBottom | BorderWidthTop
            | BorderWidthBottom | BorderStyleTop | BorderStyleBottom => return None,
            _ => {}
        }
    }
    heights.small_sort();
    heights.dedup();
    (!heights.is_empty()).then_some(heights)
}

fn absolute(v: &Value) -> bool {
    v.as_str().is_none_or(|s| !s.contains('%'))
}

fn eager_height_value(v: &Value, bases: &[i32]) -> bool {
    if layout_units(v).is_some() {
        return true;
    }
    let Some(text) = v.as_str().and_then(|s| s.strip_suffix('%')) else {
        return false;
    };
    let (Some(percent), Some(bp)) = (
        crate::computed::parse_css_number_open(text),
        exact_core::style_ir::literal::basis_points(text),
    ) else {
        return false;
    };
    // The baker stores the percentage in f32. Large adjacent hundredths can alias.
    exact_num::roundtrip_basis_points(percent as f32) == Some(bp)
        && bases.iter().all(|&basis| {
            let product = i64::from(basis) * i64::from(bp);
            let units = product / 10_000;
            product % 10_000 == 0
                && units <= i64::from(i32::MAX)
                && f64::from(units as f32) == units as f64
        })
}

// With no other flex items or insets, the whole track is available to the fill.
fn full_column_height<const COMPONENTS: bool>(
    p: &Plan,
    id: NodesId,
    fixed_children: &impl Fn(usize, usize) -> bool,
) -> bool {
    use StyleId::*;
    let Some(track) = p.node(id).parent else {
        return false;
    };
    let required = [Display, FlexDirection, Height]
        .into_iter()
        .all(|k| style(p, track, k).is_some());
    fixed_children(track.0 as usize, 1)
        && fixed_children(id.0 as usize, 0)
        && crate::sites::enclosing(p, track).is_some_and(|n| flow_block::<COMPONENTS>(p, n))
        && required
        && [track, id].into_iter().all(|node| {
            p.node(node).node_type == NodeType::View as u8
                && bindings(p, node).all(|b| {
                    if b.kind == BindingKind::Prop {
                        return block_binding::<COMPONENTS>(p, node, &b);
                    }
                    let kw = |w| local_values::<COMPONENTS>(p, node, &b, |v| v.as_str() == Some(w));
                    match StyleId::from_bit(b.id.into()) {
                        Some(Display) => kw("flex"),
                        Some(FlexDirection) => kw("column"),
                        Some(Height) if node == id => kw("100%"),
                        Some(Height) => {
                            local_values::<COMPONENTS>(p, node, &b, |v| layout_units(v).is_some())
                        }
                        Some(PositionType) => kw("static") || kw("relative"),
                        Some(key @ (MinHeight | MaxHeight)) => {
                            node == track && matching_height_limit(p, track, key)
                        }
                        Some(
                            SafeArea | FlexBasis | MarginTop | MarginBottom | PaddingTop
                            | PaddingBottom | PaddingLeft | PaddingRight | PaddingInlineStart
                            | PaddingInlineEnd | BorderWidthTop | BorderWidthBottom
                            | BorderWidthLeft | BorderWidthRight | BorderStyleTop
                            | BorderStyleBottom | BorderStyleLeft | BorderStyleRight,
                        ) => false,
                        _ => true,
                    }
                })
        })
}

// Eager rows are normal children of the scrollport. Block layout supplies its
// content height, or treats the percentage as auto when the height is indefinite.
fn direct_row_height<const COMPONENTS: bool>(p: &Plan, port: NodesId, id: NodesId) -> bool {
    use StyleId::*;
    matches!(
        NodeType::from_wire(p.node(id).node_type),
        Some(NodeType::View | NodeType::Text)
    ) && flow_block::<COMPONENTS>(p, port)
        && (p.node(port).arm.is_none() || crate::sites::enclosing(p, port).is_some())
        && bindings(p, id).all(|b| match b.style_id() {
            Some(Height) => local_values::<COMPONENTS>(p, id, &b, |v| eager_height_value(v, &[])),
            Some(PositionType) => local_values::<COMPONENTS>(p, id, &b, |v| {
                matches!(v.as_str(), Some("static" | "relative"))
            }),
            Some(SafeArea) => false,
            _ => b.is_prop(PropId::SemanticTag) || placed_by_parent(&b),
        })
}

fn exact_eager_height<const COMPONENTS: bool>(p: &Plan, id: NodesId) -> bool {
    use StyleId::*;
    if p.node(id).node_type != NodeType::View as u8 || !flow_block::<COMPONENTS>(p, id) {
        return false;
    }
    let Some(bases) = crate::sites::enclosing(p, id)
        .and_then(|parent| exact_block_heights::<COMPONENTS>(p, parent))
    else {
        return false;
    };
    // An implied limit can clamp the height between grid points.
    style_bindings(p, id).all(|(key, b)| match key {
        Height => local_values::<COMPONENTS>(p, id, &b, |v| eager_height_value(v, &bases)),
        MinHeight | MaxHeight => {
            local_values::<COMPONENTS>(p, id, &b, |v| layout_units(v).is_some())
        }
        _ => true,
    })
}

fn indefinite_flex_row(p: &Plan, id: NodesId) -> bool {
    style(p, id, StyleId::Display)
        .is_some_and(|b| !every_value(p, &b, |v| v.as_str() != Some("flex")))
        && horizontal_direction(p, id)
        && !fixed_height(p, id)
}

pub(super) fn single_row_template(
    p: &Plan,
    port: NodesId,
) -> Result<(ArmsId, NodesId), &'static str> {
    let mut content = p.regions.iter().filter(|r| r.parent == Some(port));
    let arm = content
        .next()
        .filter(|r| r.kind == RegionKind::Each && r.arms.len == 1)
        .and_then(|r| r.arms.iter().next())
        .ok_or("list.window-content")?;
    if content.next().is_some() || p.nodes.iter().any(|n| n.parent == Some(port)) {
        return Err("list.window-content");
    }
    let mut roots = p
        .nodes
        .iter()
        .enumerate()
        .filter(|(_, n)| n.arm == Some(arm) && n.parent.is_none());
    let (index, _) = roots.next().ok_or("list.row-root")?;
    if roots.next().is_some()
        || p.regions
            .iter()
            .any(|r| r.arm == Some(arm) && r.parent.is_none())
    {
        return Err("list.row-root");
    }
    Ok((arm, NodesId(index as u32)))
}

fn layout_units(v: &Value) -> Option<i32> {
    let n = v
        .as_number()
        .or_else(|| crate::computed::parse_css_number_open(v.as_str()?.strip_suffix("px")?))?;
    let units = n * 64.;
    (n >= 0. && units == f64::from(units as i32) && n == f64::from(n as f32))
        .then_some(units as i32)
}

fn local_values<const COMPONENTS: bool>(
    p: &Plan,
    site: NodesId,
    b: &BindingsRow,
    mut allows: impl FnMut(&Value) -> bool,
) -> bool {
    use crate::display_scope::{guard_payload, guard_slot};
    use exact_plan::{Opcode as Op, SlotsId};
    let mut accepted = |v: &Value| {
        v.as_str()
            .is_none_or(|s| crate::theme::any_token(p, s).is_none())
            && allows(v)
    };
    if let Some(value) = crate::literal_value(p, b) {
        return accepted(&value);
    }
    let code = p.code_at(b.expr);
    let direct = crate::direct(&code, Op::LoadSlot).is_some();
    let arm = p.node(site).arm;
    let scoped = Scan::instructions(&code).all(|i| match i.op {
        // A derive can hide a caller's argument or alias a slot supplied by the host.
        Op::LoadDerive | Op::LoadParam | Op::LoadLocal | Op::BindLocal | Op::DropLocal => false,
        // List geometry requires an item in the row's own arm chain.
        Op::LoadBound | Op::LoadItem | Op::LoadIndex => {
            guard_payload::<COMPONENTS, true>(p, None, arm, i.args[0] as usize, i.op).is_some()
        }
        Op::LoadSlot => {
            let slot = SlotsId(i.args[0] as u32);
            guard_slot::<COMPONENTS>(p, arm, slot, false).is_some()
                && (!direct || !crate::code::external_slot(p, slot))
        }
        _ => true,
    });
    let minimum = b.id == StyleId::MinWidth as u16;
    scoped
        && crate::code::binding_values::<0>(p, b, None, minimum, false, |v| {
            accepted(&v).then_some(())
        })
        .is_some()
}

fn keyed_min_width<const COMPONENTS: bool>(p: &Plan, port: NodesId) -> bool {
    use StyleId::*;
    let Ok((arm, row)) = single_row_template(p, port) else {
        return false;
    };
    // Uses and slot outlets contribute children outside the node table.
    let sibling = |parent: Option<NodesId>, owner| {
        parent == Some(port) || parent.is_none() && owner == Some(arm)
    };
    if p.node(row).node_type != NodeType::View as u8
        || p.component_uses.iter().any(|u| sibling(u.parent, u.arm))
        || p.component_slots.iter().any(|s| sibling(s.parent, s.arm))
    {
        return false;
    }
    let block = |id| bindings(p, id).all(|b| block_binding::<COMPONENTS>(p, id, &b));
    if !block(port) || !block(row) {
        return false;
    }
    let mut positive = false;
    for (key, b) in style_bindings(p, row) {
        match key {
            MinWidth
                if b.written
                    && local_values::<COMPONENTS>(p, row, &b, |v| {
                        layout_units(v).is_some_and(|n| n > 0)
                    }) =>
            {
                positive = true
            }
            PositionType
                if local_values::<COMPONENTS>(p, row, &b, |v| v.as_str() == Some("static")) => {}
            MinWidth | PositionType | MarginLeft | MarginRight | MarginInlineStart
            | MarginInlineEnd | Translate | TranslatePercent | TranslateZ | Scale => return false,
            _ => {}
        }
    }
    positive
}

#[derive(PartialEq)]
enum FlexRole {
    Row,
    // Holds the least width of the row, which a full-width port takes whole.
    Port(i32),
    Sibling,
}

// The row supplies a lower bound in layout units. Reserve a fixed sibling's
// whole width and one unit per equal share, including the scroll port.
fn flex_units(p: &Plan, id: NodesId, role: FlexRole) -> Option<i32> {
    use StyleId::*;
    let row = role == FlexRole::Row;
    let mut seen = exact_schema::StyleMask::EMPTY;
    let (mut width, mut minimum) = (None, None);
    for b in bindings(p, id) {
        if b.kind == BindingKind::Prop {
            if !placed_by_parent(&b) {
                return None;
            }
            continue;
        }
        let key = StyleId::from_bit(b.id.into())?;
        if !key.affects_layout()
            || matches!(
                key,
                Height
                    | MinHeight
                    | MaxHeight
                    | PaddingTop
                    | PaddingBottom
                    | FlexShrink
                    | BoxSizing
                    | OverflowY
            )
        {
            continue;
        }
        if seen.has(key) {
            return None;
        }
        seen.set(key);
        let v = unthemed_literal(p, &b)?;
        match key {
            PositionType if matches!(v.as_str(), Some("static" | "relative")) => {}
            Appearance if v.as_str() == Some("none") => {}
            Display if row && v.as_str() == Some("flex") => {}
            FlexDirection if row && matches!(v.as_str(), Some("row" | "row-reverse")) => {}
            Width if v.as_str() == Some("100%") => match role {
                FlexRole::Row => {}
                FlexRole::Port(row) => width = Some(row),
                FlexRole::Sibling => return None,
            },
            Width => width = Some(layout_units(&v)?),
            MinWidth => minimum = Some(layout_units(&v)?),
            FlexGrow if row || v.as_number() == Some(1.) => {}
            FlexBasis if row || layout_units(&v) == Some(0) || v.as_str() == Some("0%") => {}
            _ => return None,
        }
    }
    if row {
        // A host viewport always has at least one unit of usable width.
        return Some(width.unwrap_or(1).max(minimum.unwrap_or(0)));
    }
    match (seen.has(FlexGrow), seen.has(FlexBasis), width, minimum) {
        // The port's automatic minimum can only enlarge it. A sibling's
        // automatic minimum could consume the port's share.
        (true, true, None, Some(0)) => Some(1),
        (true, true, None, None) if role != FlexRole::Sibling => Some(1),
        (false, false, Some(n), None | Some(0)) if n > 0 || role == FlexRole::Sibling => Some(n),
        _ => None,
    }
}

fn positive_flex_width(p: &Plan, port: NodesId) -> bool {
    let Some(row) = p.node(port).parent else {
        return false;
    };
    let root = p.node(row);
    // A region, component call or slot can add items outside the node table.
    if root.parent.is_some()
        || root.arm.is_some()
        || root.node_type != NodeType::View as u8
        || p.regions.iter().any(|r| r.parent == Some(row))
        || p.component_uses.iter().any(|u| u.parent == Some(row))
        || p.component_slots.iter().any(|s| s.parent == Some(row))
    {
        return false;
    }
    let Some(row_width) = flex_units(p, row, FlexRole::Row) else {
        return false;
    };
    let mut available = row_width;
    for (i, node) in p
        .nodes
        .iter()
        .enumerate()
        .filter(|(_, n)| n.parent == Some(row))
    {
        let id = NodesId(i as u32);
        let role = if id == port {
            FlexRole::Port(row_width)
        } else {
            FlexRole::Sibling
        };
        if !matches!(
            NodeType::from_wire(node.node_type),
            Some(NodeType::View | NodeType::List)
        ) {
            return false;
        }
        let Some(required) = flex_units(p, id, role) else {
            return false;
        };
        available -= required;
        if available < 0 {
            return false;
        }
    }
    true
}

pub(super) fn box_shape<const COMPONENTS: bool>(
    p: &Plan,
    id: NodesId,
    window: bool,
    count: &mut impl FnMut(String, AdmissionSite),
) {
    let parent = exact_core_regions::template::layout_parent(p, &p.node(id));
    let display = parent.and_then(|id| style(p, id, StyleId::Display));
    let flex = display.is_some_and(|b| !every_value(p, &b, |v| v.as_str() != Some("flex")));
    let horizontal = flex && parent.is_some_and(|id| horizontal_direction(p, id));
    let block = !flex
        && !display.is_some_and(|b| every_value(p, &b, |v| v.as_str() == Some("grid")))
        && !parent.is_some_and(|id| {
            matches!(
                NodeType::from_wire(p.node(id).node_type),
                Some(NodeType::ScrollView | NodeType::List)
            )
        });
    let positive_width = |id| {
        [StyleId::Width, StyleId::MinWidth].into_iter().any(|k| {
            style(p, id, k)
                .is_some_and(|b| every_value(p, &b, |v| fixed(v).is_some_and(|n| n > 0.)))
        })
    };
    let possibly_zero =
        style(p, id, StyleId::Width).is_some_and(|b| !every_value(p, &b, |v| fixed(v) != Some(0.)));
    if !window && (horizontal || possibly_zero) && !positive_width(id) {
        // A zero-area child cannot supply a scrollable overflow rectangle. Its
        // height still contributes to the current engine's eager content size.
        let rows_have_width = if p.regions.iter().any(|r| r.parent == Some(id)) {
            keyed_min_width::<COMPONENTS>(p, id)
        } else {
            p.nodes
                .iter()
                .enumerate()
                .all(|(i, n)| n.parent != Some(id) || positive_width(NodesId(i as u32)))
        };
        if !(rows_have_width || horizontal && positive_flex_width(p, id)) {
            count("list.eager-cross-size".into(), AdmissionSite::Node(id));
        }
    }
    let root_list = parent.is_none();
    let zero = |v: &Value| fixed(v) == Some(0.) || matches!(v.as_str(), Some("auto" | "0" | "0%"));
    let corner = |v: &Value| fixed(v).is_some() || v.as_str() == Some("0%");
    for (site, key, b) in written_styles(p, id) {
        use StyleId::*;
        let refusal = match key {
            Top | Right | Bottom | Left | InsetInlineStart | InsetInlineEnd
                if root_list && !every_value(p, &b, zero) =>
            {
                "list.root-inset"
            }
            Direction if root_list && !every_value(p, &b, |v| v.as_str() != Some("rtl")) => {
                "list.root-direction"
            }
            OverflowY
                if !window
                    && !every_value(p, &b, |v| {
                        matches!(v.as_str(), Some("auto" | "scroll" | "hidden"))
                    }) =>
            {
                "list.scroll-overflow"
            }
            AlignContent
                if !every_value(p, &b, |v| {
                    let position = v.as_str().and_then(|v| v.rsplit(' ').next());
                    !matches!(position, Some("center" | "end" | "flex-end"))
                }) =>
            {
                "list.content-alignment"
            }
            MarginTop | MarginBottom if block && !every_value(p, &b, zero) => {
                "list.collapsing-margin"
            }
            FlexBasis if flex && !every_value(p, &b, |v| absolute(v) || zero(v)) => {
                "list.percentage-box"
            }
            PaddingLeft | PaddingRight | PaddingInlineStart | PaddingInlineEnd
                if horizontal && !every_value(p, &b, |v| absolute(v) || !window && zero(v)) =>
            {
                "list.percentage-box"
            }
            BorderRadiusTopLeft
            | BorderRadiusTopRight
            | BorderRadiusBottomRight
            | BorderRadiusBottomLeft
                if !every_value(p, &b, absolute) && (window || !every_value(p, &b, corner)) =>
            {
                "list.percentage-box"
            }
            _ => continue,
        };
        count(refusal.into(), site);
    }
}

// A full cross size copies the strip's resolved height without rounding
// another fraction per card. Every intervening box must supply a basis.
fn full_strip_height(
    p: &Plan,
    port: NodesId,
    id: NodesId,
    styles: Option<&crate::StyleUnit>,
) -> bool {
    use exact_core::style_ir::StyleValue;
    let plain = |s: &str| crate::theme::any_token(p, s).is_none();
    let keyword = |key, word: &str| {
        unique_style_binding(p, port, key)
            .is_some_and(|b| every_value(p, &b, |v| v.as_str() == Some(word) && plain(word)))
    };
    if !keyword(StyleId::Display, "flex")
        || (style(p, port, StyleId::FlexDirection).is_some()
            && !keyword(StyleId::FlexDirection, "row"))
        || !plain("100%")
    {
        return false;
    }
    for box_id in ancestors(p, id) {
        let Some(b) = unique_style_binding(p, box_id, StyleId::Height) else {
            return false;
        };
        let ok = every_value(p, &b, |v| {
            if let Some(s) = v.as_str() {
                if !plain(s) || (s != "100%" && (s.contains('%') || s.contains("var("))) {
                    return false;
                }
                if s == "100%" {
                    return box_id != port;
                }
            }
            layout_units(v).is_some_and(|n| n > 0)
                || matches!(
                    styles.and_then(|s| (s.parse)(p, &b, v)),
                    Some(crate::Declaration::Set(
                        StyleValue::Math(_) | StyleValue::Inset(_) | StyleValue::Length(_)
                    ))
                )
        });
        if !ok {
            return false;
        }
        if box_id == port {
            return true;
        }
    }
    false
}

/// Whether an expression spells a percentage. A computed number does not.
pub fn names_share(p: &Plan, b: &BindingsRow) -> bool {
    spells(p, b, "%")
}

/// Whether a text in an expression contains `part`.
pub fn spells(p: &Plan, b: &BindingsRow, part: &str) -> bool {
    Scan::instructions(&p.code_at(b.expr)).any(|i| {
        i.op == exact_plan::Opcode::Str && p.str(exact_plan::StrId(i.args[0] as u32)).contains(part)
    })
}

/// Both the flow of eager siblings and the measured index add each row's extent.
/// Resolve authored nodes through region arms so conditional descendants count too.
pub(super) fn row_geometry<const COMPONENTS: bool>(
    p: &Plan,
    port: NodesId,
    window: bool,
    images: bool,
    styles: Option<&crate::StyleUnit>,
    fixed_children: &impl Fn(usize, usize) -> bool,
    count: &mut impl FnMut(String, AdmissionSite),
) {
    let across = window && runs_across(p, port);
    // A child belongs to the same list as its parent. The plan may put the
    // parent later, in which case follow the remaining ancestors directly.
    let mut inside = Vec::with_capacity(p.nodes.len());
    for (i, node) in p.nodes.iter().enumerate() {
        let parent = crate::sites::enclosing_row(p, &node);
        let root = parent == Some(port);
        let member = root
            || parent.is_some_and(|n| {
                inside
                    .get(n.0 as usize)
                    .copied()
                    .unwrap_or_else(|| ancestors(p, n).any(|a| a == port))
            });
        inside.push(member);
        if !member {
            continue;
        }
        let id = NodesId(i as u32);
        if !images && node.node_type == NodeType::Image as u8 {
            count("list.row-image".into(), AdmissionSite::Node(id));
        }
        for (site, key, b) in written_styles(p, id) {
            // A shorthand can vary horizontally and leave both vertical arms equal.
            let inset = |text: &str| {
                if text != "0%" {
                    return !text.contains('%');
                }
                !window
                    || matches!(key, StyleId::PaddingTop | StyleId::PaddingBottom)
                        && crate::direct(&p.code_at(b.expr), exact_plan::Opcode::Str).is_some()
                        && crate::theme::any_token(p, "0%").is_none()
            };
            use StyleId::*;
            let reason = match key {
                PaddingTop | PaddingBottom | MarginTop | MarginBottom
                    if !crate::code::word_domain::<false>(p, &b, inset) =>
                {
                    "list.row-percentage-inset"
                }
                // The percentage resolves against the nearest fixed height; an
                // automatic flex row before it gives the engines two answers.
                Height | MinHeight | MaxHeight
                    if window
                        && !every_value(p, &b, absolute)
                        && ancestors(p, id).take_while(|&n| n != port).find_map(|n| {
                            fixed_height(p, n)
                                .then_some(false)
                                .or_else(|| indefinite_flex_row(p, n).then_some(true))
                        }) == Some(true) =>
                {
                    "list.window-flex-percentage-height"
                }
                Height | MinHeight | MaxHeight
                    if !window
                        && !every_value(p, &b, |v| {
                            absolute(v)
                                || key == Height
                                    && v.as_str() == Some("100%")
                                    && full_strip_height(p, port, id, styles)
                        })
                        && (key != Height
                            || !(root && direct_row_height::<COMPONENTS>(p, port, id))
                                && !exact_eager_height::<COMPONENTS>(p, id)
                                && !full_column_height::<COMPONENTS>(p, id, fixed_children)) =>
                {
                    "list.row-percentage-height"
                }
                MarginTop | MarginBottom
                    if root
                        && window
                        && !every_value(p, &b, |v| fixed(v).is_some_and(|n| n >= 0.)) =>
                {
                    "list.row-margin"
                }
                MarginLeft | MarginRight | MarginInlineStart | MarginInlineEnd
                    if root
                        && across
                        && !every_value(p, &b, |v| fixed(v).is_some_and(|n| n >= 0.)) =>
                {
                    "list.row-margin"
                }
                // The wrapper of an item fits its content, so a share of it is a circle.
                Width | MinWidth | MaxWidth
                    if root
                        && across
                        && !(key == Width
                            && unthemed_literal(p, &b)
                                .is_some_and(|v| v.as_str() == Some("100%")))
                        && names_share(p, &b) =>
                {
                    "list.row-percentage-width"
                }
                FlexBasis
                    if root && window && !every_value(p, &b, |v| v.as_str() == Some("auto")) =>
                {
                    "list.row-flex-basis"
                }
                PositionType
                    if root && window && !every_value(p, &b, |v| v.as_str() == Some("static")) =>
                {
                    "list.row-position"
                }
                _ => continue,
            };
            count(reason.into(), site);
        }
    }
}

#[test]
fn rows_are_found_whatever_the_order_of_the_nodes() {
    use NodeType::{Image, List, View};
    let mut b = exact_plan::builder::PlanBuilder::new(1, 1);
    // Node 1 is listed before both its parent and the list. Node 5 is beside the list.
    for (order, (kind, parent)) in [
        (View, None),
        (Image, Some(3)),
        (List, Some(0)),
        (View, Some(2)),
        (Image, Some(3)),
        (Image, Some(0)),
    ]
    .into_iter()
    .enumerate()
    {
        let parent = parent.map(NodesId);
        b.node(kind as u8, parent, None, order as u32, &[], &[], None);
    }
    let p = b.finish().unwrap();
    let mut found = Vec::new();
    row_geometry::<false>(
        &p,
        NodesId(2),
        false,
        false,
        None,
        &|_, _| false,
        &mut |_, site| {
            found.push(site);
        },
    );
    assert_eq!(found, [1, 4].map(|i| AdmissionSite::Node(NodesId(i))));
}

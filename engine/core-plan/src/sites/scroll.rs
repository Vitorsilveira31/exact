//! What clips and what scrolls, on which axis.
use super::*;

/// Whether the node's clipping needs the clip lowering: a scroll view, or an
/// overflow declaration on any node.
pub fn needs_clips(p: &Plan, n: &NodesRow) -> bool {
    NodeType::from_wire(n.node_type).is_some_and(NodeType::scrolls_by_default)
        || node_bindings(p, n)
            .any(|b| b.is_style(StyleId::OverflowX) || b.is_style(StyleId::OverflowY))
}

/// The bound axes used by nodes and whether any belongs to a list.
/// Binding ranges can overlap or leave rows in the wire table unused.
pub fn bound_overflows(p: &Plan) -> (Vec<bool>, bool) {
    let mut used = Vec::new();
    let mut lists = false;
    for node in p.nodes.iter() {
        for id in node.bindings.iter() {
            if bound_overflow(p, &p.binding(id)) {
                if used.is_empty() {
                    used.resize(p.bindings.len(), false);
                }
                used[id.0 as usize] = true;
                lists |= node.node_type == NodeType::List as u8;
            }
        }
    }
    (used, lists)
}

/// A computed axis defers admission until a node uses it.
pub fn bound_overflow(p: &Plan, b: &BindingsRow) -> bool {
    (b.is_style(StyleId::OverflowX) || b.is_style(StyleId::OverflowY))
        && matches!(
            crate::code::Scan::default().literal(&p.code_at(b.expr)),
            Err(crate::code::ExpressionError::Opcode(_))
        )
}

/// What a node clips to its padding box.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Clips {
    #[default]
    Never,
    Always,
    /// The live overflow decides.
    Chosen,
}

impl Clips {
    /// The scene clips both axes or neither.
    pub fn now(self, style: Option<&exact_core::style_ir::ComputedStyle>) -> bool {
        match self {
            Self::Never => false,
            Self::Always => true,
            Self::Chosen => style.is_some_and(|s| s.clips()),
        }
    }
}

pub(crate) fn clips(link: Option<&'static crate::ClipUnit>, p: &Plan, n: &NodesRow) -> Clips {
    let Some(unit) = link else {
        return Clips::Never;
    };
    if unit.choice.is_some_and(|choice| choice(p, n)) {
        Clips::Chosen
    } else if (unit.axes)(p, n) == [true; 2] {
        Clips::Always
    } else {
        Clips::Never
    }
}

/// Whether a box or paragraph chooses between values that show and clip its overflow. A choice
/// that can scroll would need a scroll view on one of its arms.
pub fn clip_choice(p: &Plan, n: &NodesRow) -> bool {
    let clips = |word: &str| {
        matches!(word, "visible" | "hidden" | "clip") && crate::theme::any_token(p, word).is_none()
    };
    let (mut axes, mut computed) = ([false; 2], false);
    let known = node_bindings(p, n).all(|b| {
        let y = b.is_style(StyleId::OverflowY);
        if !y && !b.is_style(StyleId::OverflowX) {
            return true;
        }
        let known = if bound_overflow(p, &b) {
            computed = true;
            // A saved or late string can hold a word that the app never writes.
            crate::code::binding_closed_values(p, &b, |v| {
                v.as_str().is_some_and(clips).then_some(())
            })
            .is_some()
        } else {
            b.direct_text(p).is_some_and(clips)
        };
        !core::mem::replace(&mut axes[usize::from(y)], true) && known
    });
    let kind = NodeType::from_wire(n.node_type);
    known && computed && matches!(kind, Some(NodeType::View | NodeType::Text))
}

/// The clipped axes through the product's clip link; a node that needs none clips nothing.
pub(crate) fn axes(clips: Option<&'static crate::ClipUnit>, p: &Plan, n: &NodesRow) -> [bool; 2] {
    clips.map_or([false; 2], |unit| (unit.axes)(p, n))
}

// Horizontal input can only move right from the start of the scrollport.
fn scrolls_right(p: &Plan, mut id: NodesId, all_ltr: &mut Option<bool>) -> bool {
    let direction = |b: &BindingsRow| b.is_style(StyleId::Direction);
    let ltr = |b: BindingsRow| {
        b.direct_text(p) == Some("ltr") && crate::theme::any_token(p, "ltr").is_none()
    };
    loop {
        let node = p.node(id);
        let mut rows = node_bindings(p, &node).filter(direction);
        if let Some(b) = rows.next() {
            return rows.next().is_none() && ltr(b);
        }
        let Some(parent) = enclosing(p, id) else {
            // A component may inherit from several different use sites.
            return node.arm.is_none()
                || p.component_defs.is_empty()
                || *all_ltr.get_or_insert_with(|| p.bindings.iter().filter(direction).all(ltr));
        };
        id = parent;
    }
}

// A native host can report vertical movement if any leaf extends below the row.
// An id can make the row a search result whose controller replaces its height.
fn frame_height(p: &Plan, n: &NodesRow, port: bool) -> Option<f64> {
    use StyleId::{self, *};
    let node = NodeType::from_wire(n.node_type)?;
    if !port && !matches!(node, NodeType::View | NodeType::Text) {
        return None;
    }
    let mut height = None;
    let mut fixed = n.parent.is_none() && n.arm.is_none();
    for b in node_bindings(p, n) {
        if b.kind == BindingKind::Prop {
            match PropId::from_wire(b.id)? {
                PropId::TestId | PropId::AccessibilityLabel => {}
                // An implicit role still reaches the host. An alert dialog owns its content.
                PropId::AccessibilityRole if !b.written => match (node, b.direct_text(p)?) {
                    (NodeType::List, "list")
                    | (NodeType::Text, "paragraph")
                    | (NodeType::View, "blockquote") => {}
                    _ => return None,
                },
                PropId::Text if node == NodeType::Text => {}
                PropId::Virtualized if port => {}
                _ => return None,
            }
            continue;
        }
        match StyleId::from_bit(b.id.into())? {
            Height if height.is_none() => {
                let h = crate::literal_value(p, &b)?.as_number()?;
                if h <= 0. || h * 64. != f64::from((h * 64.) as i32) || h != f64::from(h as f32) {
                    return None;
                }
                // AppKit snaps both port edges to device pixels but compares the unsnapped content.
                if port && h != f64::from(h as i32) {
                    return None;
                }
                height = Some(h);
            }
            FlexShrink if port => {
                if crate::literal_value(p, &b)?.as_number()? != 0. {
                    return None;
                }
                fixed = true;
            }
            Width | MinWidth | MaxWidth | FlexShrink | BackgroundColor | TextColor | Opacity => {}
            Appearance | Direction | Display | FlexDirection | JustifyContent | ColumnGap
            | OverflowX | OverflowY
                if port => {}
            PositionType
                if port
                    && !b.written
                    && b.direct_text(p)? == "relative"
                    && crate::theme::any_token(p, "relative").is_none() => {}
            _ => return None,
        }
    }
    if port && !fixed {
        return None;
    }
    height
}

pub(crate) fn horizontal_ports<const LISTS: bool>(p: &Plan, children: &[usize]) -> Vec<bool> {
    let mut all_ltr = None;
    let mut heights: Vec<_> = p
        .nodes
        .iter()
        .enumerate()
        .map(|(i, n)| {
            if n.bindings
                .iter()
                .any(|id| bound_overflow(p, &p.binding(id)))
                && horizontal_port::<LISTS>(p, NodesId(i as u32), &mut all_ltr)
            {
                frame_height(p, &n, true)
            } else {
                None
            }
        })
        .collect();
    for (i, n) in p.nodes.iter().enumerate() {
        if let Some(parent) = n.parent {
            let port = &mut heights[parent.0 as usize];
            if let Some(limit) = *port {
                if children[i] != 0 || frame_height(p, &n, false).is_none_or(|h| h > limit) {
                    *port = None;
                }
            }
        }
    }
    // A region or component can add children to either the row or one of its items.
    for parent in mount_parents(p) {
        heights[parent.0 as usize] = None;
        if let Some(port) = p.node(parent).parent {
            heights[port.0 as usize] = None;
        }
    }
    heights.into_iter().map(|h| h.is_some()).collect()
}

// Hosts apply nonnegative offsets from the physical origin. Open values
// are checked when the driver converts the resolved style.
pub(crate) fn reverses_scroll(p: &Plan, binding: &BindingsRow) -> bool {
    use exact_core::style_ir::FlexDirection;
    let mut reversed = false;
    // An omitted declaration in a conditional class clears the property.
    // Keep visiting the other arms after that non-string value.
    crate::code::binding_closed_values(p, binding, |v| {
        reversed |= v
            .as_str()
            .and_then(FlexDirection::from_word)
            .is_some_and(FlexDirection::reversed);
        Some(())
    });
    reversed
}

// Scroll input takes the horizontal extent of a flex row. A literal hidden Y
// keeps the published clip on both axes for either scrolling X keyword.
fn horizontal_port<const LISTS: bool>(p: &Plan, id: NodesId, all_ltr: &mut Option<bool>) -> bool {
    let n = p.node(id);
    let list = match NodeType::from_wire(n.node_type) {
        Some(NodeType::ScrollView) => false,
        Some(NodeType::List) if LISTS => true,
        _ => return false,
    };
    let unthemed = |word| crate::theme::any_token(p, word).is_none();
    for b in node_bindings(p, &n) {
        if b.is_style(StyleId::JustifyContent)
            && !b.direct_text(p).is_some_and(|word| {
                matches!(word, "flex-start" | "start" | "normal") && unthemed(word)
            })
        {
            return false;
        }
        if b.is_prop(PropId::Virtualized)
            && (!list || crate::literal_value(p, &b) != Some(exact_plan::Value::Bool(false)))
        {
            return false;
        }
    }
    let unique = |key: StyleId| {
        let mut rows = node_bindings(p, &n).filter(|b| b.is_style(key));
        let row = rows.next()?;
        rows.next().is_none().then_some(row)
    };
    let Some(binding) = unique(StyleId::OverflowX) else {
        return false;
    };
    let Some((_, arms)) = crate::code::string_choice(p, &binding) else {
        return false;
    };
    // A shared binding can escape its arm. Late slots and the route hold slot
    // have no guaranteed value when the port mounts.
    let mut scoped = true;
    crate::code::Scan::default().walk(&p.code_at(binding.expr), |step| {
        if step.op == Opcode::LoadSlot {
            let id = exact_plan::SlotsId(step.args[0] as u32);
            let slot = p.slot(id);
            scoped &= slot.owner.is_none() && !slot.late && p.route_hold_slot() != Some(id);
        } else if step.op == Opcode::LoadDerive {
            scoped = false;
        }
    });
    if !scoped
        || !scrolls_right(p, id, all_ltr)
        || !arms
            .iter()
            .all(|&(_, word)| matches!(word, "auto" | "scroll") && unthemed(word))
    {
        return false;
    }
    [
        (StyleId::Display, "flex"),
        (StyleId::FlexDirection, "row"),
        (StyleId::OverflowY, "hidden"),
    ]
    .into_iter()
    .all(|(key, word)| {
        unique(key)
            // Scroll layout replaces an implied Y axis with auto.
            .filter(|b| key != StyleId::OverflowY || b.written)
            .is_some_and(|b| b.direct_text(p) == Some(word) && unthemed(word))
    })
}

/// Resolve the two authored axes with the kernel rule and the scroll node's default.
pub(crate) fn clip_axes(p: &Plan, n: &NodesRow) -> [bool; 2] {
    use crate::vocab::{NodeType, Overflow, StyleId};
    let mut axes = [Overflow::Visible; 2];
    if NodeType::from_wire(n.node_type).is_some_and(NodeType::scrolls_by_default) {
        axes[1] = Overflow::Auto;
    }
    for b in node_bindings(p, n) {
        let y = b.is_style(StyleId::OverflowY);
        if y || b.is_style(StyleId::OverflowX) {
            if let Some(v) = b.direct_text(p).and_then(Overflow::from_name) {
                axes[usize::from(y)] = v;
            }
        }
    }
    let [x, y] = axes;
    [
        x.computed(y) != Overflow::Visible,
        y.computed(x) != Overflow::Visible,
    ]
}

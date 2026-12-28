//! A native button: its size, its face, and what a host can measure before it mounts.
use super::*;

pub(crate) const BUTTON_METRICS: bool = cfg!(any(not(exact_core_product), exact_button_metrics));

fn control_size(b: &BindingsRow) -> bool {
    b.is_style(StyleId::ControlSize)
}

/// The grouped sheet carries a switch metric for the Mac. It never
/// contributes a button operand, even in a plan with sized buttons.
pub fn implicit_control_size(b: &BindingsRow) -> bool {
    !b.written && control_size(b)
}

pub fn button_size_binding(b: &BindingsRow) -> bool {
    b.written && control_size(b)
}

pub(crate) fn written_style(b: &BindingsRow) -> Option<StyleId> {
    b.style_id().filter(|_| b.written)
}

fn caption_style(id: StyleId) -> bool {
    matches!(
        id,
        StyleId::TextAlign | StyleId::WhiteSpace | StyleId::LineClamp
    )
}

fn face_geometry(id: StyleId) -> bool {
    caption_style(id)
        || matches!(
            id,
            StyleId::PaddingTop
                | StyleId::PaddingRight
                | StyleId::PaddingBottom
                | StyleId::PaddingInlineStart
                | StyleId::PaddingInlineEnd
                | StyleId::PaddingLeft
                | StyleId::RowGap
                | StyleId::ColumnGap
                | StyleId::ControlCornerStyle
                | StyleId::BorderRadiusTopLeft
                | StyleId::BorderRadiusTopRight
                | StyleId::BorderRadiusBottomRight
                | StyleId::BorderRadiusBottomLeft
        )
}

/// Whether a binding customizes a native button's face geometry beyond UIKit's stock
/// `UIButton.Configuration` metrics (`LLP 1258.004`).
fn button_custom_face_binding(p: &Plan, b: &BindingsRow) -> bool {
    written_style(b).is_some_and(|id| match id {
        StyleId::FontSize
        | StyleId::FontWeight
        | StyleId::FontFamily
        | StyleId::FontStyle
        | StyleId::FontVariantNumeric
        | StyleId::FontVariantCaps
        | StyleId::LetterSpacing
        | StyleId::LineHeight => true,
        StyleId::FlexDirection => {
            !crate::binding_literal_value(p, b).is_some_and(|v| v.as_str() == Some("row"))
        }
        _ => face_geometry(id),
    })
}

fn measurable_style(p: &Plan, b: &BindingsRow) -> bool {
    !b.is_prop(PropId::ButtonStyle)
        || crate::binding_closed_values(p, b, |v| measured_button_style(v.as_str()?).map(|_| ()))
            .is_some()
}

/// The symbol role and platform name must both fit the generated measurement table. The host
/// measures the system's spinner itself.
pub fn button_symbol(source: &str) -> Option<(&str, &str)> {
    if source.starts_with(exact_schema::BUTTON_SPINNER) {
        return None;
    }
    let role = source.strip_prefix("symbol:")?;
    let key = exact_schema::apple_symbol_name(role);
    (!key.is_empty() && !role.chars().chain(key.chars()).any(char::is_control))
        .then_some((role, key))
}

// A component child can mount under several owners. Track caption order separately
// for each, so both pre-capture and face selection agree on trailing images.
pub(crate) fn any_button_child(
    mounts: &crate::Mounts,
    mut check: impl FnMut(usize, &NodesRow, bool) -> bool,
) -> bool {
    let p = mounts.plan;
    let mut seen_text = alloc::vec![false; p.nodes.len()];
    p.nodes.iter().enumerate().any(|(idx, child)| {
        let text = child.node_type == NodeType::Text as u8;
        if !text && child.node_type != NodeType::Image as u8 {
            return false;
        }
        let mut visit = |owner: NodesId| {
            let i = owner.0 as usize;
            seen_text[i] |= text;
            check(i, &child, !text && seen_text[i])
        };
        if let Some(parent) = enclosing_row(p, &child) {
            return visit(parent);
        }
        let id = NodesId(idx as u32);
        mounts
            .ancestors(&child)
            .into_iter()
            .any(|owner| owner != id && visit(owner))
    })
}

/// Whether a native button needs a face row, including overrides on its caption
/// and image placement implied by child order (LLP 1069.011.001).
pub fn needs_button_face(p: &Plan, active_style: impl Fn(&BindingsRow) -> bool) -> bool {
    let mut buttons = alloc::vec![false; p.nodes.len()];
    for (i, node) in p.nodes.iter().enumerate() {
        if button(p, &node) {
            buttons[i] = true;
            if node_bindings(p, &node).any(|b| {
                b.is_prop(PropId::Destructive)
                    || b.is_prop(PropId::ButtonStyle) && active_style(&b)
                    || written_style(&b).is_some_and(|id| {
                        face_geometry(id)
                            || matches!(
                                id,
                                StyleId::ControlSize | StyleId::FlexDirection | StyleId::GlassTint
                            )
                    })
            }) {
                return true;
            }
        }
    }
    if !buttons.contains(&true) {
        return false;
    }
    let mut cache = Default::default();
    any_button_child(
        &crate::Mounts::new(p, &mut cache),
        |owner, child, trailing| {
            buttons[owner]
                && (trailing
                    || child.node_type == NodeType::Text as u8
                        && node_bindings(p, child)
                            .any(|b| written_style(&b).is_some_and(caption_style)))
        },
    )
}

/// Whether the title of a native button can shrink to its box.
pub fn shrinking_titles(p: &Plan) -> bool {
    use exact_core::style_ir::{literal, StylePropId, StyleValue};
    let full_size = |v: exact_plan::Value| {
        let fit = literal::value(StylePropId::TEXT_FIT, literal::Literal::Str(v.as_str()?));
        (fit == Some(StyleValue::Factor(100_f32.to_bits()))).then_some(())
    };
    let shrinks = |node: &NodesRow| {
        node_bindings(p, node).any(|b| {
            b.is_style(StyleId::Fit) && crate::binding_closed_values(p, &b, full_size).is_none()
        })
    };
    let buttons: Vec<_> = p.nodes.iter().map(|node| button(p, &node)).collect();
    let own = |(node, native): (NodesRow, &bool)| *native && shrinks(&node);
    p.nodes.iter().zip(&buttons).any(own)
        || buttons.contains(&true)
            && any_button_child(
                &crate::Mounts::new(p, &mut Default::default()),
                |owner, child, _| buttons[owner] && shrinks(child),
            )
}

/// Whether each title of this native button, or of the one around this text, is one line that
/// UIKit and AppKit can shrink. Neither shrinks a title over a subtitle.
#[cfg(exact_text_fit)]
pub(crate) fn shrinks_title(p: &Plan, id: NodesId) -> bool {
    let target = p.node(id);
    let owner = if button(p, &target) {
        id
    } else {
        match enclosing(p, id) {
            Some(at) if button(p, &p.node(at)) => at,
            _ => return false,
        }
    };
    // `None` where the node leaves the lines to the button.
    let one_line = |node: &NodesRow| {
        let spaces = node_bindings(p, node).filter(|b| b.is_style(StyleId::WhiteSpace));
        spaces.last().map(|b| {
            crate::style_selection::unthemed_literal(p, &b)
                .is_some_and(|v| v.as_str() == Some("nowrap"))
        })
    };
    let node = p.node(owner);
    let own = one_line(&node);
    let stacks = node_bindings(p, &node).any(|b| {
        written_style(&b) == Some(StyleId::FlexDirection) && b.direct_text(p) != Some("row")
    });
    // Two captions can appear together unless they take different arms of the same choice.
    let arms = |arm| core::iter::successors(arm, |&a| p.region(p.arm(a).region).arm);
    let alternatives =
        |a, b| arms(a).any(|x| arms(b).any(|y| x != y && p.arm(x).region == p.arm(y).region));
    let mut titles = Vec::new();
    let mut cache = Default::default();
    let refused = any_button_child(&crate::Mounts::new(p, &mut cache), |at, child, _| {
        if at != owner.0 as usize || child.node_type != NodeType::Text as u8 {
            return false;
        }
        // Only the first nonblank caption styles a joined title. A limit on that
        // caption stops applying when it goes blank. A button's own limit passes
        // to the next caption, so check every caption that could come first.
        let target_caption = id != owner && *child == target;
        if (stacks || target_caption)
            && titles.iter().any(|&(arm, _)| !alternatives(arm, child.arm))
        {
            return true;
        }
        let first = !titles.iter().any(|&(arm, nonblank)| {
            nonblank && (arm.is_none() || arms(child.arm).any(|a| Some(a) == arm))
        });
        let nonblank = literal_text(p, child, PropId::Text).is_some_and(|s| !s.trim().is_empty());
        titles.push((child.arm, nonblank));
        (target_caption || id == owner && first) && one_line(child).or(own) != Some(true)
    });
    !titles.is_empty() && !refused
}

/// Which native buttons qualify for pre-captured `ButtonMetrics` (LLP 1258.004).
pub fn button_metrics_eligible_nodes(p: &Plan) -> Vec<bool> {
    crate::Mounts::new(p, &mut Default::default()).button_metrics_eligible_nodes(true)
}

/// A button with a size and style known in advance and no custom face.
fn sized_face(p: &Plan, node: &NodesRow) -> bool {
    let mut sized = false;
    button(p, node)
        && node_bindings(p, node).all(|b| {
            if button_size_binding(&b) {
                sized = true;
                return button_sizes(p, &b, |_| {});
            }
            !button_custom_face_binding(p, &b) && measurable_style(p, &b)
        })
        && sized
}

/// A title or symbol known in advance. `titles` includes the titles a caption names for its button.
fn known_face_child(p: &Plan, child: &NodesRow, titles: bool) -> bool {
    let text = child.node_type == NodeType::Text as u8;
    node_bindings(p, child).all(|b| {
        if text && b.is_prop(PropId::TextReservation) {
            // A blank first title keeps the button on the shared measurement.
            let literal = b.direct_text(p);
            return !titles || literal.is_some_and(|titles| !titles.starts_with('\n'));
        }
        if text && b.is_prop(PropId::Text) {
            return crate::closed_string_words(p, &b, |_| {});
        }
        if !text && b.is_prop(PropId::ImageSource) {
            return crate::binding_closed_values(p, &b, |v| button_symbol(v.as_str()?).map(|_| ()))
                .is_some();
        }
        !button_custom_face_binding(p, &b)
    })
}

impl crate::Mounts<'_> {
    /// Without `titles`, a button counts as if it named no other titles.
    pub fn button_metrics_eligible_nodes(&self, titles: bool) -> Vec<bool> {
        let p = self.plan;
        let mut eligible: Vec<_> = p.nodes.iter().map(|node| sized_face(p, &node)).collect();
        if eligible.contains(&true) {
            any_button_child(self, |owner, child, trailing| {
                if eligible[owner] {
                    eligible[owner] = !trailing && known_face_child(p, child, titles);
                }
                false
            });
        }
        eligible
    }
}

pub fn needs_button_metrics(p: &Plan) -> bool {
    button_metrics_eligible_nodes(p).into_iter().any(|ok| ok)
}

/// The layout operand of a directly authored button size.
pub fn button_size(p: &Plan, b: &BindingsRow) -> Option<u32> {
    button_size_word(p, b.direct_text(p)?)
}

/// Visit each known size. An open binding or an unsupported size fails admission.
pub fn button_sizes(p: &Plan, b: &BindingsRow, mut visit: impl FnMut(u32)) -> bool {
    crate::binding_closed_values(p, b, |value| {
        button_size_word(p, value.as_str()?).map(&mut visit)
    })
    .is_some()
}

fn button_size_word(p: &Plan, raw: &str) -> Option<u32> {
    use exact_core::style_ir::{
        literal::{value_in, Literal},
        StylePropId, StyleValue,
    };
    if crate::theme::any_token(p, raw).is_some() {
        return None;
    }
    match value_in(StylePropId::CONTROL_SIZE, Literal::Str(raw), None)? {
        StyleValue::Keyword(size) => Some(size.into()),
        _ => None,
    }
}

pub fn measured_button_style(word: &str) -> Option<u32> {
    let index = exact_schema::BUTTON_STYLES
        .iter()
        .position(|&s| s == word)?;
    exact_core::layout_seam::measured_button_ordinal(index as u32 + 1)
}

pub(crate) fn control_sizing<const SELECT: u32>(p: &Plan, n: &NodesRow, b: &BindingsRow) -> bool {
    if !b.written {
        return SELECT & crate::LISTS != 0
            && form_control(p, n) == Some(LayoutKind::Switch)
            && b.direct_text(p) == Some("-exact-grouped-switch-size");
    }
    SELECT & crate::PROPERTY_WORDS != 0
        && (button(p, n)
            || form_control(p, n) == Some(LayoutKind::Select)
            || n.node_type == NodeType::TextInput as u8 && !color_input(p, n))
        && button_sizes(p, b, |_| {})
        && node_bindings(p, n).all(|style| measurable_style(p, &style))
}

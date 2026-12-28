//! The elements inside a paragraph, and the paragraphs that a native text view can show.
use crate::sites::{node_bindings, press_handler, styles, BindingKey};
use crate::vocab::{NodeType, PropId, StyleId};
use alloc::vec::Vec;
use exact_plan::{BindingKind, BindingsRow, NodesId, NodesRow, Plan};

/// Whether the test holds for a node inside a paragraph.
fn any_in_text(p: &Plan, test: impl Fn(&NodesRow) -> bool) -> bool {
    let mut cache = Default::default();
    let mounts: crate::Mounts<'_> = crate::Mounts::new(p, &mut cache);
    (p.nodes.iter()).any(|node| test(&node) && in_text(&mounts, &node))
}

pub(super) fn in_text<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
    node: &NodesRow,
) -> bool {
    within(mounts, node, NodeType::Text)
}

/// Whether an element is inside a button or a link.
#[cfg(any(not(exact_core_product), target_os = "linux"))]
pub(super) fn in_button<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
    node: &NodesRow,
) -> bool {
    within(mounts, node, NodeType::Pressable)
}

fn within<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
    node: &NodesRow,
    kind: NodeType,
) -> bool {
    let ancestors = mounts.ancestors_until(node.parent, node.arm, None, |_, _, _| false);
    (ancestors.iter()).any(|&id| mounts.plan.node(id).node_type == kind as u8)
}

/// Whether the test holds for an element inside a paragraph.
pub fn any_run(p: &Plan, test: impl Fn(&NodesRow) -> bool) -> bool {
    any_in_text(p, |node| {
        node.node_type == NodeType::Text as u8 && test(node)
    })
}

/// Whether every element inside this paragraph is text whose size can follow the paragraph's.
#[cfg(exact_text_fit)]
pub(super) fn sized_runs<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
    id: NodesId,
) -> bool {
    let p = mounts.plan;
    (p.nodes.iter()).all(|node| {
        let plain = node.node_type == NodeType::Text as u8
            && !node_bindings(p, &node).any(|b| b.is_prop(PropId::Markup));
        let above = || mounts.ancestors_until(node.parent, node.arm, None, |_, _, _| false);
        plain || !above().contains(&id)
    })
}

/// Whether an element inside a paragraph has such a binding.
pub fn run_binds(p: &Plan, test: impl Fn(&BindingsRow) -> bool) -> bool {
    any_run(p, |node| node_bindings(p, node).any(|b| test(&b)))
}

/// Whether an image stands among the runs of a paragraph.
pub fn symbol_runs(p: &Plan) -> bool {
    let images = |node: &NodesRow| node.node_type == NodeType::Image as u8;
    any_in_text(p, images)
}

/// The indices of the images among the runs of a paragraph, also of those that an inner component
/// puts there.
pub fn run_images(p: &Plan) -> Vec<usize> {
    let images = |(_, node): &(usize, NodesRow)| node.node_type == NodeType::Image as u8;
    let mut images = p.nodes.iter().enumerate().filter(images).peekable();
    if images.peek().is_none() {
        return Vec::new();
    }
    let mut cache = Default::default();
    let mounts: crate::Mounts<'_> = crate::Mounts::new(p, &mut cache);
    let inside = images.filter(|(_, node)| in_text(&mounts, node));
    inside.map(|(i, _)| i).collect()
}

/// Whether a native paragraph can place this image in a line of text. The paragraph measures the
/// room for it before the image has a view, so its size has to be written in pixels.
pub(super) fn run_symbol(p: &Plan, n: &NodesRow) -> bool {
    use PropId::{
        AccessibilityElementsHidden, AccessibilityLabel, AccessibilityRole, ImageSource, TestId,
    };
    use StyleId::*;
    let pixels = |b: &BindingsRow| {
        let value = crate::computed::literal_value(p, b);
        let length = value.as_ref().and_then(|v| {
            let text = || v.as_str()?.strip_suffix("px")?.parse().ok();
            v.as_number().or_else(text)
        });
        length.is_some_and(|length| length > 0.)
    };
    let known = |b: BindingsRow| match b.style_id() {
        None => {
            b.is_prop(ImageSource)
                && (b.direct_text(p)).is_some_and(|source| source.starts_with("symbol:"))
                || b.is_prop(AccessibilityLabel)
                || b.is_prop(AccessibilityRole)
                || b.is_prop(AccessibilityElementsHidden)
                || b.is_prop(TestId)
        }
        Some(Width | Height) => pixels(&b),
        Some(TextColor | TintColor | SymbolRendering | SymbolPalette | Opacity) => true,
        _ => false,
    };
    let sized = |side| node_bindings(p, n).any(|b| b.is_style(side));
    n.handlers.is_empty() && sized(Width) && sized(Height) && node_bindings(p, n).all(known)
}

/// Whether an element inside a paragraph has padding or a border beside its text, or a paragraph
/// holds an image.
pub fn pads_runs(p: &Plan) -> bool {
    let padded = run_binds(p, |b| {
        b.kind == BindingKind::Style
            && crate::support::binding(b.kind, b.id)
                .and_then(|rule| rule.style())
                .and_then(|style| style.padding_side().or(style.border_width_side()))
                .is_some_and(|side| side % 2 == 1)
    });
    padded || symbol_runs(p)
}

/// Whether an element inside a paragraph has a background or a border.
pub fn inline_pills(p: &Plan) -> bool {
    use StyleId::*;
    run_binds(p, |b| {
        matches!(
            b.style_id(),
            Some(
                BackgroundColor
                    | BorderWidthTop
                    | BorderWidthRight
                    | BorderWidthBottom
                    | BorderWidthLeft
            )
        )
    })
}

/// The text view must own a single paragraph and be the one drawing its lines. Android's canvas
/// selects in the lines of either renderer.
pub(super) fn native_paragraph<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
    id: NodesId,
    host: crate::AdmissionHost,
    glyph_sites: &mut Option<alloc::collections::BTreeSet<u32>>,
) -> bool {
    use NodeType::{Control, Pressable, Text, TextInput};
    let p = mounts.plan;
    let promoted = glyph_sites.get_or_insert_with(|| {
        p.nodes
            .iter()
            .enumerate()
            .filter(|(_, n)| crate::tier2::promotions(p, n).next().is_some())
            .map(|(i, _)| i as u32)
            .collect()
    });
    let canvas = host == crate::AdmissionHost::AndroidCanvas;
    for at in mounts.ancestors_until(Some(id), None, None, |_, _, _| false) {
        let node = p.node(at);
        // UIKit can wrap a long token in the frame the inline solver measured.
        let native_wrap = host == crate::AdmissionHost::UIKit
            && at == id
            && crate::tier2::promotions(p, &node).all(|(style, _)| style == StyleId::OverflowWrap);
        if (!canvas && promoted.contains(&at.0) && !native_wrap)
            || (at != id
                && matches!(
                    NodeType::from_wire(node.node_type),
                    Some(Control | Pressable | Text | TextInput)
                ))
        {
            return false;
        }
        if !canvas
            && !promoted.is_empty()
            && styles(p, &node).any(|(id, b)| {
                matches!(id, StyleId::OverflowWrap | StyleId::TextAlign)
                    && b.direct_text(p).is_none()
            })
        {
            return false;
        }
    }
    true
}

/// The paragraphs with nested text that a native reader cannot show and copy as one text. An
/// element with text beside its runs is one of them. Once a plan needs the glyph renderer, it draws
/// every paragraph with runs.
pub(super) fn split_paragraphs<const SELECT: u32>(
    mounts: &crate::Mounts<'_, SELECT>,
) -> alloc::collections::BTreeSet<NodesId> {
    let p = mounts.plan;
    let nodes = || p.nodes.iter().enumerate();
    if nodes().any(|(_, n)| crate::tier2::promotions(p, &n).next().is_some()) {
        return nodes().map(|(i, _)| NodesId(i as u32)).collect();
    }
    let text = |id| p.node(id).node_type == NodeType::Text as u8;
    let mut split = alloc::collections::BTreeSet::new();
    for (_, n) in nodes() {
        let above: Vec<_> = mounts
            .ancestors_until(n.parent, n.arm, Some(&text), |id, _, _| !text(id))
            .into_iter()
            .collect();
        let beside = |&id: &NodesId| text(id) && !crate::reads_runs(p, id);
        if !reader_run(p, &n) || above.iter().any(beside) {
            split.extend(above);
        }
    }
    split
}

/// AppKit's reader knows the text, language, speech, font, colour, press, hover and horizontal padding of a
/// run, and shows the run's background and border behind its text. It cannot hide a run.
fn reader_run(p: &Plan, n: &NodesRow) -> bool {
    if n.node_type == NodeType::Image as u8 {
        return run_symbol(p, n);
    }
    use PropId::{
        AccessibilityRole, AccessibilitySpeakAs, FontShorthand, Href, Lang, SemanticTag, TestId,
        Text,
    };
    use StyleId::*;
    let mut events = n.handlers.iter().map(|h| p.handler(h).event);
    n.node_type == NodeType::Text as u8
        && events.all(|event| {
            matches!(
                event,
                exact_plan::EventKind::Press | exact_plan::EventKind::Hover
            )
        })
        && node_bindings(p, n).all(|b| match b.style_id() {
            None => {
                b.is_prop(Text)
                    || b.is_prop(Href)
                    || b.is_prop(TestId)
                    || b.is_prop(FontShorthand)
                    || b.is_prop(Lang)
                    || b.is_prop(AccessibilitySpeakAs)
                    || b.is_prop(AccessibilityRole)
                        && (!b.written
                            || press_handler(p, n)
                                && matches!(b.direct_text(p), Some("button" | "link")))
                    || b.is_prop(SemanticTag) && matches!(b.direct_text(p), Some("strong" | "em"))
            }
            Some(UserSelect) => crate::selection_binding(p, &b),
            Some(
                FontSize
                | FontWeight
                | FontStyle
                | FontFamily
                | FontVariantNumeric
                | FontVariantCaps
                | LetterSpacing
                | TextColor
                | TextDecorationLine
                | TextDecorationColor
                | TextTransform
                | WhiteSpace
                | PaddingTop
                | PaddingRight
                | PaddingBottom
                | PaddingLeft
                | PaddingInlineStart
                | PaddingInlineEnd
                | BackgroundColor
                | BorderWidthTop
                | BorderWidthRight
                | BorderWidthBottom
                | BorderWidthLeft
                | BorderStyleTop
                | BorderStyleRight
                | BorderStyleBottom
                | BorderStyleLeft
                | BorderColorTop
                | BorderColorRight
                | BorderColorBottom
                | BorderColorLeft
                | BorderRadiusTopLeft
                | BorderRadiusTopRight
                | BorderRadiusBottomRight
                | BorderRadiusBottomLeft,
            ) => true,
            _ => false,
        })
}

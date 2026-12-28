//! The titles, symbols and badge that a native button or a tab can show.

use super::*;

fn symbol_source(source: &Expr) -> bool {
    match source {
        Expr::Template(parts, _) => {
            matches!(parts.first(), Some(contract_syntax::TemplatePart::Text(text)) if text.starts_with("symbol:"))
        }
        _ => literals(source)
            .is_some_and(|sources| sources.iter().all(|source| source.starts_with("symbol:"))),
    }
}

/// A tab's badge (LLP 1075.003 §9.9): a box, not a text, an image or a
/// control, whose only child is one `text` with nothing inside it. It stands
/// beside the tab's face: UIKit's tab bar item shows its text as the item's
/// badge, and the web paints the box on the tab.
pub(crate) fn is_badge(node: &contract_syntax::Node) -> bool {
    use contract_syntax::Node;
    let Node::Element { tag, children, .. } = node else {
        return false;
    };
    !matches!(
        tag.as_str(),
        "text" | "image" | "button" | "link" | "input" | "select" | "textarea"
    ) && matches!(children.as_slice(), [Node::Element { tag, children, .. }] if tag == "text" && children.is_empty())
}

/// `nodes` with the taken arm of each settled `if` in its place, or `None` when none is settled.
/// The other arm never shows, so it has no say in what the button is.
pub(crate) fn shown(nodes: &[contract_syntax::Node]) -> Option<Vec<contract_syntax::Node>> {
    use contract_syntax::{inline::settled, Node};
    fn take(nodes: &mut Vec<Node>) {
        for mut node in std::mem::take(nodes) {
            node.scoped_child_lists_mut()
                .for_each(|(list, _)| take(list));
            match node {
                Node::When {
                    cond,
                    then,
                    otherwise,
                    ..
                } if settled(&cond).is_some() => nodes.extend(match settled(&cond) {
                    Some(true) => then,
                    _ => otherwise,
                }),
                node => nodes.push(node),
            }
        }
    }
    let constant = |node: &Node| matches!(node, Node::When { cond, .. } if settled(cond).is_some());
    Node::walk(nodes).any(constant).then(|| {
        let mut nodes = nodes.to_vec();
        take(&mut nodes);
        nodes
    })
}

/// The most badges any arm of `nodes` shows.
pub(super) fn badges(nodes: &[contract_syntax::Node]) -> usize {
    use contract_syntax::Node;
    nodes
        .iter()
        .map(|node| match node {
            node if is_badge(node) => 1,
            Node::Element { .. } => 0,
            node => node.child_lists().map(badges).max().unwrap_or(0),
        })
        .sum()
}

/// Whether a child of a button is a symbol that stands beside every title.
fn fixed_symbol(node: &contract_syntax::Node) -> bool {
    matches!(node, contract_syntax::Node::Element { tag, positional, .. }
        if tag == "image" && matches!(positional[..], [Expr::Str(..)]))
}

/// The edit that lets a button with these `faces` take `-exact-sizing-titles`, or `None` when it
/// can: it shows one `text`, itself or in an `if`, and at most one symbol, the same for each title.
pub(super) fn sizing_titles_edit(
    children: &[contract_syntax::Node],
    faces: &[(u8, u8)],
) -> Option<&'static str> {
    use contract_syntax::Node;
    let captions = || children.iter().filter(|child| !fixed_symbol(child));
    if faces.iter().all(|face| face.0 == 1) && captions().all(crate::buttons::plain_caption) {
        return None;
    }
    let holds = |wanted: fn(&Node) -> bool| {
        captions().any(|child| Node::walk(std::slice::from_ref(child)).any(wanted))
    };
    Some(
        if holds(|node| matches!(node, Node::Element { tag, .. } if tag == "image")) {
            "`-exact-sizing-titles` needs one symbol that stays the same for every title: write one `image`, outside every `if` and `match`, with one literal source"
        } else if holds(|node| matches!(node, Node::Match { .. } | Node::MatchArms { .. })) {
            "`-exact-sizing-titles` needs the `match` inside the title: write one `text` that takes its value, such as `text (match name { case some(n) => n, case none => \"Show\" })`"
        } else if holds(|node| matches!(node, Node::Let { .. })) {
            "`-exact-sizing-titles` needs the `let` outside the button: write it before the `button`, and one `text` in the button that takes its value"
        } else {
            "`-exact-sizing-titles` needs one title: write one `text` that is never empty, itself or in an `if`, and beside it nothing but a symbol"
        },
    )
}

/// Whether a native button draws the style `a` of the `text` or `image` in its face.
fn takes(tag: &str, a: &contract_syntax::Attr) -> bool {
    use StyleId::*;
    let Some(crate::tags::AttrTarget::Styles(rows)) = crate::tags::attr(&a.name) else {
        return false;
    };
    rows.iter().all(|row| match tag {
        "text" => matches!(
            row,
            FontSize | FontWeight | TextColor | WhiteSpace | LineClamp | Fit | TextAlign
        ),
        _ => matches!(
            row,
            TintColor
                | FontSize
                | FontWeight
                | SymbolRendering
                | SymbolEffect
                | SymbolPalette
                | SymbolVariant
        ),
    })
}

/// Every face a native button's children can show, as (texts, images),
/// saturated above two texts/one image; refusing what a face cannot hold (LLP 1069.011.001 D3, D12): repeated/arbitrary children and non-face
/// rows, after each child's class merge. A tab that names its panel
/// (`badge`) may also hold a badge, which is no part of its face.
pub(crate) fn face_counts(
    lower: &Lowerer<'_>,
    nodes: &[contract_syntax::Node],
    badge: bool,
) -> Result<Vec<(u8, u8)>, LowerError> {
    use contract_syntax::Node;
    let mut faces = vec![(0u8, 0u8)];
    let add = |faces: Vec<(u8, u8)>, more: Vec<(u8, u8)>| {
        let mut out: Vec<(u8, u8)> = Vec::new();
        for f in &faces {
            for m in &more {
                let sum = ((f.0 + m.0).min(3), (f.1 + m.1).min(2));
                if !out.contains(&sum) {
                    out.push(sum);
                }
            }
        }
        out
    };
    for node in nodes {
        let here: Vec<(u8, u8)> = match node {
            node if badge && is_badge(node) => vec![(0, 0)],
            Node::Element {
                tag,
                positional,
                attrs,
                children,
                span,
                ..
            } => {
                if !matches!(tag.as_str(), "text" | "image") {
                    return err(
                        "lower-button-style-attr",
                        format!("a native button shows `text`s and one `image`, not a `{tag}`; write a custom `button` for other children"),
                        *span,
                    );
                }
                let omitted = lower.without_inherited(attrs);
                let attrs = omitted.as_deref().unwrap_or(attrs);
                let class = lower
                    .class_rows(attrs)?
                    .map(|(_, rows)| rows)
                    .unwrap_or_default();
                for a in class.iter().chain(attrs) {
                    if matches!(a.name.as_str(), "class" | "testId") {
                        continue;
                    }
                    let bad_clamp = tag == "text"
                        && matches!(a.name.as_str(), "line-clamp" | "numberOfLines")
                        && !button_line_clamp_ok(&a.value);
                    if !takes(tag, a) || bad_clamp {
                        // LLP 1116.018: each edit keeps what the attribute was for.
                        let message = match (tag.as_str(), a.name.as_str()) {
                            ("text", "-exact-content-transition") => "Put `-exact-content-transition` on a separate text beside the button.".to_string(),
                            ("text", "line-clamp" | "numberOfLines") => "a native button supports `line-clamp` of 1 (single-line truncation), not multi-line clamping; write a custom `button` for multi-line clamping".to_string(),
                            ("image", "width" | "height") if !positional.first().is_some_and(symbol_source) => format!("a raster face needs `button appearance=\"none\"`; put `{}` on its image there to size the picture's box", a.name),
                            ("image", "width" | "height") => format!("write `font-size=…` for the symbol's size in a native button, not `{}`: there a symbol's `font-size` is its point size and `width` would size a box; a box of that size is a custom `button`", a.name),
                            (_, name) if name == "role" || name.starts_with("aria-") => format!("put the `{name}` on a node beside the button: a button's content is presentational (WAI-ARIA 1.2, a button's children are presentational), so it is not announced inside it; name the button with `aria-label` if its words differ"),
                            ("image", "color") if positional.first().is_some_and(symbol_source) => "a native button's symbol is coloured with `-exact-tint-color`, not `color`; a floating round control is `buttonStyle=\"glass\"` (or `\"prominent-glass\"`), still the platform's button".to_string(),
                            _ => format!("a native button's `{tag}` takes no `{}`; write a custom `button` for other face rows", a.name),
                        };
                        return err("lower-button-style-attr", message, a.span);
                    }
                }
                if !children.is_empty() {
                    return err(
                        "lower-button-style-attr",
                        format!("a native button's `{tag}` has no children; write a custom `button` for inner layout"),
                        *span,
                    );
                }
                match tag.as_str() {
                    // A blank title shows nothing: it is no title.
                    "text" => {
                        match positional.first() {
                            Some(e) if always_empty(e) => return err(
                                "lower-button-content",
                                "a native button's `text` is its title: this one is always empty",
                                *span,
                            ),
                            Some(e) if may_be_empty(e) => vec![(1, 0), (0, 0)],
                            Some(_) => vec![(1, 0)],
                            None => {
                                return err(
                                    "lower-button-content",
                                    "a native button's `text` is its title: give it one",
                                    *span,
                                )
                            }
                        }
                    }
                    "image" => {
                        // A role from the table or an SF Symbol's name
                        // (LLP 1035.004.000), a choice between them, or a
                        // source computed at runtime that starts `symbol:`.
                        // An icon token too, by name or its form (LLP 1121 D10).
                        let symbol = |s: &str| {
                            s.strip_prefix("symbol:").is_some_and(|r| {
                                r.strip_prefix("sf/").map_or_else(
                                    || {
                                        exact_kernel_style::generated::symbol_role(r).is_some()
                                            || r.starts_with("icon|")
                                            || crate::icons::named(&lower.cx, r).is_some()
                                    },
                                    |name| !name.is_empty(),
                                )
                            })
                        };
                        if !positional.first().is_some_and(symbol_source) {
                            return err(
                                "lower-button-content",
                                "a native button needs an image with a provable `symbol:` prefix: raster faces are not painted by every graphical host; write `button appearance=\"none\"` for a raster face",
                                *span,
                            );
                        }
                        let ok = match positional.first() {
                            Some(Expr::Template(_, _)) => true,
                            Some(e) => {
                                literals(e).is_some_and(|srcs| srcs.iter().all(|s| symbol(s)))
                            }
                            None => false,
                        };
                        if !ok {
                            return err(
                                "lower-button-content",
                                "a native button's `symbol:` image needs a symbol role, an icon token or a nonempty SF Symbol name",
                                *span,
                            );
                        }
                        vec![(0, 1)]
                    }
                    _ => unreachable!("checked above"),
                }
            }
            Node::When { .. } | Node::Match { .. } | Node::MatchArms { .. } => {
                let mut out = Vec::new();
                for arm in node.child_lists() {
                    for face in face_counts(lower, arm, badge)? {
                        if !out.contains(&face) {
                            out.push(face);
                        }
                    }
                }
                out
            }
            Node::Let { body, .. } => face_counts(lower, body, badge)?,
            // Only captions receive these defaults. A symbol takes its own tint and size.
            Node::WithStyle { attrs, body, span } => {
                let omitted = lower.without_inherited(attrs);
                let attrs = omitted.as_deref().unwrap_or(attrs);
                if let Some(a) = attrs.iter().find(|a| !takes("text", a)) {
                    return err(
                        "lower-button-style-attr",
                        format!("a native button's `text` takes no `{}`; write a custom `button` for other face rows", a.name),
                        a.span,
                    );
                }
                let faces = face_counts(lower, body, badge)?;
                if faces.contains(&(0, 1)) {
                    return err(
                        "lower-button-style-attr",
                        "a native button's `with style` needs a caption. For a symbol alone, put `-exact-tint-color` or `font-size` on the `image`",
                        *span,
                    );
                }
                faces
            }
            Node::Each { span, .. } => {
                return err(
                    "lower-button-style-attr",
                    if node.is_keyed_use() {
                        "A native button cannot contain a call with `key=`. Use `button appearance=\"none\"` for a custom face."
                    } else {
                        "A native button cannot contain a `for` loop. Use `button appearance=\"none\"` for repeated children."
                    },
                    *span,
                )
            }
            _ => vec![(0, 0)],
        };
        faces = add(faces, here);
    }
    Ok(faces)
}

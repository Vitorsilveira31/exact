//! Warn when UIKit will fall back to the authored layout (LLP 1245.000).
//! The difference can be hard to see on a flat display.

use crate::AnalyzeError;
use contract_syntax::{Expr, File, Node, Span};

const ID: &str = "analyze-arranged-panes";

/// The app's own layout, which the author can choose.
const OWN: &str = "css";

/// Check literal layouts and the direct children that can be identified statically.
pub fn check_arranged_panes(
    file: &File,
    layouts: &[&str],
    native_layout: impl Fn(&str) -> bool,
    is_box: impl Fn(&str) -> bool,
) -> Vec<AnalyzeError> {
    let mut out = Vec::new();
    let views = file.components.iter().flat_map(|c| Node::walk(&c.view));
    for node in views {
        let Node::Element {
            attrs,
            children,
            span,
            ..
        } = node
        else {
            continue;
        };
        let value = |name: &str| attrs.iter().find(|a| a.name == name).map(|a| &a.value);
        if !matches!(value("hatch"), Some(Expr::Str(word, _)) if word == "arranged-panes") {
            continue;
        }
        let mut words = Vec::new();
        if let Some(layout) = value("data-pane-layout") {
            literals(layout, &mut words);
        }
        for &(word, span) in &words {
            if word == OWN || native_layout(word) {
                continue;
            }
            let known = layouts.iter().copied().chain([OWN]);
            let remedy = match contract_syntax::suggestion(word, known) {
                _ if word.starts_with("overlay ") => "Use `overlay horizontal`, `overlay vertical`, or give the portrait and landscape edges as in `overlay bottom trailing`. Each edge can be `top`, `bottom`, `leading` or `trailing`.".to_owned(),
                _ if word.starts_with("automatic ") => "Give the second pane a minimum, preferred and maximum percentage in order from 0% to 100% for width, then height, as in `automatic 25% 33% 45% / 20% 40% 50%`.".to_owned(),
                Some(near) => format!("Did you mean `{near}`?"),
                None => format!(
                    "Use one of {}, or `{OWN}` for the app's own layout.",
                    layouts.join(", ")
                ),
            };
            out.push(finding(
                span,
                format!("`data-pane-layout=\"{word}\"` is not a layout of `arranged-panes`, so iOS shows the app's own layout instead of the system's panes. {remedy}"),
            ));
        }
        if matches!(words.as_slice(), [(OWN, _)])
            && matches!(value("data-pane-layout"), Some(Expr::Str(..)))
        {
            continue;
        }
        let mut other = Vec::new();
        let count = panes(children, file, None, 0, Some(0), &mut other);
        // Panes of a condition can belong to the app's own layout.
        let own = words.iter().any(|&(word, _)| word == OWN);
        let fitted = words
            .iter()
            .any(|&(word, _)| matches!(word, "vertical-fit" | "split fit"));
        for pane in other.iter().filter(|pane| !(own && pane.conditional)) {
            let tag = &pane.tag;
            // A variable child count leaves the index unknown. Only warn about
            // a fixed secondary pane when its position is certain.
            let reason = if fitted && pane.index == Some(1) {
                "A fitted layout measures the second pane from its scroll content. Put it in a `scroll`".to_owned()
            } else if !is_box(tag) {
                format!(
                    "`arranged-panes` cannot use `{tag}` directly. Put it in a box or a `scroll`"
                )
            } else {
                continue;
            };
            out.push(finding(
                pane.span,
                format!(
                    "{reason}, or choose the app's own layout with `data-pane-layout=\"{OWN}\"`."
                ),
            ));
        }
        if let Some((least, most)) = count.filter(|&(least, most)| least > 2 || most < 2) {
            let has = if least == most {
                least.to_string()
            } else {
                format!("{least} to {most}")
            };
            out.push(finding(
                *span,
                format!("`arranged-panes` takes two children, and this box has {has}, so iOS shows the app's own layout instead of the system's panes. Give it two, or choose the app's own layout with `data-pane-layout=\"{OWN}\"`."),
            ));
        }
    }
    out.sort_by_key(|e| (e.span.source_id, e.span.line, e.span.col));
    out.dedup();
    out
}

fn finding(span: Span, message: String) -> AnalyzeError {
    AnalyzeError {
        id: ID,
        message,
        span,
        related: Vec::new(),
    }
}

fn literals<'a>(value: &'a Expr, out: &mut Vec<(&'a str, Span)>) {
    match value {
        Expr::Str(text, span) => out.push((text, *span)),
        Expr::Ternary(_, a, b, _) => {
            literals(a, out);
            literals(b, out);
        }
        Expr::Match { some, none, .. } => {
            literals(some, out);
            literals(none, out);
        }
        Expr::EnumMatch { arms, .. } => arms.iter().for_each(|arm| literals(&arm.body, out)),
        // A value that only the running app knows can be the app's own layout.
        other => out.push((OWN, other.span())),
    }
}

struct NonScroll {
    tag: String,
    span: Span,
    conditional: bool,
    index: Option<usize>,
}

/// Return the range of possible child counts and record non-scroll children in
/// `other`, each with whether a condition decides on it. A component substitutes
/// `fill` where its view renders `children`.
fn panes(
    nodes: &[Node],
    file: &File,
    fill: Option<&[Node]>,
    depth: u8,
    start: Option<usize>,
    other: &mut Vec<NonScroll>,
) -> Option<(usize, usize)> {
    let mut total = Some((0, 0));
    for node in nodes {
        let index = start
            .zip(total)
            .and_then(|(start, (least, most))| (least == most).then_some(start + least));
        let mut either = |arms: &[&[Node]]| {
            let from = other.len();
            let counts: Vec<_> = arms
                .iter()
                .map(|arm| panes(arm, file, fill, depth, index, other))
                .collect();
            if arms.len() > 1 {
                other[from..]
                    .iter_mut()
                    .for_each(|pane| pane.conditional = true);
            }
            let counts: Vec<_> = counts.into_iter().collect::<Option<_>>()?;
            let least = counts.iter().map(|&(least, _)| least).min()?;
            Some((least, counts.iter().map(|&(_, most)| most).max()?))
        };
        let count = match node {
            Node::Element { tag, span, .. } => {
                if tag != "scroll" {
                    other.push(NonScroll {
                        tag: tag.clone(),
                        span: *span,
                        conditional: false,
                        index,
                    });
                }
                Some((1, 1))
            }
            Node::Use { name, children, .. } => {
                let mut named = file.components.iter().filter(|c| c.name == *name);
                match (named.next(), named.next()) {
                    (Some(component), None) if depth < 8 => panes(
                        &component.view,
                        file,
                        Some(children),
                        depth + 1,
                        index,
                        other,
                    ),
                    _ => None,
                }
            }
            Node::Children { .. } => {
                fill.and_then(|fill| panes(fill, file, None, depth, index, other))
            }
            Node::When {
                then, otherwise, ..
            } => either(&[then, otherwise]),
            Node::Match { some, none, .. } => either(&[&some.1, none]),
            Node::MatchArms { arms, .. } => {
                let arms: Vec<_> = arms.iter().map(|arm| arm.body.as_slice()).collect();
                either(&arms)
            }
            Node::Let { body, .. } | Node::WithStyle { body, .. } => either(&[body]),
            Node::Each { body, .. } => {
                either(&[body]);
                None
            }
            Node::Empty(_) => Some((0, 0)),
            Node::Hole(_) | Node::Section { .. } | Node::Slot { .. } => None,
        };
        total = total
            .zip(count)
            .map(|((a, b), (least, most))| (a + least, b + most));
    }
    total
}

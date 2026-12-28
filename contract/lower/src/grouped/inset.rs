//! The list chooses its sheet once, after class expansion (LLP 1245.000 S3).

use super::{err, is, looks, m, metric, mv, n, s, Attr, Expr, LowerError, Node, Span, StyleId};

/// `listStyle`'s styles (LLP 1084 D2), UIKit's three list appearances.
const STYLES: [&str; 3] = ["inset-grouped", "grouped", "plain"];

/// What `listStyle` asks for: a style and the words after it.
#[derive(Clone, Copy, PartialEq)]
pub(crate) struct Look {
    pub style: &'static str,
    /// Less space between the sections, with the space beside a label as it is.
    pub compact: bool,
    /// Rows that keep to the readable width of their pane, where the platform has one.
    pub readable: bool,
}

pub(super) fn look(written: &str, span: Span) -> Result<Look, LowerError> {
    let refuse = |message: String| err("lower-grouped-list", message, span);
    let mut words = written.split_ascii_whitespace();
    let first = words.next().unwrap_or_default();
    let Some(style) = STYLES.into_iter().find(|style| *style == first) else {
        return refuse(format!(
            "`listStyle=\"{written}\"` is not a list style; styles: {}, or `none` for rows of your own drawing",
            STYLES.join(", ")
        ));
    };
    let mut look = Look {
        style,
        compact: false,
        readable: false,
    };
    for word in words {
        let (asked, fits, remedy) = match word {
            "compact" => (
                &mut look.compact,
                style != "plain",
                "`compact` brings the sections of an `inset-grouped` or `grouped` list closer together, and a `plain` list has no space between them",
            ),
            "readable" => (
                &mut look.readable,
                style == "plain",
                "`readable` keeps the rows of a `plain` list to the readable width, and a card has margins of its own",
            ),
            _ => {
                return refuse(format!(
                    "`{word}` in `listStyle=\"{written}\"` is not a list style's word: write `compact` after `inset-grouped` or `grouped`, or `readable` after `plain`"
                ))
            }
        };
        if !fits {
            return refuse(format!("{remedy}: write `listStyle=\"{style}\"`"));
        }
        if std::mem::replace(asked, true) {
            return refuse(format!("write `{word}` once in `listStyle=\"{written}\"`"));
        }
    }
    Ok(look)
}

/// The margins a windowed section chooses according to its header or footer.
/// Only the sheet can write these names.
pub(crate) fn section_margins(value: &Expr) -> Option<[&Expr; 2]> {
    let Expr::Ternary(_, label, bare, _) = value else {
        return None;
    };
    let named = |e: &Expr, names: &[&str]| matches!(e, Expr::Str(v, _) if names.iter().any(|name| *v == metric(name)));
    (named(label, &["section-bottom-footer"])
        && named(bare, &["section-bottom", "compact-section-bottom"])
        || named(label, &["section-top-header"])
            && named(bare, &["section-top", "compact-section-top"]))
    .then_some([&**label, &**bare])
}

/// The space that a list itself leaves around its sections. A class or a media query that sets
/// none leaves it as it is.
pub(crate) fn list_space(look: Look, children: &[Node], span: Span) -> Vec<(StyleId, Expr)> {
    let mut space = Vec::new();
    if look.style == "plain" {
        return space;
    }
    // UIKit leaves space after the final footer, outside the section margins.
    space.push((StyleId::PaddingBottom, mv("list-bottom", span)));
    // No section made by a loop or a condition is known to be the first, so each has the compact
    // margin. The list then holds the rest of the space above the first card.
    let made = !matches!(children.first(), None | Some(Node::Element { .. }));
    if look.compact && made && !Node::walk(children).any(|n| is(n, "header")) {
        space.push((StyleId::PaddingTop, mv("compact-list-top", span)));
    }
    space
}

pub(crate) const CARD_INSET: &str = "cardInset";

#[derive(Clone, Copy)]
pub(crate) struct Sheet {
    pub look: Look,
    inset: Option<(f64, Span)>,
    /// Its host puts each section in a slot of its own, where no margin collapses.
    pub(super) windowed: bool,
}

pub(crate) fn sheet(tag: &str, attrs: &[Attr]) -> Result<Option<Sheet>, LowerError> {
    let look = looks(tag, attrs)?;
    let style = look.map(|look| look.style);
    let windowed = crate::collection::is_virtual_list(tag, attrs);
    let mut inset = None;
    if let Some(a) = attrs.iter().rev().find(|a| a.name == CARD_INSET) {
        if !matches!(style, Some("inset-grouped" | "grouped")) {
            return err(
                "lower-grouped-list",
                "`cardInset` sets the side margins of section cards. Use `list listStyle=\"inset-grouped\"` or remove `cardInset`.",
                a.span,
            );
        }
        if matches!(&a.value, Expr::Str(value, _) if value == "automatic") {
            return Ok(look.map(|look| Sheet {
                look,
                inset: None,
                windowed,
            }));
        }
        let Some(value) =
            crate::values::numeric_literal(&a.value).filter(|v| *v >= 0. && v.is_finite())
        else {
            return err(
                "lower-grouped-list",
                "Write a nonnegative number literal such as `cardInset=8`, or use `cardInset=\"automatic\"` for platform margins.",
                a.span,
            );
        };
        inset = Some((value, a.span));
    }
    Ok(look.map(|look| Sheet {
        look,
        inset: inset.filter(|_| look.style == "inset-grouped"),
        windowed,
    }))
}

impl Look {
    /// The style and its words, for `exact inspect`. `None` for a style alone.
    pub(crate) fn variant(self) -> Option<&'static str> {
        match self.style {
            "inset-grouped" if self.compact => Some("inset-grouped compact"),
            "grouped" if self.compact => Some("grouped compact"),
            _ => self.readable.then_some("plain readable"),
        }
    }
}

/// Give the rows, headers and footers of a list the inset that widens to the readable width. A
/// row keeps its own width, so a press, a swipe and the highlight still reach across the list.
/// Its line and its symbol start at its text, and follow it.
pub(super) fn widen(nodes: &mut [Node]) {
    let insets = [
        "row-inset",
        "row-padding-end",
        "label-inset-plain",
        "swipe-padding",
        "button-padding-start",
        "button-padding-end",
    ]
    .map(metric);
    for node in nodes {
        if let Node::Element { tag, attrs, .. } = node {
            // A swiped disclosure already pads its summary and indents its body.
            if tag == "details" {
                attrs.retain(|a| a.name != "ua:padding-left");
            }
            for a in attrs.iter_mut().filter(|a| a.name.starts_with(super::MARK)) {
                if let Expr::Str(value, _) = &mut a.value {
                    if insets.contains(value) {
                        *value = exact_kernel_style::style::metrics::READABLE_ROW_INSET.into();
                    }
                }
            }
        }
        for list in node.child_lists_mut() {
            widen(list);
        }
    }
}

impl Sheet {
    /// The metric for a section's margin on a side without a label.
    pub(super) fn gap(self, side: &'static str) -> &'static str {
        match side {
            "section-top" if self.look.compact => "compact-section-top",
            "section-bottom" if self.look.compact => "compact-section-bottom",
            _ => side,
        }
    }

    /// Whether a label is a prominent heading. A plain list has none.
    pub(super) fn heads(self, label: &[Node]) -> bool {
        self.look.style != "plain" && super::messages::prominent(label)
    }

    pub(super) fn margin(self, side: &str, edge: &str, span: Span) -> Attr {
        match self.inset {
            Some((amount, source)) => n(side, amount, source),
            None => m(side, edge, span),
        }
    }

    pub(super) fn padding(self, side: &str, span: Span) -> Attr {
        if let Some((amount, source)) = self.inset {
            let value = exact_kernel_style::style::metrics::grouped_label(amount);
            return s(side, &value, source);
        }
        let edge = match self.look.style {
            "inset-grouped" => "label-inset",
            "grouped" => "label-inset-edge",
            _ => "label-inset-plain",
        };
        m(side, edge, span)
    }
}

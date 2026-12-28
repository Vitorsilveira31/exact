//! `aria-actions` names the buttons whose presses assistive technology offers on an element, and
//! `aria-details` the description lists that it offers there (LLP 1114.008). A host has no name for
//! an element that is not mounted, so every id is checked here. HTML's `list` names the `datalist`
//! of an `input` in the same way.

use crate::menu_rows::{literal, HintIds};
use crate::{err, LowerError};
use contract_syntax::{Attr, Expr, Node, Span};
use exact_kernel_style::NodeType;
use std::collections::BTreeMap;

/// An attribute that names elements.
struct Names {
    attr: &'static str,
    /// The elements that it names, and what to do with one.
    targets: &'static str,
    target: &'static str,
    example: &'static str,
    /// Whether it takes a single id.
    one: bool,
}

const ACTIONS: Names = Names {
    attr: "aria-actions",
    targets: "button",
    target: "`button` with `press`",
    example: "play share",
    one: false,
};
const DETAILS: Names = Names {
    attr: "aria-details",
    targets: "list",
    target: "`dl`",
    example: "history",
    one: false,
};
const SUGGESTIONS: Names = Names {
    attr: "list",
    targets: "datalist",
    target: "`datalist`",
    example: "goals",
    one: true,
};

/// The conditions and loops around an element, outermost first.
#[derive(Clone, PartialEq)]
struct Branch {
    at: Span,
    arm: usize,
    repeats: bool,
}

struct Target {
    path: Vec<Branch>,
    /// The attribute that can name this element.
    of: Option<&'static str>,
}

struct Owner<'a> {
    names: &'static Names,
    path: Vec<Branch>,
    instance: u32,
    attr: &'a Attr,
}

/// The first use of each attribute.
#[derive(Default)]
pub(crate) struct Uses {
    pub actions: Option<Span>,
    pub details: Option<Span>,
    /// `list` on a range, whose host marks the suggestions along the track.
    pub marks: Option<Span>,
    /// `list` on a text field.
    pub suggestions: Option<Span>,
    pub dates: Option<Span>,
    pub picker: Option<Span>,
}

/// Check every `aria-actions`, `aria-details` and `list` in the expanded view. An id that several
/// component instances use is qualified by its instance.
pub(crate) fn check(view: &[Node], ids: &mut HintIds) -> Result<Uses, LowerError> {
    let mut uses = Uses::default();
    let written = |n: &Node| {
        matches!(n, Node::Element { tag, attrs, .. } if attrs.iter().any(|a| {
            a.name == ACTIONS.attr || a.name == DETAILS.attr || suggests(tag, a)
        }))
    };
    if !Node::walk(view).any(written) {
        return Ok(uses);
    }
    ids.declare(view);
    let mut targets = BTreeMap::<(u32, &str), Vec<Target>>::new();
    let mut references = Vec::new();
    let mut owners = Vec::new();
    let mut pending: Vec<_> = view.iter().map(|n| (n, Vec::new(), false)).collect();
    while let Some((node, path, inside)) = pending.pop() {
        let mut spoken = inside;
        if let Node::Element {
            tag,
            attrs,
            instance,
            ..
        } = node
        {
            let text = crate::tags::tag(tag).is_some_and(|t| t.node_type == NodeType::Text);
            if let Some(id) = literal(attrs, "id") {
                let presses = tag == "button" && attrs.iter().any(|a| a.name == "press");
                targets.entry((*instance, id)).or_default().push(Target {
                    path: path.clone(),
                    of: match tag.as_str() {
                        "dl" => Some(DETAILS.attr),
                        "datalist" => Some(SUGGESTIONS.attr),
                        _ => presses.then_some(ACTIONS.attr),
                    },
                });
            }
            references.extend(attrs.iter().filter_map(|a| match &a.value {
                Expr::Str(value, _) if crate::menu_rows::names_ids(&a.name) => {
                    Some((*instance, value, a.span))
                }
                _ => None,
            }));
            for names in [&ACTIONS, &DETAILS] {
                let Some(attr) = attrs.iter().find(|a| a.name == names.attr) else {
                    continue;
                };
                let control = !matches!(tag.as_str(), "input" | "textarea" | "select" | "option")
                    && crate::warnings::names::kind(tag, attrs).is_some();
                // `a11y-merge` has given a group its label, and its texts are hidden.
                let merged = attrs.iter().any(|a| a.name == "aria-label" && !a.written)
                    && literal(attrs, "role") == Some("group");
                if inside || !(text || control || merged) {
                    return err(
                        "lower-attr-tag",
                        format!("Put `{}` on a `text` that stands on its own, a `button`, a `link`, a box with `role=\"group\" a11y-merge=true` or an element with a widget role such as `role=\"spinbutton\"`. A screen reader does not stop on this element by itself.", names.attr),
                        attr.span,
                    );
                }
                owners.push(Owner {
                    names,
                    path: path.clone(),
                    instance: *instance,
                    attr,
                });
            }
            if let Some(attr) = attrs.iter().find(|a| suggests(tag, a)) {
                let control = contract_syntax::input_control(tag, attrs);
                let stepper = contract_syntax::stepper(attrs).map(|_| "stepper");
                // Before the id: a wrong kind of input needs no `datalist`.
                crate::controls::check_suggestions(tag, stepper.or(control), attrs)?;
                let color = literal(attrs, "type").is_some_and(|v| v.eq_ignore_ascii_case("color"));
                let first = match control {
                    Some("range") => &mut uses.marks,
                    Some("date") => &mut uses.dates,
                    None if !color => &mut uses.suggestions,
                    _ => &mut uses.picker,
                };
                *first = Some(first.map_or(attr.span, |span| span.min(attr.span)));
                owners.push(Owner {
                    names: &SUGGESTIONS,
                    path: path.clone(),
                    instance: *instance,
                    attr,
                });
            }
            spoken |= text || matches!(tag.as_str(), "button" | "link");
        }
        let branch = match node {
            Node::Each { span, .. } => Some((*span, true)),
            Node::When { span, .. } | Node::Match { span, .. } | Node::MatchArms { span, .. } => {
                Some((*span, false))
            }
            _ => None,
        };
        for (arm, list) in node.child_lists().enumerate() {
            let mut path = path.clone();
            path.extend(branch.map(|(at, repeats)| Branch { at, arm, repeats }));
            pending.extend(list.iter().map(|n| (n, path.clone(), spoken)));
        }
    }
    for Owner {
        names,
        path,
        instance,
        attr,
    } in owners
    {
        let Names {
            attr: written,
            targets: kind,
            target: wanted,
            example,
            one,
        } = names;
        let words = match &attr.value {
            Expr::Str(value, _) => value.as_str(),
            _ => "",
        };
        if words.trim().is_empty() || *one && words.split_ascii_whitespace().count() > 1 {
            let takes = if *one {
                format!("the literal id of one `{kind}`")
            } else {
                format!("one or more literal {kind} ids, separated by spaces")
            };
            return err(
                "lower-attr-value",
                format!("`{written}` takes {takes}, as in `{written}=\"{example}\"`."),
                attr.span,
            );
        }
        for name in words.split_ascii_whitespace() {
            let found = targets
                .get(&(instance, name))
                .map_or(&[][..], Vec::as_slice);
            let reachable = |t: &Target| {
                let rows = t.path.iter().rposition(|b| b.repeats).map_or(0, |i| i + 1);
                t.of == Some(*written) && path.starts_with(&t.path[..rows])
            };
            if found.is_empty() || !found.iter().all(reachable) {
                return err(
                    "lower-attr-value",
                    format!("`{written}` names `{name}`, and no {wanted} has `id=\"{name}\"` here. Put the {kind} in the same component. A {kind} in a `for` has to share the row with this element."),
                    attr.span,
                );
            }
            let together = found
                .iter()
                .enumerate()
                .any(|(i, a)| found[..i].iter().any(|b| !exclusive(&a.path, &b.path)));
            if together {
                return err(
                    "lower-attr-value",
                    format!("`{written}` names `{name}`, and two {kind}s can have that id at once. Give each its own id."),
                    attr.span,
                );
            }
            if ids.repeated(name) {
                for &(_, _, span) in references.iter().filter(|(other, value, _)| {
                    *other == instance && value.split_ascii_whitespace().any(|word| word == name)
                }) {
                    ids.qualify(span, name, false);
                }
            }
        }
        let first = match *written {
            "aria-actions" => &mut uses.actions,
            "aria-details" => &mut uses.details,
            _ => continue,
        };
        *first = Some(first.map_or(attr.span, |span| span.min(attr.span)));
    }
    Ok(uses)
}

/// Whether the attribute names the suggestions of an `input`. A module's `list` is its own.
fn suggests(tag: &str, a: &Attr) -> bool {
    tag == "input" && a.name == SUGGESTIONS.attr
}

/// Two arms of one condition never show together.
fn exclusive(a: &[Branch], b: &[Branch]) -> bool {
    let split = a.iter().zip(b).find(|(a, b)| a != b);
    split.is_some_and(|(a, b)| a.at == b.at && a.arm != b.arm)
}

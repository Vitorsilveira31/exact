//! The control of a search field: a `button` or a `select` beside an `input type="search"`, with
//! `toolbarPlacement="search"` (LLP 1263.002 D1).

use crate::lowered::word;
use contract_lower::LowerError;
use contract_syntax::{Attr, Expr, File, Node, Stmt};
use std::collections::HashSet;

/// The titles and attributes of a scope selector's options. A condition can leave one out.
fn scope_options<'a>(nodes: &'a [Node], out: &mut Vec<(Option<&'a Expr>, &'a [Attr])>) -> bool {
    nodes.iter().all(|node| match node {
        Node::Element {
            tag,
            positional,
            attrs,
            children,
            ..
        } if tag == "option" && children.len() < 2 => {
            out.push((positional.first(), attrs));
            true
        }
        Node::When {
            then, otherwise, ..
        } => scope_options(then, out) && scope_options(otherwise, out),
        _ => false,
    })
}

/// UIKit's search bar takes only titles for its scopes, so a header cannot show one as unavailable.
fn header_scopes(root: &[Node]) -> Result<(), LowerError> {
    let headers = Node::walk(root).filter_map(|node| match node {
        Node::Element { tag, children, .. } if tag == "header" => Some(children),
        _ => None,
    });
    for node in headers.flat_map(|children| Node::walk(children)) {
        let Node::Element {
            tag,
            attrs,
            children,
            ..
        } = node
        else {
            continue;
        };
        if tag != "select" || word(attrs, "toolbarPlacement") != Some("search") {
            continue;
        }
        let mut options = Vec::new();
        scope_options(children, &mut options);
        let off = |a: &&Attr| {
            matches!(a.name.as_str(), "disabled" | "inert")
                && !matches!(a.value, Expr::Bool(false, _))
        };
        for (title, attrs) in options {
            let Some(a) = attrs.iter().find(off) else {
                continue;
            };
            let name = match title {
                Some(Expr::Str(title, _)) => format!("\"{title}\""),
                _ => "one scope".into(),
            };
            return Err(LowerError {
                id: "lower-attr-value",
                message: format!("The search bar of an iOS header cannot show {name} as unavailable. Leave the option out with an `if` until it is available, or move the field and its select below the header."),
                span: a.span,
            });
        }
    }
    Ok(())
}

/// The choices that only the search bar of UIKit has.
fn uikit_only(root: &[Node], host: &str) -> Result<(), LowerError> {
    for node in Node::walk(root) {
        let Node::Element { tag, attrs, .. } = node else {
            continue;
        };
        for a in attrs {
            let why = match a.name.as_str() {
                "searchBarPlacement" | "searchScopeActivation" => {
                    "places a search field and its scopes itself"
                }
                "toggle" if tag == "input" && !attrs.iter().any(|a| a.name == "popover") => {
                    "has no search that stays open without its field"
                }
                _ => continue,
            };
            return Err(LowerError {
                id: "lower-attr-tag",
                message: format!(
                    "`{host}` {why}. Remove {}, or use it in an iOS entry.",
                    a.name
                ),
                span: a.span,
            });
        }
    }
    Ok(())
}

/// The ids of the search fields under `nodes`.
fn search_ids<'a>(nodes: impl Iterator<Item = &'a Node>) -> HashSet<&'a str> {
    nodes
        .filter_map(|node| match node {
            Node::Element { tag, attrs, .. }
                if tag == "input" && word(attrs, "type") == Some("search") =>
            {
                word(attrs, "id")
            }
            _ => None,
        })
        .collect()
}

/// `close("q")` ends a search that UIKit presents, not the editing of a field.
fn closes(file: &File, host: &str) -> Result<(), LowerError> {
    let nodes = || {
        let roots = file.components.iter().map(|c| c.view.as_slice());
        roots.flat_map(|root| Node::walk(root))
    };
    let presented = search_ids(nodes().flat_map(|node| match node {
        Node::Element { tag, children, .. } if tag == "header" => Node::walk(children),
        _ => Node::walk(&[]),
    }));
    let mut fields = search_ids(nodes());
    for node in nodes() {
        if let Node::Element { tag, attrs, .. } = node {
            if tag == "dialog" {
                word(attrs, "id").map(|id| fields.remove(id));
            }
        }
    }
    let actions = file.components.iter().flat_map(|c| &c.actions);
    for statement in actions.flat_map(|a| contract_analyze::statements(&a.body)) {
        let Stmt::Command { name, args, span } = statement else {
            continue;
        };
        let ("close", [Expr::Str(id, _)]) = (name.as_str(), args.as_slice()) else {
            continue;
        };
        if !fields.contains(id.as_str()) || host == "ios" && presented.contains(id.as_str()) {
            continue;
        }
        return Err(LowerError {
            id: "lower-command",
            message: format!("`close(\"{id}\")` ends the search of a route's `header` on iOS. Use `blur(\"{id}\")` to leave this field."),
            span: *span,
        });
    }
    Ok(())
}

pub(crate) fn check(file: &File, host: Option<&str>) -> Result<(), LowerError> {
    fn may_be_search(value: &Expr) -> bool {
        match value {
            Expr::Str(s, _) => s == "search",
            Expr::Ternary(_, yes, no, _) => may_be_search(yes) || may_be_search(no),
            _ => true,
        }
    }
    if let Some(host) = host {
        closes(file, host)?;
    }
    for component in &file.components {
        let root = component.view.as_slice();
        match host {
            Some("ios") => header_scopes(root)?,
            Some(host) => uikit_only(root, host)?,
            None => {}
        }
        for siblings in std::iter::once(root).chain(Node::walk(root).flat_map(Node::child_lists)) {
            let mut placed = false;
            for node in siblings {
                let Node::Element {
                    tag,
                    attrs,
                    children,
                    ..
                } = node
                else {
                    continue;
                };
                let Some(request) = attrs.iter().rev().find(|a| a.name == "toolbarPlacement")
                else {
                    continue;
                };
                let refuse = |fix: &str| LowerError {
                    id: "lower-attr-value",
                    message: format!(r#"toolbarPlacement="search" {fix}"#),
                    span: request.span,
                };
                if !may_be_search(&request.value) {
                    continue;
                }
                if !matches!(request.value, Expr::Str(..)) {
                    return Err(refuse(
                        "must be literal. Set toolbarPlacement to a fixed string or omit it.",
                    ));
                }
                if !matches!(host, None | Some("ios" | "macos")) {
                    return Err(refuse("requires iOS or macOS. Omit the placement and put the control beside the field."));
                }
                let has = |name| attrs.iter().any(|a| a.name == name);
                match tag.as_str() {
                    "button" if has("aria-pressed") && has("press") => {}
                    "select" if has("value") && has("change") && !has("multiple") => {
                        let mut options = Vec::new();
                        let mut values = HashSet::new();
                        if !scope_options(children, &mut options)
                            || options.is_empty()
                            || !(options.iter())
                                .all(|(_, attrs)| word(attrs, "value").is_some_and(|v| values.insert(v)))
                        {
                            return Err(refuse("needs options with one title and distinct literal values. Give each option its own value."));
                        }
                    }
                    _ => return Err(refuse("needs a button with aria-pressed and press or a single select with value and change.")),
                }
                let owner = word(attrs, "aria-controls").filter(|id| !id.trim().is_empty());
                let mut fields = siblings.iter().filter_map(|n| match n {
                    Node::Element { tag, attrs, .. }
                        if tag == "input" && word(attrs, "type") == Some("search") =>
                    {
                        Some(attrs)
                    }
                    _ => None,
                });
                if placed
                    || owner.is_none()
                    || fields.next().and_then(|a| word(a, "id")) != owner
                    || fields.next().is_some()
                {
                    return Err(refuse(
                        r#"needs one control beside one input type="search". Set aria-controls to that input's id."#,
                    ));
                }
                placed = true;
            }
        }
    }
    Ok(())
}

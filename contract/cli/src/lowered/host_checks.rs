//! What a host refuses in the source, before the view is lowered.

use super::*;

/// The attribute's value if it is a literal string.
pub(crate) fn word<'a>(attrs: &'a [contract_syntax::Attr], name: &str) -> Option<&'a str> {
    match &attrs.iter().rev().find(|a| a.name == name)?.value {
        contract_syntax::Expr::Str(s, _) => Some(s),
        _ => None,
    }
}

/// A host pairs a selection action with the editor before it, because the scene carries no authored
/// ids (LLP 1253.001 D1).
pub(super) fn selection_actions(
    file: &File,
    host: Option<&str>,
) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::{Expr, Node};
    let edits_plain_text = |tag: &str, words: &[Expr], attrs: &[contract_syntax::Attr]| {
        let kind = attrs.iter().rev().find(|a| a.name == "type");
        contract_syntax::edits_text(contract_syntax::payload_control(tag, attrs))
            && kind.is_none_or(|a| {
                matches!(&a.value, Expr::Str(s, _)
                    if !["search", "password"].iter().any(|k| s.eq_ignore_ascii_case(k)))
            })
            && (attrs.iter().rev().find(|a| a.name == "multiple"))
                .is_none_or(|a| matches!(a.value, Expr::Bool(false, _)))
            && !(words.iter()).any(|word| contract_syntax::is_input_multiple(tag, word))
    };
    for component in &file.components {
        let mut lists = vec![(component.view.as_slice(), false)];
        while let Some((siblings, article)) = lists.pop() {
            let mut editor = None;
            let mut paragraph = None;
            for node in siblings {
                let inherits = match node {
                    Node::Element { tag, attrs, .. }
                        if attrs.iter().any(|a| a.name == "user-select") =>
                    {
                        tag == "article" && word(attrs, "user-select") == Some("text")
                    }
                    Node::Element { attrs, .. } if attrs.iter().any(|a| a.name == "press") => false,
                    _ => article,
                };
                lists.extend(node.child_lists().map(|children| (children, inherits)));
                let Node::Element {
                    tag,
                    positional,
                    attrs,
                    ..
                } = node
                else {
                    editor = None;
                    paragraph = None;
                    continue;
                };
                let has = |name| attrs.iter().any(|a| a.name == name);
                let command = word(attrs, "command");
                let scan = command == Some("capture-text-from-camera")
                    || (editor.is_some()
                        && word(attrs, "commandfor") == editor
                        && command.is_none()
                        && has("command"));
                let keyboard = word(attrs, "toolbarPlacement") == Some("keyboard");
                let menu = word(attrs, "-exact-menu").filter(|_| tag == "button");
                let (attr, value) = if scan {
                    ("command", "capture-text-from-camera")
                } else if keyboard {
                    ("toolbarPlacement", "keyboard")
                } else if let Some(menu) = menu.filter(|menu| contract_syntax::selection_menu(menu))
                {
                    ("-exact-menu", menu)
                } else {
                    paragraph = (tag == "text" && (has("user-select") || has("selectionchange")))
                        .then_some(attrs);
                    editor = word(attrs, "id").filter(|_| edits_plain_text(tag, positional, attrs));
                    continue;
                };
                let target = if scan { "commandfor" } else { "aria-controls" };
                let fix = if scan && !matches!(host, None | Some("ios")) {
                    "requires iOS. Omit the button and let the person type or paste here."
                } else if scan && command.is_none() {
                    "must be literal on a button whose commandfor names a text field."
                } else if scan
                    && (tag != "button"
                        || has("press")
                        || has("aria-controls")
                        || has("popovertarget")
                        || has("-exact-menu")
                        || has("toolbarPlacement"))
                {
                    "needs a button with commandfor. Leave off aria-controls and put any other action or placement on a separate button."
                } else if keyboard && !matches!(host, None | Some("ios")) {
                    "requires iOS. Omit the placement and use a page button on this host."
                } else if keyboard
                    && (tag != "button"
                        || !has("press")
                        || has("-exact-menu")
                        || has("command")
                        || has("commandfor")
                        || has("popovertarget"))
                {
                    "needs a button with press=. Use a separate button for a menu, command or popover."
                } else if let Some(text) = paragraph.filter(|_| !scan && !keyboard) {
                    let selectable = if text.iter().any(|a| a.name == "user-select") {
                        word(text, "user-select") == Some("text")
                    } else {
                        article
                    };
                    if !matches!(host, None | Some("ios")) {
                        "on a paragraph requires iOS. Remove the placement and keep the visible button."
                    } else if !selectable || !text.iter().any(|a| a.name == "selectionchange") {
                        "needs a `text` with `selectionchange` directly before it. Set `user-select=\"text\"` on the text or its article."
                    } else if attrs.iter().any(|a| a.name == "aria-controls")
                        && (word(text, "id").is_none()
                            || word(text, "id") != word(attrs, "aria-controls"))
                    {
                        "acts on the preceding paragraph. Remove aria-controls or name that paragraph."
                    } else {
                        continue;
                    }
                } else if !matches!(host, None | Some("ios" | "macos")) {
                    "requires iOS or macOS. Omit it and keep the button beside the field."
                } else if editor.is_none_or(str::is_empty) || word(attrs, target) != editor {
                    &format!(
                        "needs the plain `input` or `textarea` that it acts on directly before it. Give that field a literal id and set the button's {target} to it."
                    )
                } else {
                    continue;
                };
                return Err(contract_lower::LowerError {
                    id: "lower-menu-placement",
                    message: format!(r#"`{attr}="{value}"` {fix}"#),
                    span: attrs
                        .iter()
                        .rev()
                        .find(|a| a.name == attr)
                        .map_or(node.span(), |a| a.span),
                });
            }
        }
    }
    Ok(())
}

/// AppKit shows a command with `alternate` in the place of the one above it while Option is held. It
/// folds two neighbours that have one key and differ in Option alone (LLP 1253.001 D1).
pub(super) fn alternates(file: &File) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::Node;
    fn read(placement: &str) -> (Option<&str>, bool) {
        let (title, names) = contract_syntax::menu_words(placement);
        let alternate = names.contains(&"alternate");
        if names.iter().any(|word| {
            matches!(
                *word,
                "icon" | "dock" | "status" | "search" | "none" | "selection"
            )
        }) {
            return (None, alternate);
        }
        let id = names
            .into_iter()
            .find(|name| !matches!(*name, "alternate" | "separator" | "only"));
        (title.or(id), alternate)
    }
    // The one shortcut of a button on a Mac: Option, its other modifiers and its key.
    let chord = |keys: &str| {
        let mut keys = keys.split_whitespace();
        let (held, key) = contract_analyze::split_chord(keys.next()?, "Meta").ok()?;
        let key = if key == "+" { "Plus" } else { key };
        let others = ["Meta", "Control", "Shift"].map(|name| held.contains(&name));
        let option = held.contains(&"Alt");
        (keys.next().is_none()).then(|| (option, others, key.to_lowercase()))
    };
    let folds = |base: &str, keys: &str| match (chord(base), chord(keys)) {
        (Some((false, base, key)), Some((true, held, same))) => base == held && key == same,
        _ => false,
    };
    for component in &file.components {
        let root = component.view.as_slice();
        for siblings in std::iter::once(root).chain(Node::walk(root).flat_map(Node::child_lists)) {
            let mut above: Option<(&str, &str)> = None;
            for node in siblings {
                let before = above.take();
                let Node::Element { tag, attrs, .. } = node else {
                    continue;
                };
                let Some(words) = word(attrs, "-exact-menu").filter(|_| tag == "button") else {
                    continue;
                };
                let (menu, alternate) = read(words);
                let keys = word(attrs, "aria-keyshortcuts").unwrap_or_default();
                if !alternate {
                    above = menu.map(|name| (name, keys));
                } else if !before
                    .is_some_and(|(place, base)| Some(place) == menu && folds(base, keys))
                {
                    return Err(contract_lower::LowerError {
                        id: "lower-menu-placement",
                        message: r#"A command with `alternate` replaces the button directly before it while Option is held. Put both in the same menu, give that button one shortcut, and give this one the same shortcut with Alt, as in `aria-keyshortcuts="Mod+Shift+C"` and `"Mod+Alt+Shift+C"`. To list both commands, remove `alternate`"#.into(),
                        span: (attrs.iter().rev())
                            .find(|a| a.name == "-exact-menu")
                            .map_or(node.span(), |a| a.span),
                    });
                }
            }
        }
    }
    Ok(())
}

/// A host without a native sidebar refuses the literal placement. A value that follows
/// `page.platform` can name it for another host.
pub(super) fn sidebar_tabs(
    file: &File,
    host: Option<&str>,
) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::Node;
    for node in (file.components.iter()).flat_map(|c| Node::walk(&c.view)) {
        let Node::Element { tag, attrs, .. } = node else {
            continue;
        };
        let Some(placement @ ("sidebar" | "sidebar-collapsed" | "sidebar-adaptable")) =
            word(attrs, "toolbarPlacement")
        else {
            continue;
        };
        let fix = if placement != "sidebar-adaptable" {
            if !matches!(host, None | Some("ios")) {
                "requires iOS 18 or later. Remove the placement and show ordinary links on this host."
            } else if !matches!(
                (tag.as_str(), placement),
                ("column", "sidebar") | ("section", "sidebar-collapsed")
            ) {
                "needs a sidebar column with named sections. Put sidebar on the column and sidebar-collapsed on a section."
            } else {
                continue;
            }
        } else if word(attrs, "role") != Some("tablist") {
            r#"needs the root `row role="tablist"`"#
        } else if !matches!(host, None | Some("ios" | "macos")) {
            r#"requires iOS or macOS. Write toolbarPlacement=(page.platform == "ios" || page.platform == "macos" ? "sidebar-adaptable" : ""). Here the tablist stays a row; show ordinary links to the tabs beside the page in a wide window."#
        } else {
            continue;
        };
        return Err(contract_lower::LowerError {
            id: "lower-attr-value",
            message: format!(r#"toolbarPlacement="{placement}" {fix}"#),
            span: (attrs.iter().rev())
                .find(|a| a.name == "toolbarPlacement")
                .map_or(node.span(), |a| a.span),
        });
    }
    Ok(())
}

/// A list of choices on the web, or a native search field's tokens.
pub(super) fn multiple_selects(
    file: &File,
    host: Option<&str>,
) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::Node;
    if matches!(host, None | Some("web")) {
        return Ok(());
    }
    let mut nodes = (file.components.iter()).flat_map(|c| Node::walk(&c.view));
    let word = nodes.find_map(|node| match node {
        Node::Element { tag, attrs, .. } if tag == "select" => {
            if host == Some("ios") && word(attrs, "toolbarPlacement") == Some("search") {
                return None;
            }
            attrs.iter().find(|a| a.name == "multiple")
        }
        _ => None,
    });
    word.map_or(Ok(()), |a| {
        Err(contract_lower::LowerError {
            id: "lower-attr-tag",
            message: if host == Some("ios") {
                r#"`select multiple` on iOS needs `toolbarPlacement="search"` and `aria-controls` naming the search field beside it. For a list, write an `input type="checkbox" switch` for each choice"#
            } else {
                r#"`select multiple` as a list works only on the web. On this host, write an `input type="checkbox" switch` for each choice, with `checked=` and `change=`, or a `select` of one value"#
            }.into(),
            span: a.span,
        })
    })
}

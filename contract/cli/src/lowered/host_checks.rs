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
    file: &mut File,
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
    for component in &mut file.components {
        reader_actions(&mut component.view, host)?;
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
                if menu.is_some() && contract_syntax::payload_control(tag, attrs) == Some("reader")
                {
                    continue;
                }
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

/// A reader action has no page button. Its implied menu placement also tells the
/// type checker that the press carries a document selection.
pub(crate) fn reader_actions(
    nodes: &mut [contract_syntax::Node],
    host: Option<&str>,
) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::{Expr, Node};
    let mut reader: Option<(Option<&str>, bool)> = None;
    for node in nodes {
        for children in node.child_lists_mut() {
            reader_actions(children, host)?;
        }
        let Node::Element { tag, attrs, .. } = node else {
            reader = None;
            continue;
        };
        if let Some((id, passive)) = reader {
            if tag == "button"
                && word(attrs, "-exact-menu").is_some_and(contract_syntax::selection_menu)
            {
                let valid = matches!(host, None | Some("ios"))
                    && passive
                    && id.is_some_and(|s: &str| !s.is_empty())
                    && word(attrs, "aria-controls") == id
                    && attrs.iter().any(|a| a.name == "press")
                    && !attrs.iter().any(|a| {
                        matches!(
                            a.name.as_str(),
                            "aria-keyshortcuts" | "toolbarPlacement" | "command" | "popovertarget"
                        )
                    });
                let menu = attrs
                    .iter_mut()
                    .rev()
                    .find(|a| a.name == "-exact-menu")
                    .unwrap();
                if !valid {
                    return Err(contract_lower::LowerError {
                        id: "lower-menu-placement",
                        message: r#"`-exact-menu="selection"` on a reader requires iOS. Put a button with press and aria-controls naming the preceding iframe with sandbox="" directly after it. Remove shortcuts and other placements or omit the button."#.into(),
                        span: menu.span,
                    });
                }
                menu.value = Expr::Str("selection only".into(), menu.span);
                menu.written = false;
                continue;
            }
        }
        reader = (tag == "iframe").then(|| (word(attrs, "id"), word(attrs, "sandbox") == Some("")));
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

fn tab_policy(value: &str) -> bool {
    let mut words = value.split_ascii_whitespace();
    let visibility = matches!(words.clone().last(), Some("hideable" | "hidden-by-default"));
    match (words.next(), words.next(), words.next()) {
        (Some("fixed" | "pinned" | "movable"), None, None) => true,
        (Some("default" | "optional" | "sidebar-only"), second, None) => {
            second.is_none() || visibility
        }
        (Some("hideable" | "hidden-by-default"), None, None) => true,
        _ => false,
    }
}

fn editable_destinations(node: &contract_syntax::Node) -> bool {
    use contract_syntax::Node;
    let mut keys = std::collections::BTreeSet::new();
    let mut search = false;
    let mut count = 0;
    let valid = node.child_lists().flatten().all(|child| {
        let Node::Element { attrs, .. } = child else {
            return false;
        };
        if word(attrs, "role") != Some("tab") {
            return false;
        }
        count += 1;
        let placed = attrs.iter().any(|a| a.name == "toolbarPlacement");
        let system = word(attrs, "rel").is_some_and(|s| {
            s.split_ascii_whitespace()
                .any(|w| w.eq_ignore_ascii_case("search"))
        });
        if system && (placed || std::mem::replace(&mut search, true)) {
            return false;
        }
        if placed && !word(attrs, "toolbarPlacement").is_some_and(tab_policy) {
            return false;
        }
        match word(attrs, "id") {
            Some(id) => !id.trim().is_empty() && keys.insert(id),
            None => system && !attrs.iter().any(|a| a.name == "id"),
        }
    });
    valid && count >= 2
}

fn native_tab(node: &contract_syntax::Node) -> bool {
    use contract_syntax::Node;
    let Node::Element {
        attrs, children, ..
    } = node
    else {
        return false;
    };
    let has = |kind: &str| {
        children
            .iter()
            .any(|n| matches!(n, Node::Element {tag, ..} if tag == kind))
    };
    word(attrs, "role") == Some("tab")
        && has("image")
        && (has("text") || attrs.iter().any(|a| a.name == "aria-label"))
}

/// As in tab_bar::publish, skip keyed route content and stop at each tablist.
/// Only a bar known to be shown can shadow another at build time.
fn root_tablist(file: &File, target: &contract_syntax::Node) -> bool {
    use contract_syntax::Node;
    let Some(routes) = &file.routes else {
        return false;
    };
    if routes.rows.iter().filter(|r| r.tab).count() < 2 {
        return false;
    }
    let app = file.names.vnext().and_then(|v| v.app.as_ref());
    let Some(component) = file
        .components
        .iter()
        .find(|c| app.is_none_or(|a| c.name == a.root))
    else {
        return false;
    };
    let mut seen = std::collections::BTreeSet::new();
    let mut stack: Vec<_> = component
        .view
        .iter()
        .rev()
        .map(|n| (n, true, true))
        .collect();
    while let Some((node, root, mut shown)) = stack.pop() {
        if let Node::Use { name, .. } = node {
            if seen.insert((name, root, shown)) {
                if let Some(c) = file.components.iter().find(|c| c.name == *name) {
                    stack.extend(c.view.iter().rev().map(|n| (n, root, shown)));
                }
            }
        }
        if let Node::Element {
            attrs, children, ..
        } = node
        {
            if !root && attrs.iter().any(|a| a.name == "navigationKey") {
                continue;
            }
            shown &= !attrs
                .iter()
                .any(|a| a.name == "display" && word(attrs, "display").is_none_or(|d| d == "none"));
            if word(attrs, "role").is_some_and(|r| {
                r.split_ascii_whitespace()
                    .any(|t| t.eq_ignore_ascii_case("tablist"))
            }) {
                if std::ptr::eq(node, target) {
                    return true;
                }
                let mut tabs = children.iter().filter(|child| match child {
                    Node::Element { attrs, .. } => word(attrs, "display") != Some("none"),
                    _ => true,
                });
                if shown
                    && word(attrs, "appearance") != Some("none")
                    && word(attrs, "aria-orientation") != Some("vertical")
                    && tabs.clone().count() >= 2
                    && tabs.all(native_tab)
                {
                    break;
                }
                continue;
            }
        } else {
            shown = false;
        }
        stack.extend(
            node.child_lists()
                .rev()
                .flat_map(|list| list.iter().rev())
                .map(|n| (n, false, shown)),
        );
    }
    false
}

fn compact_tabs(file: &File, host: Option<&str>) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::Node;
    fn attrs(node: &Node) -> Option<&[contract_syntax::Attr]> {
        match node {
            Node::Element { attrs, .. } => Some(attrs.as_slice()),
            _ => None,
        }
    }
    fn role(attrs: &[contract_syntax::Attr], name: &str) -> bool {
        word(attrs, "role").is_some_and(|r| {
            r.split_ascii_whitespace()
                .any(|t| t.eq_ignore_ascii_case(name))
        })
    }
    // Regions splice their children directly into the bar. Elements start a new level.
    fn tabs(nodes: &[Node]) -> Vec<&[contract_syntax::Attr]> {
        let mut pending: Vec<_> = nodes.iter().collect();
        let mut result = Vec::new();
        while let Some(node) = pending.pop() {
            if let Some(a) = attrs(node) {
                result.push(a);
            } else {
                pending.extend(node.children());
            }
        }
        result
    }
    let tabbed = file
        .routes
        .as_ref()
        .is_some_and(|r| r.rows.iter().filter(|r| r.tab).nth(1).is_some());
    for component in &file.components {
        let mut lists = vec![(component.view.as_slice(), None, tabbed)];
        while let Some((siblings, bar, root)) = lists.pop() {
            for node in siblings {
                let Some(a) = attrs(node) else {
                    lists.extend(node.child_lists().map(|kids| (kids, bar, root)));
                    continue;
                };
                let outside_route = root
                    && !role(a, "tabpanel")
                    && (!a.iter().any(|a| a.name == "navigationKey")
                        || component
                            .view
                            .first()
                            .is_some_and(|first| std::ptr::eq(first, node)));
                let list = role(a, "tablist");
                let native = outside_route
                    && list
                    && word(a, "appearance") != Some("none")
                    && !["aria-orientation", "accessibilityOrientation"]
                        .iter()
                        .any(|key| {
                            word(a, key).is_some_and(|s| s.eq_ignore_ascii_case("vertical"))
                        });
                lists.extend(
                    node.child_lists()
                        .map(|kids| (kids, native.then_some(kids), outside_route && !list)),
                );
                let Some(placement) = a.iter().rev().find(|a| a.name == "toolbarPlacement") else {
                    continue;
                };
                use contract_syntax::{Expr, TemplatePart};
                if !placement.value.walk().any(|expr| match expr {
                    Expr::Str(s, _) => s.contains("compact-in"),
                    Expr::Template(parts, _) => parts
                        .iter()
                        .any(|p| matches!(p, TemplatePart::Text(s) if s.contains("compact-in"))),
                    _ => false,
                }) {
                    continue;
                }
                let Expr::Str(value, _) = &placement.value else {
                    return Err(contract_lower::LowerError {
                        id: "lower-attr-value",
                        message: r#"Write compact-in as a literal toolbarPlacement="compact-in(id)" on an iOS root tab."#.into(),
                        span: node.span(),
                    });
                };
                let fail = |fix: &str| contract_lower::LowerError {
                    id: "lower-attr-value",
                    message: format!(r#"toolbarPlacement="{value}" {fix}"#),
                    span: node.span(),
                };
                if !matches!(host, None | Some("ios")) {
                    return Err(fail(
                        "requires iOS 18 or later. Remove compact-in to show all tabs here.",
                    ));
                }
                let Some(parent) = exact_core_plan::compact_parent(value) else {
                    return Err(fail(
                        "must be compact-in(id) alone. Name a visible root tab.",
                    ));
                };
                let siblings = tabs(bar.unwrap_or_default());
                let unique = |id: &str| {
                    let mut matches = siblings
                        .iter()
                        .copied()
                        .filter(|a| word(a, "id") == Some(id));
                    matches.next().filter(|_| matches.next().is_none())
                };
                if !role(a, "tab")
                    || word(a, "id")
                        .filter(|id| !id.is_empty())
                        .and_then(unique)
                        .is_none()
                    || !unique(parent).is_some_and(|p| {
                        role(p, "tab")
                            && word(p, "display") != Some("none")
                            && !p.iter().any(|a| a.name == "toolbarPlacement")
                    })
                {
                    return Err(fail("needs two root tabs with unique literal ids in the same horizontal native tablist outside route content. Name a visible sibling without compact-in."));
                }
            }
        }
    }
    Ok(())
}

fn window_toolbar(file: &File, host: Option<&str>) -> Result<(), contract_lower::LowerError> {
    use contract_syntax::{Expr, Node};
    let app = file.names.vnext().and_then(|v| v.app.as_ref());
    let root = file
        .components
        .iter()
        .find(|c| app.is_none_or(|a| c.name == a.root))
        .and_then(|c| c.view.first());
    let mut found = false;
    for node in file.components.iter().flat_map(|c| Node::walk(&c.view)) {
        let Node::Element {
            tag,
            attrs,
            children,
            ..
        } = node
        else {
            continue;
        };
        // Selection folds page.platform before the target check. The whole-file
        // check still sees both arms of that expression.
        let Some(attr) = attrs.iter().find(|a| {
            a.name == "toolbarPlacement"
                && (host.is_some() || matches!(a.value, Expr::Str(..)))
                && a.value
                    .walk()
                    .any(|e| matches!(e, Expr::Str(s, _) if s == "window"))
        }) else {
            continue;
        };
        let mut ids = std::collections::BTreeSet::new();
        let direct =
            root.is_some_and(|root| root.child_lists().flatten().any(|n| std::ptr::eq(n, node)));
        let fix = if !matches!(host, None | Some("macos")) {
            "requires macOS. Put these buttons in a route header on this host."
        } else if word(attrs, "toolbarPlacement") != Some("window") {
            "needs a literal placement on macOS. Use page.platform to choose the placement for each host."
        } else if found
            || !direct
            || tag != "row"
            || word(attrs, "role") != Some("toolbar")
            || word(attrs, "id").is_none_or(|s| s.trim().is_empty())
        {
            "needs one row with role=\"toolbar\" and a literal id directly under the window root."
        } else if children.is_empty()
            || !children.iter().all(|child| {
                matches!(child, Node::Element {tag, attrs, ..} if tag == "button"
                && attrs.iter().any(|a| a.name == "press")
                && word(attrs, "id").is_some_and(|s| !s.trim().is_empty() && ids.insert(s)))
            })
        {
            "needs direct button children with press handlers and distinct literal ids."
        } else {
            found = true;
            continue;
        };
        return Err(contract_lower::LowerError {
            id: "lower-attr-value",
            message: format!(r#"toolbarPlacement="window" {fix}"#),
            span: attr.span,
        });
    }
    Ok(())
}

/// A host without a native sidebar refuses the literal placement. A value that follows
/// `page.platform` can name it for another host.
pub(super) fn sidebar_tabs(
    file: &File,
    host: Option<&str>,
) -> Result<(), contract_lower::LowerError> {
    compact_tabs(file, host)?;
    window_toolbar(file, host)?;
    use contract_syntax::Node;
    let mut editable = std::collections::BTreeSet::new();
    for node in (file.components.iter()).flat_map(|c| Node::walk(&c.view)) {
        let Node::Element { tag, attrs, .. } = node else {
            continue;
        };
        let Some(placement) = word(attrs, "toolbarPlacement") else {
            use contract_syntax::{Expr, TemplatePart};
            if let Some(attr) = attrs.iter().find(|a| {
                a.name == "toolbarPlacement"
                    && a.value.walk().any(|e| match e {
                        Expr::Str(s, _) => s.contains("customizable"),
                        Expr::Template(parts, _) => parts.iter().any(
                            |p| matches!(p, TemplatePart::Text(s) if s.contains("customizable")),
                        ),
                        _ => false,
                    })
            }) {
                return Err(contract_lower::LowerError {
                    id: "lower-attr-value",
                    message: r#"Write the literal toolbarPlacement="sidebar-adaptable customizable" on the root tablist or remove customization."#.into(),
                    span: attr.span,
                });
            }
            continue;
        };
        let fix = if placement == "sidebar-adaptable customizable" {
            if !matches!(host, None | Some("ios")) {
                "requires iPadOS 18 or later. Remove customization and tab placements on this host."
            } else if tag != "row"
                || word(attrs, "role") != Some("tablist")
                || word(attrs, "id").is_none_or(|s| s.trim().is_empty())
            {
                "needs a root tablist row with a stable literal id."
            } else if !root_tablist(file, node) {
                "needs the first native tablist outside route content. Move the row with its literal id outside the keyed screen and declare at least two tab routes."
            } else if !editable_destinations(node) {
                "needs at least two direct tabs with distinct literal ids. Use default, optional, movable, fixed, pinned or sidebar-only. Only default, optional and sidebar-only allow hideable or hidden-by-default. One system search tab may omit its id and takes no placement."
            } else {
                editable.extend(node.child_lists().flatten().map(std::ptr::from_ref));
                continue;
            }
        } else if word(attrs, "role") == Some("tab") && tab_policy(placement) {
            if editable.contains(&std::ptr::from_ref(node)) {
                continue;
            }
            "requires a customizable tablist. Remove the tab placement or add sidebar-adaptable customizable to its row."
        } else if !matches!(
            placement,
            "sidebar" | "sidebar-collapsed" | "sidebar-adaptable"
        ) {
            continue;
        } else if placement != "sidebar-adaptable" {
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

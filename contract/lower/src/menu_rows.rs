//! Menu row positions and the `lower-menu-row-popover` note.
//! The note describes a row of a menu (`role="menu"`) whose `popovertarget`
//! names a popover that is no menu. exact3's menu rule opens it as if by the menu's own
//! invoker, so the menu closing as its row is chosen doesn't take it along: the note says
//! where it opens, and blames nothing. Only rows the source settles: literal ids, roles,
//! targets and actions (`commandfor` as well as `popovertarget`); a confirmation is the
//! platform's own.

use crate::LowerError;
use contract_syntax::inline::settled;
use contract_syntax::{Attr, Expr, Node, Span, UnOp};
use std::collections::{BTreeMap, BTreeSet};

fn has(attrs: &[Attr], name: &str) -> bool {
    attrs.iter().any(|a| a.name == name)
}

/// An attribute's value when it is a string literal (the last one written).
pub(crate) fn literal<'a>(attrs: &'a [Attr], name: &str) -> Option<&'a str> {
    match attrs
        .iter()
        .rev()
        .find(|a| a.name == name)
        .map(|a| &a.value)
    {
        Some(Expr::Str(s, _)) => Some(s.as_str()),
        _ => None,
    }
}

/// A popover and its immediate sections can each supply native menu rows (LLP 1021 D3).
#[derive(Clone, Copy, PartialEq, Eq)]
pub(crate) enum Parent {
    /// `role="menu"`, or a popover whose role is not known here.
    Menu,
    /// Any other popover.
    Popover,
    Section,
    Alert,
}

impl Parent {
    pub(crate) fn popover(self) -> bool {
        matches!(self, Self::Menu | Self::Popover)
    }

    /// Menu container state for this element's children, and the button context
    /// restriction (if any) inherited by its children.
    pub(crate) fn step(
        parent: Option<Self>,
        tag: &str,
        control: Option<&str>,
        button: bool,
        attrs: &[Attr],
    ) -> (Option<Self>, Option<&'static str>) {
        let next = if ((tag == "dialog" || has(attrs, "popover"))
            && literal(attrs, "role") == Some("alertdialog"))
            || (parent == Some(Self::Alert) && literal(attrs, "alertPart") == Some("actions"))
        {
            Some(Self::Alert)
        } else if has(attrs, "popover") {
            let panel = literal(attrs, "role").map_or(!has(attrs, "role"), |role| role != "menu");
            Some(if panel { Self::Popover } else { Self::Menu })
        } else if parent.is_some_and(Self::popover)
            && !button
            && literal(attrs, "role") == Some("group")
        {
            Some(Self::Section)
        } else {
            None
        };
        // A nested popover or section supplies its own rows; it is no row of its parent's.
        let menu_row =
            matches!(parent, Some(Self::Menu | Self::Popover | Self::Section)) && next.is_none();
        (
            next,
            crate::controls::button_context(tag, control, menu_row),
        )
    }
}

/// What a popover is, as far as its source says.
#[derive(Clone, Copy, PartialEq)]
enum Kind {
    /// A literal `role="menu"`, or a confirmation (`alertdialog`, a `dialog`): the platform's own.
    Menu,
    /// No role, or a literal one of another kind: the rule's.
    Other,
    /// A role the source doesn't settle: no note.
    Unknown,
}

/// Each popover's literal id, and what it is.
fn popovers<'a>(nodes: &'a [Node], out: &mut BTreeMap<&'a str, Kind>) {
    for n in Node::walk(nodes) {
        let Node::Element { tag, attrs, .. } = n else {
            continue;
        };
        if let (true, Some(id)) = (
            has(attrs, "popover") || tag == "dialog",
            literal(attrs, "id"),
        ) {
            let kind = match (tag.as_str(), has(attrs, "role"), literal(attrs, "role")) {
                ("dialog", ..) | (_, _, Some("menu" | "alertdialog")) => Kind::Menu,
                (_, false, _) | (_, true, Some(_)) => Kind::Other,
                (_, true, None) => Kind::Unknown,
            };
            // Two arms that say different things leave it unsettled.
            let settled = *out.entry(id).or_insert(kind);
            if settled != kind {
                out.insert(id, Kind::Unknown);
            }
        }
    }
}

/// The literal id a button opens, as HTML resolves its invocation:
/// `commandfor` with a showing `command` before `popovertarget` without
/// `hide`; none for a hide, a value the source doesn't settle, or neither.
fn opens(attrs: &[Attr]) -> Option<&str> {
    // An empty `commandfor` names nothing, and HTML falls back to `popovertarget`.
    if has(attrs, "commandfor") && literal(attrs, "commandfor") != Some("") {
        let command = literal(attrs, "command")?.to_ascii_lowercase();
        return matches!(command.as_str(), "show-popover" | "toggle-popover")
            .then(|| literal(attrs, "commandfor"))
            .flatten();
    }
    if has(attrs, "popovertargetaction")
        && literal(attrs, "popovertargetaction")?.eq_ignore_ascii_case("hide")
    {
        return None;
    }
    literal(attrs, "popovertarget")
}

/// The notes for `nodes`, the root's view.
pub(crate) fn notes(nodes: &[Node], out: &mut Vec<LowerError>) {
    let mut ids = BTreeMap::new();
    popovers(nodes, &mut ids);
    walk(nodes, false, &ids, out);
}

fn walk(nodes: &[Node], in_menu: bool, ids: &BTreeMap<&str, Kind>, out: &mut Vec<LowerError>) {
    for n in nodes {
        match n {
            Node::Element {
                tag,
                attrs,
                children,
                ..
            } => {
                if let (true, "button", Some(target)) = (in_menu, tag.as_str(), opens(attrs)) {
                    if ids.get(target) == Some(&Kind::Other) {
                        out.push(LowerError {
                            id: "lower-menu-row-popover",
                            message: format!("note: this menu row's `{target}` opens from the menu's own invoker (the button that opened the menu, or the node its context menu opened on), not nested in the menu, so it stays open as the menu closes on choose, unless it is written inside the menu"),
                            span: n.span(),
                        });
                    }
                }
                let menu =
                    in_menu || has(attrs, "popover") && literal(attrs, "role") == Some("menu");
                walk(children, menu, ids, out);
            }
            node => {
                for list in node.child_lists() {
                    walk(list, in_menu, ids, out);
                }
            }
        }
    }
}

// Inlining erases the component boundary. Qualify colliding hint ids and their
// local references together before either host sees the flattened plan.
#[derive(Default)]
pub(crate) struct HintIds {
    declared: BTreeMap<String, bool>,
    /// The names to qualify in an attribute, and whether the arm is part of the name.
    local: BTreeMap<Span, BTreeMap<String, bool>>,
}

/// The attributes whose words are ids.
pub(crate) fn names_ids(attr: &str) -> bool {
    matches!(
        attr,
        "interestfor"
            | "id"
            | "aria-actions"
            | "aria-details"
            | "aria-describedby"
            | "aria-labelledby"
            | "aria-controls"
            | "aria-activedescendant"
            | "popovertarget"
            | "commandfor"
            | "list"
    )
}

impl HintIds {
    /// Collect the literal ids of the expanded view, once.
    pub(crate) fn declare(&mut self, view: &[Node]) {
        if !self.declared.is_empty() {
            return;
        }
        for node in Node::walk(view) {
            if let Node::Element { attrs, .. } = node {
                if let Some(id) = literal(attrs, "id") {
                    self.declared
                        .entry(id.into())
                        .and_modify(|duplicate| *duplicate = true)
                        .or_insert(false);
                }
            }
        }
    }

    pub(crate) fn repeated(&self, id: &str) -> bool {
        self.declared.get(id) == Some(&true)
    }

    pub(crate) fn qualify(&mut self, attr: Span, id: &str, by_arm: bool) {
        let names = self.local.entry(attr).or_default();
        names.insert(id.to_owned(), by_arm);
    }

    pub(crate) fn scoped(
        &self,
        attr: &Attr,
        instance: u32,
        arm: Option<exact_plan::ArmsId>,
    ) -> Option<Attr> {
        let names = self.local.get(&attr.span)?;
        let Expr::Str(value, span) = &attr.value else {
            return None;
        };
        let mut words = Vec::new();
        for word in value.split_ascii_whitespace() {
            let mut id = word.to_owned();
            if let Some(&by_arm) = names.get(word) {
                let arm = arm.filter(|_| by_arm);
                id = format!("{word}@{instance}.{}", arm.map_or(0, |a| a.0 + 1));
                while self.declared.contains_key(&id) {
                    id.push('_');
                }
            }
            words.push(id);
        }
        Some(Attr {
            value: Expr::Str(words.join(" "), *span),
            ..attr.clone()
        })
    }
}

/// An interest target must exist whenever its invoker does. Each arm and
/// keyed row has its own set of ids, even in a shared component body.
pub(crate) fn interest(
    view: &[Node],
    ids: &mut HintIds,
    android: bool,
) -> Result<Option<Span>, LowerError> {
    if !Node::walk(view)
        .any(|n| matches!(n, Node::Element { attrs, .. } if has(attrs, "interestfor")))
    {
        return Ok(None);
    }
    ids.declare(view);
    let mut scopes = vec![view];
    let mut first = None;
    while let Some(scope) = scopes.pop() {
        let mut pending: Vec<_> = scope.iter().collect();
        let mut targets = BTreeMap::new();
        let mut invokers = Vec::new();
        let mut references = Vec::new();
        while let Some(node) = pending.pop() {
            if matches!(
                node,
                Node::Each { .. } | Node::When { .. } | Node::Match { .. } | Node::MatchArms { .. }
            ) {
                scopes.extend(node.child_lists());
                continue;
            }
            pending.extend(node.child_lists().flatten());
            let Node::Element {
                tag,
                attrs,
                instance,
                ..
            } = node
            else {
                continue;
            };
            if let Some(id) = literal(attrs, "id") {
                let hint = match literal(attrs, "popover") {
                    Some("hint") => true,
                    Some("manual") => literal(attrs, "role") == Some("tooltip"),
                    _ => false,
                };
                targets
                    .entry((instance, id))
                    .and_modify(|unique| *unique = None)
                    .or_insert(hint.then_some(node));
            }
            for attr in attrs {
                if names_ids(&attr.name) {
                    if let Expr::Str(value, _) = &attr.value {
                        references.extend(
                            value
                                .split_ascii_whitespace()
                                .map(|name| ((instance, name), attr.span)),
                        );
                    }
                }
            }
            if let Some(attr) = attrs.iter().find(|a| a.name == "interestfor") {
                invokers.push((instance, tag, attr));
            }
        }
        let mut hints = BTreeSet::new();
        for (instance, tag, attr) in invokers {
            let name = match &attr.value {
                Expr::Str(id, _) if !id.is_empty() && !id.contains(char::is_whitespace) => {
                    Some(id.as_str())
                }
                _ => None,
            };
            let Some(target) = name
                .filter(|_| matches!(tag.as_str(), "button" | "link"))
                .and_then(|id| targets.get(&(instance, id)).copied().flatten())
            else {
                let name = name.unwrap_or("tip");
                return crate::err(
                    "lower-attr-value",
                    format!(
                        r#"Write `interestfor="{name}"` on a button or link and give one popover in the same component, branch and row `id="{name}" popover="hint"`. Use matching literal ids."#
                    ),
                    attr.span,
                );
            };
            if android {
                for child in Node::walk(std::slice::from_ref(target)) {
                    if let Node::Element {
                        tag, attrs, span, ..
                    } = child
                    {
                        let text = matches!(tag.as_str(), "text" | "p" | "strong" | "em" | "time");
                        if !(text || matches!(tag.as_str(), "view" | "box" | "column" | "row"))
                            || ["press", "href", "tabindex", "contextmenu", "contextPopover"]
                                .iter()
                                .any(|key| has(attrs, key))
                        {
                            return crate::err("lower-attr-value", "Android hints show text only. Put text in the popover that `interestfor` names.", *span);
                        }
                    }
                }
            }
            first.get_or_insert(attr.span);
            if let Some(name) = name.filter(|id| ids.repeated(id)) {
                hints.insert((instance, name));
            }
        }
        for (key, span) in references {
            if hints.contains(&key) {
                ids.qualify(span, key.1, true);
            }
        }
    }
    Ok(first)
}

/// The boolean that `expr` names, and whether an odd number of `!` negates it. Inlining a
/// component can wrap its prop in a type or put a negated argument under another `!`.
fn indicator_condition(mut expr: &Expr) -> Option<(&str, bool)> {
    let mut negated = false;
    loop {
        match expr {
            Expr::Ident(name, _) => return Some((name, negated)),
            Expr::Typed(inner, ..) => expr = inner,
            Expr::Unary(UnOp::Not, inner, _) => {
                negated = !negated;
                expr = inner;
            }
            _ => return None,
        }
    }
}

/// Whether a branch that can show holds a node that takes the button's symbol slot.
fn shows_symbol(nodes: &[Node]) -> bool {
    nodes.iter().any(|node| match node {
        Node::Element { tag, .. } if tag == "image" || tag == "progress" => true,
        Node::When {
            cond,
            then,
            otherwise,
            ..
        } => match settled(cond) {
            Some(true) => shows_symbol(then),
            Some(false) => shows_symbol(otherwise),
            None => shows_symbol(then) || shows_symbol(otherwise),
        },
        node => node.child_lists().any(shows_symbol),
    })
}

pub(super) const INDICATOR: &str = "-exact-menu-indicator";

impl crate::Lowerer<'_> {
    pub(super) fn menu_indicator(
        &self,
        a: &Attr,
        attrs: &[Attr],
        native: bool,
        children: &[Node],
        instance: u32,
    ) -> Result<Option<Vec<Node>>, LowerError> {
        let span = a.span;
        let refuse = |reason: &str| LowerError {
            id: "lower-attr-tag",
            message: format!("`{INDICATOR}` {reason}"),
            span,
        };
        if !matches!(self.cx.shortcut_platform, None | Some("ios" | "macos")) {
            return Err(refuse("requires iOS or macOS. Omit it on this host."));
        }
        let menu = opens(attrs).is_some_and(|id| {
            let mut targets = Node::walk(self.reveal_view)
                .filter_map(|node| match node {
                    Node::Element { attrs, .. } if literal(attrs, "id") == Some(id) => Some(attrs),
                    _ => None,
                })
                .peekable();
            targets.peek().is_some()
                && targets
                    .all(|attrs| has(attrs, "popover") && literal(attrs, "role") == Some("menu"))
        });
        if self.in_header || self.in_bottom_toolbar {
            return Err(refuse("needs a page button. Omit it in a native bar."));
        }
        if !native
            || !menu
            || matches!(
                self.menu_parent,
                Some(Parent::Menu | Parent::Section | Parent::Alert)
            )
            || has(attrs, "commandfor")
            || has(attrs, "contextPopover")
        {
            return Err(refuse("needs a native button whose popovertarget opens a popover with role=\"menu\". Omit the indicator on other buttons."));
        }
        let direction = attrs.iter().rev().find(|a| a.name == "flex-direction");
        if direction
            .and_then(|a| crate::controls::literals(&a.value))
            .is_some_and(|arms| arms.contains(&"column"))
        {
            return Err(refuse(
                r#"needs a horizontal button. Remove "column" from its flex-direction."#,
            ));
        }
        let visible = |e: &Expr| match e {
            Expr::Str(s, _) if s == "visible" => Ok(true),
            Expr::Str(s, _) if matches!(s.as_str(), "automatic" | "hidden") => Ok(false),
            _ => Err(refuse(
                "takes \"automatic\", \"visible\" or \"hidden\", or a choice of two.",
            )),
        };
        let (condition, yes, no) = match &a.value {
            Expr::Ternary(cond, t, f, _) => {
                let (yes, no) = (visible(t)?, visible(f)?);
                match settled(cond) {
                    Some(first) => (None, if first { yes } else { no }, false),
                    None => (Some(cond.as_ref()), yes, no),
                }
            }
            value => (None, visible(value)?, false),
        };
        if let Some(cond) = condition {
            if indicator_condition(cond).is_none() {
                return Err(refuse("does not accept compound conditions. Derive a boolean and use its name or its negation."));
            }
            if yes != no && has(attrs, "-exact-sizing-titles") {
                return Err(refuse("changes the button's symbol. Remove `-exact-sizing-titles` or use a fixed indicator."));
            }
        }
        if !yes && !no {
            return Ok(None);
        }
        // The native caption measures its symbol and gap together. Keep an icon-only
        // alternative in the same region so the button never has two symbols.
        let arrow = Node::Element {
            tag: "image".into(),
            positional: vec![Expr::Str("symbol:sf/chevron.down".into(), span)],
            attrs: Vec::new(),
            children: Vec::new(),
            instance,
            span,
        };
        let mut face = children.to_vec();
        let check = |nodes: &[Node]| {
            if shows_symbol(nodes) {
                Err(refuse(
                    "uses the button's symbol. Show only text when the indicator is visible.",
                ))
            } else {
                Ok(())
            }
        };
        if let Some(cond) = condition.filter(|_| yes != no) {
            if let [Node::When {
                cond: branch,
                then,
                otherwise,
                ..
            }] = face.as_mut_slice()
            {
                if let Some(((_, invert), (_, reversed))) = indicator_condition(cond)
                    .zip(indicator_condition(branch))
                    .filter(|((x, _), (y, _))| x == y)
                {
                    let shown = if yes ^ invert ^ reversed {
                        then
                    } else {
                        otherwise
                    };
                    check(shown)?;
                    shown.push(arrow);
                    return Ok(Some(face));
                }
            }
            check(children)?;
            let (then, otherwise) = if yes {
                (vec![arrow], vec![])
            } else {
                (vec![], vec![arrow])
            };
            face.push(Node::When {
                // No authored slot can refer to this generated region.
                tag: u32::MAX,
                cond: cond.clone(),
                then,
                otherwise,
                span,
            });
        } else {
            check(children)?;
            face.push(arrow);
        }
        Ok(Some(face))
    }
}

//! HTML's `details` and its `summary`. State holds `open`, so the summary is a pressable that
//! runs the `toggle` action with the event's record. A browser hides the content of a closed
//! disclosure itself. Elsewhere a column that `open` displays holds the content, which stays
//! mounted while it is closed, as in HTML.

use super::*;

const FORM: &str = "write `details open=expanded toggle=changed:` with `summary \"…\"` as its first child, and set the state with `expanded = e.newState == \"open\"` in `action changed(e: ToggleEvent)`";

const EXPANDED: &str = "aria-expanded";

fn refuse<T>(message: String, span: Span) -> Result<T, LowerError> {
    err("lower-details", message, span)
}

/// Whether the node is a summary, or a condition or loop that holds one.
fn holds_summary(node: &Node) -> bool {
    match node {
        Node::Element { tag, .. } => tag == "summary",
        Node::Use { .. } => false,
        _ => node.children().any(holds_summary),
    }
}

fn attr(name: &str, value: Expr, span: Span) -> Attr {
    Attr {
        name: name.into(),
        value,
        span,
        written: false,
    }
}

/// What `a` is on the disclosure itself: nothing where the summary carries it, and the
/// expanded state in a browser, which draws from it.
pub(super) fn own(tag: &str, a: &Attr, native: bool) -> Option<Option<Attr>> {
    match a.name.as_str() {
        _ if tag != "details" => None,
        "open" if !native => Some(Some(Attr {
            name: EXPANDED.into(),
            ..a.clone()
        })),
        "open" | "toggle" => Some(None),
        _ => None,
    }
}

impl Lowerer<'_> {
    /// The disclosure's children, with the state and its action on the summary.
    pub(super) fn disclosure(
        &self,
        (tag, parent): (&str, Option<&str>),
        attrs: &[Attr],
        children: &[Node],
        scope: &Scope,
        span: Span,
    ) -> Result<Option<Vec<Node>>, LowerError> {
        if tag == "summary" && parent != Some("details") {
            return refuse("Put `summary` directly inside a `details`.".into(), span);
        }
        if tag != "details" {
            return Ok(None);
        }
        if self.profile == Profile::Terminal
            || self.cx.shortcut_platform.is_some_and(|host| host != "web")
        {
            return refuse(
                "This host has no `details`. Keep `open` in state, toggle it from a `button` with `aria-expanded=open`, show the content `if open`, and call `focus(\"id\")` for the button when it closes.".into(),
                span,
            );
        }
        let Some((Node::Element { attrs: label, .. }, content)) = children
            .split_first()
            .filter(|(first, _)| holds_summary(first))
        else {
            return refuse(
                format!(
                    "A `details` starts with its `summary`, which names it and opens it: {FORM}."
                ),
                children.first().map_or(span, Node::span),
            );
        };
        if let Some(second) = content.iter().find(|n| holds_summary(n)) {
            return refuse("A `details` has one `summary`.".into(), second.span());
        }
        if let Some(a) = label.iter().find(|a| a.name == "press") {
            return refuse(
                "A `summary` runs the `toggle` of its `details`. Move the action there.".into(),
                a.span,
            );
        }
        if let Some(a) = attrs.iter().chain(label).find(|a| a.name == EXPANDED) {
            return refuse(
                format!("A `details` tells by itself whether it is open. Remove `{EXPANDED}`."),
                a.span,
            );
        }
        let last = |name: &str| attrs.iter().rev().find(|a| a.name == name);
        let (open, toggle) = match (last("open"), last("toggle")) {
            (Some(open), Some(toggle)) => (open, toggle),
            (None, None) => return Ok(None),
            (open, toggle) => {
                return refuse(
                    format!("`open` and `toggle` of a `details` come together, so that state follows the disclosure: {FORM}."),
                    open.or(toggle).map_or(span, |a| a.span),
                )
            }
        };
        let ty = contract_types::infer(&open.value, scope, &self.types.shapes);
        if let Some(ty) = ty.ok().filter(|ty| *ty != Ty::Bool) {
            return refuse(
                format!("`open` of a `details` is true or false; this is `{ty}`."),
                open.span,
            );
        }
        let (name, args, _, params) = self.handler_target(toggle)?;
        let mut args = args.to_vec();
        if args.len() < params.len() {
            let state = |now: &str, other: &str| {
                let word = |s: &str| Box::new(Expr::Str(s.into(), toggle.span));
                let open = Box::new(open.value.clone());
                Box::new(Expr::Ternary(open, word(now), word(other), toggle.span))
            };
            let field = |name: &str, value| Expr::NamedArg(name.into(), value, toggle.span);
            args.push(Expr::Call(
                "ToggleEvent".into(),
                vec![
                    field("oldState", state("open", "closed")),
                    field("newState", state("closed", "open")),
                ],
                toggle.span,
            ));
        }
        let expanded = attr(EXPANDED, open.value.clone(), open.span);
        let press = Expr::Call(name.to_owned(), args, toggle.span);
        let mut children = children.to_vec();
        if let Node::Element { attrs, .. } = &mut children[0] {
            attrs.push(expanded);
            attrs.push(attr("press", press, toggle.span));
        }
        if self.cx.native_scene {
            if let Node::Element { attrs, .. } = &mut children[0] {
                attrs.push(attr("role", Expr::Str("button".into(), span), span));
            }
            let word = |s: &str| Box::new(Expr::Str(s.into(), span));
            let shown = Expr::Ternary(
                Box::new(open.value.clone()),
                word("flex"),
                word("none"),
                span,
            );
            let content = children.split_off(1);
            children.push(Node::Element {
                tag: "column".into(),
                positional: Vec::new(),
                attrs: vec![attr("display", shown, span)],
                children: content,
                span,
                instance: 0,
            });
        }
        Ok(Some(children))
    }
}

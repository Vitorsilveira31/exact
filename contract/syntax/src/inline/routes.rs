//! Declarative `routes` outlet expansion and visit-owned route resource helpers
//! (LLP 1209 D2, LLP 1212 D2).

use crate::ast::{
    Attr, BinOp, Expr, File, IdCarrier, Node, Placeholder, RouteDecl, RoutesDecl, TemplatePart,
    TypeExpr, UnOp,
};
use crate::Span;
use std::collections::BTreeSet;

mod refused;
pub use refused::{asks_guards, names_read};
use refused::{guards_around, not_refused};
mod visits;
use super::{Component, Owner, SyntaxError};
pub(super) use visits::{
    restoration_errors, route_resource_lookup_expr, route_visits_expr, visit_inputs,
    zero_expr_for_type,
};

/// Internal route entry loop variable synthesized by declarative `outlet` expansion.
pub const ROUTE_ENTRY_VAR: &str = "@e";
/// Internal tab loop variable synthesized by declarative `outlet` expansion.
pub const ROUTE_TAB_VAR: &str = "@t";
/// Internal root bool slot synthesized when any route guard depends on a root resource
/// (`LLP 1212.001` D2).
pub const ROUTE_HOLD_SLOT: &str = "@route_hold";

/// Routes for which lowering supplies the root and visit navigation keys.
pub fn declared_router(file: &File) -> Option<&RoutesDecl> {
    let routes = file.routes.as_ref()?;
    let declared = routes
        .fields
        .iter()
        .any(|f| f.name == "shell" || (f.name == "back" && matches!(f.value, Expr::Str(..))))
        || routes.rows.iter().any(|row| {
            row.component.is_some()
                || row.presentation.is_some()
                || row.fields.iter().any(|f| f.name == "scroll")
        });
    declared.then_some(routes)
}

/// A stack walk over the router or one of its tabs.
pub fn is_stack_list(list: &Expr, slot: &str) -> bool {
    match list {
        Expr::Call(f, args, _) if f == "slice" => {
            let [stack, Expr::Binary(BinOp::Add, index, ..), _] = args.as_slice() else {
                return false;
            };
            matches!(&**index, Expr::Ident(name, _) if name.starts_with(VISIT_INDEX))
                && is_stack_list(stack, slot)
        }
        Expr::Call(f, args, _) => {
            let router = |name: &str| name == slot || name == super::page_router(slot);
            f == "stack" && matches!(args.as_slice(), [Expr::Ident(name, _)] if router(name))
        }
        Expr::Member(_, field, _) => field == "stack",
        _ => false,
    }
}

/// Collect every identifier referenced by `expr` (excluding shadowed arrow/match/let bindings).
pub fn collect_expr_idents(expr: &Expr, bound: &mut BTreeSet<String>, out: &mut BTreeSet<String>) {
    match expr {
        Expr::Ident(name, _) => {
            if !bound.contains(name) {
                out.insert(name.clone());
            }
        }
        Expr::Number(..) | Expr::Str(..) | Expr::Bool(..) | Expr::None(_) | Expr::Hole(_) => {}
        Expr::Template(parts, _) => {
            for p in parts {
                if let TemplatePart::Expr(e) = p {
                    collect_expr_idents(e, bound, out);
                }
            }
        }
        Expr::List(items, _) => {
            for item in items {
                collect_expr_idents(item, bound, out);
            }
        }
        Expr::Typed(inner, _, _)
        | Expr::Some(inner, _)
        | Expr::Unary(_, inner, _)
        | Expr::Member(inner, _, _)
        | Expr::NamedArg(_, inner, _)
        | Expr::OutcomeIs { subject: inner, .. }
        | Expr::ParseId { expr: inner, .. } => {
            collect_expr_idents(inner, bound, out);
        }
        Expr::Binary(_, l, r, _) => {
            collect_expr_idents(l, bound, out);
            collect_expr_idents(r, bound, out);
        }
        Expr::Ternary(c, t, e, _) => {
            collect_expr_idents(c, bound, out);
            collect_expr_idents(t, bound, out);
            collect_expr_idents(e, bound, out);
        }
        Expr::Call(_, args, _) | Expr::EnumVariant { args, .. } => {
            for a in args {
                collect_expr_idents(a, bound, out);
            }
        }
        Expr::RecordUpdate { base, fields, .. } => {
            collect_expr_idents(base, bound, out);
            for a in fields {
                collect_expr_idents(a, bound, out);
            }
        }
        Expr::Let {
            name, value, body, ..
        } => {
            collect_expr_idents(value, bound, out);
            let inserted = bound.insert(name.clone());
            collect_expr_idents(body, bound, out);
            if inserted {
                bound.remove(name);
            }
        }
        Expr::Match {
            subject,
            var,
            some,
            none,
            ..
        } => {
            collect_expr_idents(subject, bound, out);
            let inserted = bound.insert(var.clone());
            collect_expr_idents(some, bound, out);
            if inserted {
                bound.remove(var);
            }
            collect_expr_idents(none, bound, out);
        }
        Expr::EnumMatch {
            subject,
            outcome,
            arms,
            ..
        } => {
            collect_expr_idents(subject, bound, out);
            if let Some(o) = outcome {
                if let Some(g) = &o.gate {
                    collect_expr_idents(g, bound, out);
                }
            }
            for arm in arms {
                let mut added = Vec::new();
                for b in arm.pattern.bindings() {
                    if bound.insert(b.clone()) {
                        added.push(b.clone());
                    }
                }
                collect_expr_idents(&arm.body, bound, out);
                for b in added {
                    bound.remove(&b);
                }
            }
        }
        Expr::Arrow { params, body, .. } => {
            let mut added = Vec::new();
            for p in params {
                if bound.insert(p.clone()) {
                    added.push(p.clone());
                }
            }
            collect_expr_idents(body, bound, out);
            for p in added {
                bound.remove(&p);
            }
        }
    }
}

/// Transitive root resource names (`file.components[0].resources`) referenced by
/// a route guard expression `cond` directly or through root `derive`s (`LLP 1212.001` D2).
pub fn guard_root_resources(file: &File, cond: &Expr) -> Vec<String> {
    let Some(root) = file.components.first() else {
        return Vec::new();
    };
    if root.resources.is_empty() {
        return Vec::new();
    }
    let names = names_read(file, cond);
    let mut found: Vec<_> = (root.resources.iter().map(|r| r.name.clone()))
        .filter(|name| names.contains(name))
        .collect();
    found.sort();
    found
}

/// Whether `file` declares any resource-backed route guard (`R(guard) != empty`, `LLP 1212.001` D2).
pub fn has_settled_route_guards(file: &File) -> bool {
    let routes = file.routes.iter().flat_map(|routes| &routes.rows);
    routes.into_iter().any(|row| waits_for_resource(file, row))
}

fn waits_for_resource(file: &File, row: &RouteDecl) -> bool {
    let guard = row.guard.as_ref();
    guard.is_some_and(|g| !guard_root_resources(file, &g.condition).is_empty())
}

/// While a guard waits and the open page has one, its own or that of a route around it. The guard that
/// waits can be that of a page below, and the guards of the pages above it are not asked until then.
fn open_page_waits(routes: &RoutesDecl) -> Expr {
    let span = routes.span;
    let guarded = (routes.rows.iter()).filter(|row| guards_around(routes, row).next().is_some());
    let either = |a, b| Expr::Binary(BinOp::Or, Box::new(a), Box::new(b), span);
    let open = guarded
        .map(|row| top_is(routes, &row.name, span))
        .reduce(either);
    let hold = Expr::Ident(ROUTE_HOLD_SLOT.into(), span);
    match open {
        Some(open) => Expr::Binary(BinOp::And, Box::new(hold), Box::new(open), span),
        None => hold,
    }
}

/// `top(nav).name == "<name>"`.
fn top_is(routes: &RoutesDecl, name: &str, span: Span) -> Expr {
    let top = Expr::Call(
        "top".into(),
        vec![Expr::Ident(routes.slot.clone(), span)],
        span,
    );
    let top = Expr::Member(Box::new(top), "name".into(), span);
    Expr::Binary(
        BinOp::Eq,
        Box::new(top),
        Box::new(Expr::Str(name.into(), span)),
        span,
    )
}

fn not_route_hold(span: Span) -> Expr {
    Expr::Unary(
        UnOp::Not,
        Box::new(Expr::Ident(ROUTE_HOLD_SLOT.into(), span)),
        span,
    )
}

/// Expand every `outlet` node in `view` using `file.routes`. What a view without an `outlet` holds
/// stands aside as a whole while the guard of the open page waits for its resource. Returns `None`
/// when neither applies, also for a view that is expanded already.
pub fn expand_outlets(file: &File, view: &[Node]) -> Option<Vec<Node>> {
    let routes = file.routes.as_ref()?;
    let outlet = has_outlet(view);
    if !outlet && (!has_settled_route_guards(file) || Node::walk(view).any(reads_route_hold)) {
        return None;
    }
    let mut out = view.to_vec();
    if outlet {
        return rewrite_nodes(&mut out, file, routes).then_some(out);
    }
    let mut held = build_pending_outlet_node(routes, routes.span);
    let Node::When {
        cond, otherwise, ..
    } = &mut held
    else {
        return None;
    };
    *cond = open_page_waits(routes);
    match &mut out[..] {
        // The root of a view is an element, so the condition goes inside it.
        [Node::Element { children, .. }] if !children.is_empty() => {
            *otherwise = std::mem::take(children);
            children.push(held);
        }
        [root @ (Node::Element { .. } | Node::Use { .. })] => {
            let span = root.span();
            *otherwise = vec![root.clone()];
            *root = Node::Element {
                tag: "column".into(),
                positional: Vec::new(),
                attrs: Vec::new(),
                children: vec![held],
                span,
                instance: 0,
            };
        }
        _ => return None,
    }
    Some(out)
}

fn reads_route_hold(node: &Node) -> bool {
    let Node::When { cond, .. } = node else {
        return false;
    };
    let first = match cond {
        Expr::Binary(BinOp::And, first, ..) => first,
        cond => cond,
    };
    matches!(first, Expr::Ident(name, _) if name == ROUTE_HOLD_SLOT)
}

fn has_outlet(nodes: &[Node]) -> bool {
    nodes.iter().any(|n| match n {
        Node::Element { tag, children, .. } => tag == "outlet" || has_outlet(children),
        node => node.child_lists().into_iter().any(has_outlet),
    })
}

fn rewrite_nodes(nodes: &mut Vec<Node>, file: &File, routes: &RoutesDecl) -> bool {
    let mut changed = false;
    let mut i = 0;
    while i < nodes.len() {
        if let Node::Element { tag, span, .. } = &nodes[i] {
            if tag == "outlet" {
                let replacement = build_outlet(file, routes, *span);
                let len = replacement.len();
                nodes.splice(i..=i, replacement);
                i += len;
                changed = true;
                continue;
            }
        }
        match &mut nodes[i] {
            Node::Element { children, .. } | Node::Use { children, .. } => {
                changed |= rewrite_nodes(children, file, routes);
            }
            Node::When {
                then, otherwise, ..
            } => {
                changed |= rewrite_nodes(then, file, routes);
                changed |= rewrite_nodes(otherwise, file, routes);
            }
            Node::Each { body, .. } => {
                changed |= rewrite_nodes(body, file, routes);
            }
            Node::Match {
                some: (_, some_body),
                none,
                ..
            } => {
                changed |= rewrite_nodes(some_body, file, routes);
                changed |= rewrite_nodes(none, file, routes);
            }
            Node::MatchArms { arms, .. } => {
                for arm in arms {
                    changed |= rewrite_nodes(&mut arm.body, file, routes);
                }
            }
            Node::Let { body, .. } | Node::WithStyle { body, .. } | Node::Section { body, .. } => {
                changed |= rewrite_nodes(body, file, routes);
            }
            Node::Children { .. } | Node::Empty(_) | Node::Hole(_) | Node::Slot { .. } => {}
        }
        i += 1;
    }
    changed
}

fn stack_key_expr(_file: &File, _routes: &RoutesDecl, span: Span) -> Expr {
    // @ref LLP 1209 D1/D2 — `replace` natively mints a fresh `VisitId` (`@e.id`)
    // when route, path parameter, or identity query changes, so `@e.id` alone is
    // the single screen-owner key with zero param-concatenation workaround.
    Expr::Member(
        Box::new(Expr::Ident(ROUTE_ENTRY_VAR.into(), span)),
        "id".into(),
        span,
    )
}

fn build_outlet(file: &File, routes: &RoutesDecl, span: Span) -> Vec<Node> {
    let inner = build_outlet_inner(file, routes, span);
    if let Some(shell) = routes.fields.iter().find(|f| f.name == "shell") {
        if let Expr::Ident(shell_name, _) = &shell.value {
            return vec![Node::Use {
                name: shell_name.clone(),
                args: Vec::new(),
                children: inner,
                span,
            }];
        }
    }
    inner
}

/// Find the page below the first declared modal group, including pushes inside it.
/// Appending true makes the end of a stack without a sheet the slice boundary.
fn split_page_is(routes: &RoutesDecl, name: &str, span: Span) -> Expr {
    let sheets: Vec<_> = routes
        .rows
        .iter()
        .filter(|row| {
            matches!(
                row.presentation.as_deref(),
                Some("modal" | "fullscreen" | "inspector")
            )
        })
        .map(|row| Expr::Str(row.name.clone(), span))
        .collect();
    if sheets.is_empty() {
        return top_is(routes, name, span);
    }
    let call = |op: &str, args| Expr::Call(op.into(), args, span);
    let stack = || call("stack", vec![Expr::Ident(routes.slot.clone(), span)]);
    let page = || {
        Expr::Member(
            Box::new(Expr::Ident("@page".into(), span)),
            "name".into(),
            span,
        )
    };
    let is_sheet = Expr::Arrow {
        params: vec!["@page".into()],
        body: Box::new(call("includes", vec![Expr::List(sheets, span), page()])),
        span,
    };
    let flags = call("map", vec![stack(), is_sheet]);
    let end = call(
        "concat",
        vec![flags, Expr::List(vec![Expr::Bool(true, span)], span)],
    );
    let first = call("indexOf", vec![end, Expr::Bool(true, span)]);
    let pages = call("slice", vec![stack(), Expr::Number(0., span), first]);
    Expr::Match {
        subject: Box::new(call("at", vec![pages, Expr::Number(-1., span)])),
        var: "@page".into(),
        some: Box::new(Expr::Binary(
            BinOp::Eq,
            Box::new(page()),
            Box::new(Expr::Str(name.into(), span)),
            span,
        )),
        none: Box::new(Expr::Bool(false, span)),
        span,
    }
}

fn build_split_empty_nodes(
    routes: &RoutesDecl,
    tabbed: bool,
    settled_guards: bool,
    span: Span,
) -> Vec<Node> {
    let mut out = Vec::new();
    for row in &routes.rows {
        if !row.split {
            continue;
        }
        let Some(comp_name) = row.fields.iter().find_map(|f| {
            (f.name == "empty")
                .then(|| match &f.value {
                    Expr::Ident(name, _) => Some(name.clone()),
                    _ => None,
                })
                .flatten()
        }) else {
            continue;
        };
        let top_is_row = split_page_is(routes, &row.name, span);
        let cond = if tabbed {
            Expr::Binary(
                BinOp::And,
                Box::new(compare_tab(BinOp::Eq, routes, span)),
                Box::new(top_is_row),
                span,
            )
        } else {
            top_is_row
        };
        let cond = if settled_guards {
            Expr::Binary(
                BinOp::And,
                Box::new(cond),
                Box::new(not_route_hold(span)),
                span,
            )
        } else {
            cond
        };
        let placeholder = Node::Element {
            tag: "column".into(),
            positional: Vec::new(),
            attrs: vec![
                Attr {
                    name: "navigationSplit".into(),
                    value: Expr::Str("placeholder".into(), span),
                    span,
                    written: false,
                },
                Attr {
                    name: "position".into(),
                    value: Expr::Str("absolute".into(), span),
                    span,
                    written: false,
                },
                Attr {
                    name: "inset".into(),
                    value: Expr::Number(0.0, span),
                    span,
                    written: false,
                },
                Attr {
                    name: "display".into(),
                    value: Expr::Str("none".into(), span),
                    span,
                    written: false,
                },
            ],
            children: vec![Node::Use {
                name: comp_name,
                args: Vec::new(),
                children: Vec::new(),
                span,
            }],
            span,
            instance: 0,
        };
        out.push(Node::When {
            tag: 0,
            cond,
            then: vec![placeholder],
            otherwise: Vec::new(),
            span,
        });
    }
    out
}

fn pending_component_name(fields: &[Attr]) -> Option<String> {
    fields.iter().find_map(|f| {
        (f.name == "pending")
            .then(|| match &f.value {
                Expr::Ident(name, _) => Some(name.clone()),
                _ => None,
            })
            .flatten()
    })
}

fn build_pending_outlet_node(routes: &RoutesDecl, span: Span) -> Node {
    let default_comp = pending_component_name(&routes.fields);
    let route_overrides: Vec<(&str, String)> = routes
        .rows
        .iter()
        .filter_map(|r| pending_component_name(&r.fields).map(|c| (r.name.as_str(), c)))
        .collect();
    let wrap = |comp: Option<String>| -> Vec<Node> {
        let children = match comp {
            Some(name) => vec![Node::Use {
                name,
                args: Vec::new(),
                children: Vec::new(),
                span,
            }],
            None => Vec::new(),
        };
        vec![Node::Element {
            tag: "column".into(),
            positional: Vec::new(),
            attrs: vec![
                Attr {
                    name: "position".into(),
                    value: Expr::Str("absolute".into(), span),
                    span,
                    written: false,
                },
                Attr {
                    name: "inset".into(),
                    value: Expr::Number(0.0, span),
                    span,
                    written: false,
                },
            ],
            children,
            span,
            instance: 0,
        }]
    };
    let then_body = if route_overrides.is_empty() {
        wrap(default_comp)
    } else {
        let mut fallback = wrap(default_comp);
        for (rname, comp) in route_overrides.into_iter().rev() {
            fallback = vec![Node::When {
                tag: 0,
                cond: top_is(routes, rname, span),
                then: wrap(Some(comp)),
                otherwise: fallback,
                span,
            }];
        }
        fallback
    };
    Node::When {
        tag: 0,
        cond: Expr::Ident(ROUTE_HOLD_SLOT.into(), span),
        then: then_body,
        otherwise: Vec::new(),
        span,
    }
}

/// Compare a panel's tab with the selected one.
fn compare_tab(op: BinOp, routes: &RoutesDecl, span: Span) -> Expr {
    let member = |of: &str, name: &str| {
        Box::new(Expr::Member(
            Box::new(Expr::Ident(of.into(), span)),
            name.into(),
            span,
        ))
    };
    let tab = member(ROUTE_TAB_VAR, "name");
    Expr::Binary(op, tab, member(&routes.slot, "tab"), span)
}

fn build_outlet_inner(file: &File, routes: &RoutesDecl, span: Span) -> Vec<Node> {
    let tabbed = routes.rows.iter().any(|r| r.tab);
    let settled_guards = has_settled_route_guards(file);
    let stack = if tabbed {
        Expr::Member(
            Box::new(Expr::Ident(ROUTE_TAB_VAR.into(), span)),
            "stack".into(),
            span,
        )
    } else {
        Expr::Call(
            "stack".into(),
            vec![Expr::Ident(routes.slot.clone(), span)],
            span,
        )
    };
    let (arms, index) = build_route_arms(file, routes, settled_guards, &stack);
    let key = stack_key_expr(file, routes, span);
    let empty_nodes = build_split_empty_nodes(routes, tabbed, settled_guards, span);
    let mut result = if tabbed {
        let panel_id = Expr::Template(
            vec![
                TemplatePart::Text("panel-".into()),
                TemplatePart::Expr(Expr::Member(
                    Box::new(Expr::Ident(ROUTE_TAB_VAR.into(), span)),
                    "name".into(),
                    span,
                )),
            ],
            span,
        );
        let stack_each = Node::Each {
            tag: 0,
            var: ROUTE_ENTRY_VAR.into(),
            index,
            list: stack,
            key,
            body: arms,
            span,
        };
        let mut attrs = vec![
            Attr {
                name: "role".into(),
                value: Expr::Str("tabpanel".into(), span),
                span,
                written: false,
            },
            Attr {
                name: "id".into(),
                value: panel_id,
                span,
                written: false,
            },
            Attr {
                name: "position".into(),
                value: Expr::Str("absolute".into(), span),
                span,
                written: false,
            },
            Attr {
                name: "inset".into(),
                value: Expr::Number(0.0, span),
                span,
                written: false,
            },
        ];
        if !empty_nodes.is_empty() {
            // An empty detail is no visit, so the panel cannot take its
            // inertness from its visits.
            attrs.push(Attr {
                name: "inert".into(),
                value: compare_tab(BinOp::Ne, routes, span),
                span,
                written: false,
            });
        }
        let mut panel_children = Vec::with_capacity(1 + empty_nodes.len());
        panel_children.push(stack_each);
        panel_children.extend(empty_nodes);
        let panel = Node::Element {
            tag: "column".into(),
            positional: Vec::new(),
            attrs,
            children: panel_children,
            span,
            instance: 0,
        };
        vec![Node::Each {
            tag: 0,
            var: ROUTE_TAB_VAR.into(),
            index: None,
            list: Expr::Member(
                Box::new(Expr::Ident(routes.slot.clone(), span)),
                "tabs".into(),
                span,
            ),
            key: Expr::Member(
                Box::new(Expr::Ident(ROUTE_TAB_VAR.into(), span)),
                "name".into(),
                span,
            ),
            body: vec![panel],
            span,
        }]
    } else {
        let mut nodes = Vec::with_capacity(1 + empty_nodes.len());
        nodes.push(Node::Each {
            tag: 0,
            var: ROUTE_ENTRY_VAR.into(),
            index,
            list: stack,
            key,
            body: arms,
            span,
        });
        nodes.extend(empty_nodes);
        nodes
    };
    if settled_guards {
        result.push(build_pending_outlet_node(routes, span));
    }
    result
}

const VISIT_INDEX: &str = "@visitIndex";

fn required(file: &File, c: &Component, input: &crate::Param) -> bool {
    let action = input.ty.as_ref().is_some_and(super::is_action);
    // An outlet gives this input to every page.
    input.name != super::visit_visible::VISIT_VISIBLE_INPUT
        && file.prop_default(&c.name, &input.name).is_none()
        && !file.components[0]
            .provides
            .iter()
            .any(|b| b.name == input.name && (action || !file.is_preview_fallback(b)))
}

/// A nearer provider closes the search for this name on its branch.
fn needs_input(file: &File, screen: &Component, name: &str) -> bool {
    let drawing = std::cell::LazyCell::new(|| file.child_renderers());
    let mut work = vec![screen];
    let mut seen = BTreeSet::new();
    while let Some(c) = work.pop() {
        if !seen.insert(&c.name) {
            continue;
        }
        if c.injects
            .iter()
            .any(|p| p.name == name && required(file, c, p))
        {
            return true;
        }
        if c.provides.iter().any(|b| b.name == name) {
            continue;
        }
        let mut pending: Vec<_> = c.view.iter().collect();
        while let Some(node) = pending.pop() {
            let Node::Use {
                name: callee,
                children,
                ..
            } = node
            else {
                pending.extend(node.child_lists().flatten());
                continue;
            };
            if let Some(child) = file.components.iter().find(|c| c.name == *callee) {
                work.push(child);
                // Fills keep the caller's providers plus the slot's explicit bindings.
                if !children.is_empty() && !child.exposes.iter().any(|b| b.name == name) {
                    pending.extend(children.iter().filter(|n| {
                        matches!(n, Node::Section { .. }) || drawing.contains(callee.as_str())
                    }));
                }
            }
        }
    }
    false
}

/// A required input unsatisfied at the outlet can come from its declared parent.
pub fn providing_parent(file: &File, routes: &RoutesDecl, row: &RouteDecl) -> Option<usize> {
    let component = |row: &RouteDecl| {
        let name = row.component.as_ref()?;
        file.components.iter().find(|c| c.name == *name)
    };
    let parent = row.parent?;
    let child = component(row)?;
    let provider = component(&routes.rows[parent])?;
    // The provider must also be able to initialize a draft on direct entry.
    if provider.provides.is_empty() || provider.injects.iter().any(|p| required(file, provider, p))
    {
        return None;
    }
    let enclosing = routes.rows[parent]
        .parent
        .and_then(|p| component(&routes.rows[p]));
    if enclosing.is_some_and(|c| {
        c.provides
            .iter()
            .any(|b| needs_input(file, provider, &b.name))
    }) {
        return None;
    }
    provider
        .provides
        .iter()
        .any(|b| needs_input(file, child, &b.name))
        .then_some(parent)
}

pub(super) const ROUTE_GROUP: &str = "@routeGroup";

fn position(delta: Expr, span: Span) -> Expr {
    Expr::Binary(
        BinOp::Add,
        Box::new(Expr::Ident(VISIT_INDEX.into(), span)),
        Box::new(delta),
        span,
    )
}

/// Push and replace can bypass the declared parent. Give such a visit
/// fresh bindings instead of reaching past another page for a draft.
fn detached(parent: &RouteDecl, stack: &Expr, span: Span) -> Expr {
    let previous = Expr::Call(
        "at".into(),
        vec![stack.clone(), position(Expr::Number(-1., span), span)],
        span,
    );
    let wrong = Expr::Match {
        subject: Box::new(previous),
        var: "@previous".into(),
        some: Box::new(Expr::Binary(
            BinOp::Ne,
            Box::new(Expr::Member(
                Box::new(Expr::Ident("@previous".into(), span)),
                "name".into(),
                span,
            )),
            Box::new(Expr::Str(parent.name.clone(), span)),
            span,
        )),
        none: Box::new(Expr::Bool(true, span)),
        span,
    };
    let first = Expr::Binary(
        BinOp::Eq,
        Box::new(Expr::Ident(VISIT_INDEX.into(), span)),
        Box::new(Expr::Number(0., span)),
        span,
    );
    Expr::Binary(BinOp::Or, Box::new(first), Box::new(wrong), span)
}

fn build_route_arms(
    file: &File,
    routes: &RoutesDecl,
    settled_guards: bool,
    stack: &Expr,
) -> (Vec<Node>, Option<String>) {
    let mut children: Vec<Vec<(&RouteDecl, Node)>> = vec![Vec::new(); routes.rows.len()];
    let mut arms = Vec::new();
    let mut index = None;
    for (i, row) in routes.rows.iter().enumerate().rev() {
        let Some(comp_name) = &row.component else {
            continue;
        };
        let span = row.span;
        let when = |cond, page| Node::When {
            tag: 0,
            cond,
            then: vec![page],
            otherwise: Vec::new(),
            span,
        };
        let mut cond = entry_is(row);
        let mut entries = std::mem::take(&mut children[i]);
        let mut page = Node::Use {
            name: comp_name.clone(),
            args: route_component_args(file, row, comp_name, &entries),
            children: Vec::new(),
            span,
        };
        // Each screen asks its guards about its own entry, including inherited guards.
        if let Some(drawn) = not_refused(file, routes, row, ROUTE_ENTRY_VAR) {
            page = when(drawn, page);
        }
        if !entries.is_empty() {
            // Expand each screen once. A parent presents the next visit.
            // A child without its parent presents itself in a fresh scope.
            index = Some(VISIT_INDEX.to_owned());
            entries.reverse();
            let either = |a, b| Expr::Binary(BinOp::Or, Box::new(a), Box::new(b), span);
            let child = entries
                .iter()
                .map(|(r, _)| entry_is(r))
                .reduce(either)
                .unwrap();
            let detached = Expr::Binary(
                BinOp::And,
                Box::new(child),
                Box::new(detached(row, stack, span)),
                span,
            );
            let at = |offset: f64| {
                position(
                    Expr::Ternary(
                        Box::new(cond.clone()),
                        Box::new(Expr::Number(offset + 1., span)),
                        Box::new(Expr::Number(offset, span)),
                        span,
                    ),
                    span,
                )
            };
            let next = Node::Each {
                tag: 0,
                var: ROUTE_ENTRY_VAR.into(),
                index: None,
                list: Expr::Call("slice".into(), vec![stack.clone(), at(0.), at(1.)], span),
                key: stack_key_expr(file, routes, span),
                body: entries.into_iter().map(|(_, arm)| arm).collect(),
                span,
            };
            page = Node::Use {
                name: ROUTE_GROUP.into(),
                args: Vec::new(),
                children: vec![when(cond.clone(), page), next],
                span,
            };
            cond = either(cond, detached);
        }
        if settled_guards {
            cond = Expr::Binary(
                BinOp::And,
                Box::new(cond),
                Box::new(not_route_hold(span)),
                span,
            );
        }
        let arm = when(cond, page);
        if let Some(p) = providing_parent(file, routes, row) {
            children[p].push((row, arm));
        } else {
            arms.push(arm);
        }
    }
    arms.reverse();
    (arms, index)
}

fn entry_is(row: &RouteDecl) -> Expr {
    let span = row.span;
    Expr::Binary(
        BinOp::Eq,
        Box::new(Expr::Member(
            Box::new(Expr::Ident(ROUTE_ENTRY_VAR.into(), span)),
            "name".into(),
            span,
        )),
        Box::new(Expr::Str(row.name.clone(), span)),
        span,
    )
}

fn decode_typed_route_value(
    raw: Expr,
    param: crate::RouteParam<'_>,
    prop_ty: Option<&TypeExpr>,
    span: Span,
) -> Expr {
    use crate::RouteParamKindAst;
    let carrier = match prop_ty {
        Some(TypeExpr::Named(name, _)) => name.as_str(),
        Some(TypeExpr::Id(_, IdCarrier::Number, _)) => "number",
        Some(TypeExpr::Id(_, IdCarrier::String, _)) => "string",
        _ => return raw,
    };
    let default_value = param.default_value;
    match (param.kind, carrier) {
        (RouteParamKindAst::SafeUint | RouteParamKindAst::SafeInt, "number") => {
            let fallback: f64 = default_value
                .and_then(|d| d.parse::<f64>().ok())
                .unwrap_or(0.0);
            let parsed = Expr::Call("parseNumber".into(), vec![raw], span);
            Expr::Match {
                subject: Box::new(parsed),
                var: "@n".into(),
                some: Box::new(Expr::Ident("@n".into(), span)),
                none: Box::new(Expr::Number(fallback, span)),
                span,
            }
        }
        (RouteParamKindAst::Bool, "bool") => {
            if default_value == Some("true") {
                Expr::Binary(
                    BinOp::Ne,
                    Box::new(raw),
                    Box::new(Expr::Str("false".into(), span)),
                    span,
                )
            } else {
                Expr::Binary(
                    BinOp::Eq,
                    Box::new(raw),
                    Box::new(Expr::Str("true".into(), span)),
                    span,
                )
            }
        }
        (_, "string") => {
            if let Some(def) = default_value.filter(|s| !s.is_empty()) {
                let is_empty = Expr::Call("isEmpty".into(), vec![raw.clone()], span);
                return Expr::Ternary(
                    Box::new(is_empty),
                    Box::new(Expr::Str(def.to_owned(), span)),
                    Box::new(raw),
                    span,
                );
            }
            raw
        }
        _ => raw,
    }
}

/// The child name as written in a relative `path()` call.
pub fn relative_path(args: &[Expr]) -> Option<&str> {
    match args.first()? {
        Expr::Str(key, _) if key.starts_with("./") => Some(key),
        _ => None,
    }
}

/// Bind a child path like a partially applied action. The view reads the
/// visit directly. A lifted action captures only the parameters it uses.
pub(super) fn bind_child_paths(
    routes: &RoutesDecl,
    index: usize,
    entry: &str,
    instance: u32,
    view: &mut std::collections::BTreeMap<String, Expr>,
    actions: &mut Vec<(String, Expr)>,
    captures: &mut Vec<(crate::Param, Expr, String)>,
) {
    use crate::RouteParamKindAst::*;
    let row = &routes.rows[index];
    let children = routes
        .rows
        .iter()
        .filter(|r| r.mount.is_some() && r.parent == Some(index));
    if children.clone().next().is_none() {
        return;
    }
    let span = row.span;
    let entry = Expr::Ident(entry.into(), span);
    let params = Expr::Member(Box::new(entry), "params".into(), span);
    let mut values = Vec::new();
    let mut held = Vec::new();
    for name in row.pattern.split('/').filter_map(|s| s.strip_prefix(':')) {
        let param = row.param(name).expect("path capture");
        let carrier = match param.kind {
            SafeInt | SafeUint => "number",
            Bool => "bool",
            Text | Enum(_) => "string",
        };
        let ty = TypeExpr::Named(carrier.into(), span);
        let raw = Expr::Member(Box::new(params.clone()), name.into(), span);
        let value = decode_typed_route_value(raw, param, Some(&ty), span);
        let hidden = format!("@capture:{instance}:path:{name}");
        let binding = crate::Param {
            name: hidden.clone(),
            ty: Some(ty),
            span,
        };
        captures.push((binding, value.clone(), String::new()));
        values.push(value);
        held.push(Expr::Ident(hidden, span));
    }
    for child in children {
        let key = format!("./{}", child.name.rsplit('.').next().unwrap());
        let path = |args: &[Expr]| {
            let mut prefix = vec![Expr::Str(child.name.clone(), span)];
            prefix.extend_from_slice(args);
            Expr::Call("path".into(), prefix, span)
        };
        view.insert(key.clone(), path(&values));
        actions.push((key, path(&held)));
    }
}

fn route_component_args(
    file: &File,
    row: &RouteDecl,
    comp_name: &str,
    children: &[(&RouteDecl, Node)],
) -> Vec<Attr> {
    let span = row.span;
    let Some(comp) = file.components.iter().find(|c| c.name == comp_name) else {
        return Vec::new();
    };
    let entry = || Expr::Ident(ROUTE_ENTRY_VAR.into(), span);
    let field = |name: &str| Expr::Member(Box::new(entry()), name.into(), span);
    let mut args = Vec::new();
    for prop in &comp.props {
        let value = if let Some(param) = row.param(&prop.name) {
            let raw = if param.is_query {
                Expr::Call(
                    "searchParam".into(),
                    vec![entry(), Expr::Str(prop.name.clone(), span)],
                    span,
                )
            } else {
                Expr::Member(Box::new(field("params")), prop.name.clone(), span)
            };
            // Only matching path captures belong to both routes. The
            // query belongs to the visit that supplied it.
            let accepts = |child: &&(&RouteDecl, Node)| {
                !param.is_query
                    && child
                        .0
                        .param(&prop.name)
                        .is_some_and(|p| p.kind == param.kind)
            };
            let raw = if children.iter().filter(accepts).count() < children.len() {
                let allowed =
                    children
                        .iter()
                        .filter(accepts)
                        .fold(entry_is(row), |cond, (r, _)| {
                            Expr::Binary(BinOp::Or, Box::new(cond), Box::new(entry_is(r)), span)
                        });
                Expr::Ternary(
                    Box::new(allowed),
                    Box::new(raw),
                    Box::new(Expr::Str(String::new(), span)),
                    span,
                )
            } else {
                raw
            };
            decode_typed_route_value(raw, param, prop.ty.as_ref(), span)
        } else {
            match prop.name.as_str() {
                "url" => field("url"),
                "entry" => entry(),
                "visitId" => Expr::Template(vec![TemplatePart::Expr(field("id"))], span),
                _ => continue,
            }
        };
        // Apply the ID type only after decoding the carrier and its default.
        let value = match &prop.ty {
            Some(TypeExpr::Id(entity, carrier, _)) => Expr::ParseId {
                entity: entity.clone(),
                carrier: *carrier,
                expr: Box::new(value),
                span,
            },
            _ => value,
        };
        args.push(Attr {
            name: prop.name.clone(),
            value,
            span,
            written: false,
        });
    }
    args
}

/// A keyed pane can request a split, sheet or inspector (LLP 1263.002 D1, LLP 1263.001 D1).
/// Resolve it before checking route depth, child presentations and width bounds.
pub(crate) fn normalize_stack_splits(file: &mut File) {
    let (Some(routes), Some(root)) = (&mut file.routes, file.components.first_mut()) else {
        return;
    };
    let [Node::Element {
        tag,
        attrs,
        children,
        ..
    }] = root.view.as_mut_slice()
    else {
        return;
    };
    if !attrs.iter().any(|a| a.name == "navigationKey") {
        return;
    }
    let allow_split = tag == "main" && attrs.iter().any(|a| a.name == "navigationBack");
    normalize_stacks(routes, children, None, allow_split);
    if routes.rows.iter().any(|r| r.tab) {
        normalize_tab_panels(routes, children, None);
    }
}

// Only a tab from this router can supply a panel's stack. Stop at a
// keyed screen so its local tabs cannot declare a route presentation.
fn normalize_tab_panels(routes: &mut RoutesDecl, nodes: &mut [Node], tab: Option<&str>) {
    for node in nodes {
        match node {
            Node::Each {
                var, list, body, ..
            } if member_of(list, &routes.slot, "tabs") => {
                normalize_tab_panels(routes, body, Some(var));
            }
            Node::Element { attrs, .. } if attrs.iter().any(|a| a.name == "navigationKey") => {}
            Node::Element {
                attrs, children, ..
            } if tab.is_some()
                && attrs.iter().any(|a| {
                    a.name == "role" && matches!(&a.value, Expr::Str(s, _) if s == "tabpanel")
                }) =>
            {
                normalize_stacks(routes, children, tab, false)
            }
            Node::Use { .. } => {}
            _ => {
                for (children, binds) in node.scoped_child_lists_mut() {
                    if !binds.contains(&routes.slot) && !tab.is_some_and(|t| binds.contains(t)) {
                        normalize_tab_panels(routes, children, tab);
                    }
                }
            }
        }
    }
}

fn normalize_stacks(
    routes: &mut RoutesDecl,
    nodes: &mut [Node],
    tab: Option<&str>,
    allow_split: bool,
) {
    for node in nodes {
        let Node::Each {
            var,
            list,
            key,
            body,
            ..
        } = node
        else {
            continue;
        };
        let stack = match tab {
            Some(tab) => member_of(list, tab, "stack"),
            None => matches!(list, Expr::Call(..)) && is_stack_list(list, &routes.slot),
        };
        if stack && member_of(key, var, "id") {
            normalize_arms(routes, var, body, allow_split);
        }
    }
}

fn normalize_arms(routes: &mut RoutesDecl, var: &str, body: &mut [Node], allow_split: bool) {
    for arm in body {
        let mut branch = Some(arm);
        while let Some(Node::When {
            cond,
            then,
            otherwise,
            ..
        }) = branch
        {
            // Each `elif` is the sole node of the preceding else arm.
            branch = match otherwise.as_mut_slice() {
                [next] => Some(next),
                _ => None,
            };
            let Some((name, entry)) = entry_route(cond) else {
                continue;
            };
            if entry != var {
                continue;
            }
            let Some(route) = routes.rows.iter_mut().find(|r| r.name == name) else {
                continue;
            };
            if route.parent.is_none() {
                if !allow_split {
                    continue;
                }
                if let [Node::Element { attrs, .. }] = then.as_mut_slice() {
                    if let Some(index) = keyed_split(attrs, var) {
                        route.split = true;
                        attrs.remove(index);
                    }
                }
                continue;
            }
            // An item lookup can wrap the pane in a keyed loop. It may not
            // shadow the entry that supplies the pane's navigation key.
            let pane = match then.as_mut_slice() {
                [Node::Each {
                    var: local,
                    index,
                    body,
                    ..
                }] if local != var && index.as_deref() != Some(var) => body.as_mut_slice(),
                nodes => nodes,
            };
            let [Node::Element { attrs, .. }] = pane else {
                continue;
            };
            if !matches!(
                route.presentation.as_deref(),
                None | Some("modal" | "inspector")
            ) || !attrs.iter().any(|a| {
                a.name == "navigationPresentation"
                    && matches!(&a.value, Expr::Str(v, _) if v == "modal")
            }) || !keyed_pane(attrs, var)
            {
                continue;
            }
            if let Some(index) = attrs.iter().position(|a| a.name == "navigationInspector") {
                if matches!(attrs[index].value, Expr::Bool(true, _)) {
                    route.presentation = Some("inspector".into());
                    attrs.remove(index);
                }
            } else if route.presentation.is_none() {
                route.presentation = Some("modal".into());
            }
        }
    }
}

fn member_of(expr: &Expr, object: &str, name: &str) -> bool {
    matches!(expr, Expr::Member(base, field, _) if field == name
        && matches!(base.as_ref(), Expr::Ident(var, _) if var == object))
}

fn keyed_split(attrs: &[Attr], entry: &str) -> Option<usize> {
    let mut splits = attrs
        .iter()
        .enumerate()
        .filter(|(_, a)| a.name == "navigationSplit");
    let (index, attr) = splits.next()?;
    if !matches!(&attr.value, Expr::Str(s, _) if s == "split") || splits.next().is_some() {
        return None;
    }
    keyed_pane(attrs, entry).then_some(index)
}

fn keyed_pane(attrs: &[Attr], entry: &str) -> bool {
    attrs
        .iter()
        .find(|a| a.name == "navigationKey")
        .is_some_and(|a| {
            matches!(&a.value, Expr::Template(parts, _)
            if matches!(parts.as_slice(), [TemplatePart::Expr(e)] if member_of(e, entry, "id")))
        })
}

/// If `cond` is `<var>.name == "<route>"` (optionally gated by `and not @route_hold`)
/// for a synthesized outlet entry variable (`@e` or `@e#N`), return `Some((route, var))`.
pub(super) fn route_arm_match(cond: &Expr) -> Option<(String, String)> {
    let inner = match cond {
        Expr::Binary(BinOp::And, l, r, _)
            if matches!(
                r.as_ref(),
                Expr::Unary(UnOp::Not, id, _) if matches!(id.as_ref(), Expr::Ident(n, _) if n == ROUTE_HOLD_SLOT)
            ) =>
        {
            l.as_ref()
        }
        other => other,
    };
    // A group starts with the provider's route and also owns detached children.
    let inner = match inner {
        Expr::Binary(BinOp::Or, parent, ..) => parent.as_ref(),
        other => other,
    };
    entry_route(inner).filter(|(_, var)| is_outlet_entry(var))
}

/// Whether `var` is the loop variable of an expanded `outlet`, renamed or not.
pub(super) fn is_outlet_entry(var: &str) -> bool {
    let rest = var.strip_prefix(ROUTE_ENTRY_VAR);
    rest.is_some_and(|rest| rest.is_empty() || rest.starts_with('#'))
}

fn entry_route(inner: &Expr) -> Option<(String, String)> {
    let check = |base: &Expr, field: &str, name: &str| {
        if field == "name" {
            if let Expr::Ident(var, _) = base {
                return Some((name.to_owned(), var.clone()));
            }
        }
        None
    };
    match inner {
        Expr::Binary(BinOp::Eq, l, r, _) => {
            if let (Expr::Member(base, field, _), Expr::Str(name, _)) = (&**l, &**r) {
                return check(base, field, name);
            }
            if let (Expr::Str(name, _), Expr::Member(base, field, _)) = (&**l, &**r) {
                return check(base, field, name);
            }
            None
        }
        _ => None,
    }
}

/// Keep the route operation in the ordinary expression checker. Only a
/// complete router assignment can attach a result to the committed visit.
pub fn result_call<'a>(
    body: &'a [crate::Stmt],
    slot: &str,
) -> Option<(crate::Stmt, &'a Expr, Option<&'a Expr>)> {
    use crate::Stmt;
    let [Stmt::Assign {
        target,
        expr: Expr::Call(name, args, at),
        span,
    }] = body
    else {
        return None;
    };
    let (Expr::NamedArg(key, value, _), positional) = args.split_last()? else {
        return None;
    };
    if target != slot
        || key != "result"
        || !matches!(positional.first(), Some(Expr::Ident(n, _)) if n == slot)
        || !matches!((name.as_str(), positional.len()), ("push", 2) | ("back", 1))
    {
        return None;
    }
    let assignment = Stmt::Assign {
        target: target.clone(),
        expr: Expr::Call(name.clone(), positional.to_vec(), *at),
        span: *span,
    };
    Some((assignment, value, positional.get(1)))
}

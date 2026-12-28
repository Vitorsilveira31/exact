//! The visits of a route as expressions, and what a resource of each visit reads.

use super::*;

/// A fixed subsection and its screen share one arm per visit. Walk substituted
/// expressions so a prop or a chain of derives cannot hide a different owner.
pub(in crate::inline) fn visit_inputs(
    root: &super::Component,
    owners: &[super::Owner],
    visits: &std::collections::BTreeMap<String, (super::Owner, String)>,
    errors: &mut Vec<super::SyntaxError>,
) -> Vec<(usize, usize, bool)> {
    use super::Owner;
    use std::collections::BTreeMap;
    if visits.is_empty() {
        return Vec::new();
    }
    let slots: BTreeMap<_, _> = root
        .states
        .iter()
        .enumerate()
        .map(|(i, s)| (s.name.as_str(), i))
        .collect();
    let settled: BTreeSet<_> = root
        .resources
        .iter()
        .map(|r| r.name.as_str())
        .chain(root.mutations.iter().map(|m| m.name.as_str()))
        .chain(root.derives.iter().map(|d| d.name.as_str()))
        .collect();
    let mut inputs = Vec::new();
    'request: for (resource, r) in root.resources.iter().enumerate() {
        let Some((owner, entry)) = visits.get(&r.name) else {
            continue;
        };
        let reads = r.request_reads();
        let mut pending: Vec<_> = reads.iter().map(|id| (id.clone(), None)).collect();
        let mut required = BTreeSet::new();
        while let Some((name, before)) = pending.pop() {
            let refuse = |why: &str| {
                let resource = r.name.split('#').next().unwrap();
                let input = name.split('#').next().unwrap();
                super::SyntaxError {
                    id: "syntax-child-request-state",
                    message: format!(
                        "Route resource `{resource}` cannot read `{input}` {why}. \
                         Pass a route parameter or move the source to the root."
                    ),
                    span: r.span,
                }
            };
            let Some(&slot) = slots.get(name.as_str()) else {
                if visits.contains_key(&name)
                    || (before.is_some() && settled.contains(name.as_str()))
                {
                    errors.push(refuse("before its input state initializes"));
                    continue 'request;
                }
                if name.contains('#') && name != *entry && !settled.contains(name.as_str()) {
                    errors.push(refuse("outside its visit"));
                    continue 'request;
                }
                continue;
            };
            if owners[slot] == Owner::Root {
                continue;
            }
            if owners[slot] != *owner || !matches!(owner, Owner::Arm { .. }) {
                errors.push(refuse("from another owner"));
                continue 'request;
            }
            if before.is_some_and(|i| slot >= i) {
                errors.push(refuse("before it initializes"));
                continue 'request;
            }
            if required.insert(slot) {
                let mut init = BTreeSet::new();
                collect_expr_idents(&root.states[slot].expr, &mut BTreeSet::new(), &mut init);
                pending.extend(init.into_iter().map(|id| (id, Some(slot))));
            }
        }
        inputs.extend(
            required
                .into_iter()
                .map(|slot| (resource, slot, !reads.contains(&root.states[slot].name))),
        );
    }
    inputs
}

/// List of all active `Entry` visits currently on route `route_name`.
/// When `file` declares settled route guards, returns `[]` while `@route_hold` is true
/// so lifted visit-owned `resources.each` fire 0 protected requests during `Hold`
/// (`LLP 1212.001` D2).
pub(in crate::inline) fn route_visits_expr(
    file: &File,
    routes: &RoutesDecl,
    route_name: &str,
    span: Span,
) -> Expr {
    let tabbed = routes.rows.iter().any(|r| r.tab);
    let settled_guards = has_settled_route_guards(file);
    let all_entries = if tabbed {
        let tabs = Expr::Member(
            Box::new(Expr::Ident(routes.slot.clone(), span)),
            "tabs".into(),
            span,
        );
        let map_stacks = Expr::Call(
            "map".into(),
            vec![
                tabs,
                Expr::Arrow {
                    params: vec!["@rt".into()],
                    body: Box::new(Expr::Member(
                        Box::new(Expr::Ident("@rt".into(), span)),
                        "stack".into(),
                        span,
                    )),
                    span,
                },
            ],
            span,
        );
        Expr::Call("flat".into(), vec![map_stacks], span)
    } else {
        Expr::Call(
            "stack".into(),
            vec![Expr::Ident(routes.slot.clone(), span)],
            span,
        )
    };
    let name_eq = Expr::Binary(
        BinOp::Eq,
        Box::new(Expr::Member(
            Box::new(Expr::Ident("@re".into(), span)),
            "name".into(),
            span,
        )),
        Box::new(Expr::Str(route_name.into(), span)),
        span,
    );
    let pred = if settled_guards {
        Expr::Binary(
            BinOp::And,
            Box::new(not_route_hold(span)),
            Box::new(name_eq),
            span,
        )
    } else {
        name_eq
    };
    let row = routes.rows.iter().find(|row| row.name == route_name);
    let pred = match row.and_then(|row| not_refused(file, routes, row, "@re")) {
        Some(asked) => Expr::Binary(BinOp::And, Box::new(pred), Box::new(asked), span),
        None => pred,
    };
    Expr::Call(
        "filter".into(),
        vec![
            all_entries,
            Expr::Arrow {
                params: vec!["@re".into()],
                body: Box::new(pred),
                span,
            },
        ],
        span,
    )
}

/// Lookup expression selecting the single visit-owned member from lifted
/// `each` resource `lifted_name` whose visit id matches `visit_id_expr`.
pub(in crate::inline) fn route_resource_lookup_expr(
    visits: &Expr,
    lifted_name: &str,
    visit_id_expr: Expr,
    fallback: Expr,
    span: Span,
) -> Expr {
    let at_item = Expr::Call(
        "at".into(),
        vec![
            Expr::Ident(lifted_name.into(), span),
            Expr::Ident("@ri".into(), span),
        ],
        span,
    );
    let some_list = Expr::Match {
        subject: Box::new(at_item),
        var: "@val".into(),
        some: Box::new(Expr::List(vec![Expr::Ident("@val".into(), span)], span)),
        none: Box::new(Expr::List(Vec::new(), span)),
        span,
    };
    let eq_id = Expr::Binary(
        BinOp::Eq,
        Box::new(Expr::Member(
            Box::new(Expr::Ident("@rv".into(), span)),
            "id".into(),
            span,
        )),
        Box::new(visit_id_expr),
        span,
    );
    let mapped = Expr::Call(
        "map".into(),
        vec![
            visits.clone(),
            Expr::Arrow {
                params: vec!["@rv".into(), "@ri".into()],
                body: Box::new(Expr::Ternary(
                    Box::new(eq_id),
                    Box::new(some_list),
                    Box::new(Expr::List(Vec::new(), span)),
                    span,
                )),
                span,
            },
        ],
        span,
    );
    let flat = Expr::Call("flat".into(), vec![mapped], span);
    let first = Expr::Call("first".into(), vec![flat], span);
    Expr::Match {
        subject: Box::new(first),
        var: "@hit".into(),
        some: Box::new(Expr::Ident("@hit".into(), span)),
        none: Box::new(fallback),
        span,
    }
}

/// Construct the zero (or `else empty(...)` overridden) value expression for a
/// route-component resource shape.
pub(in crate::inline) fn zero_expr_for_type(
    ty: &TypeExpr,
    placeholder: Option<&Placeholder>,
    file: &File,
    span: Span,
) -> Expr {
    let mut visiting = BTreeSet::new();
    let overrides: Vec<&Expr> = placeholder
        .filter(|p| p.source == "empty")
        .map(|p| p.args.iter().collect())
        .unwrap_or_default();
    build_zero_expr(ty, &overrides, file, span, &mut visiting)
}

fn build_zero_expr(
    ty: &TypeExpr,
    overrides: &[&Expr],
    file: &File,
    span: Span,
    visiting: &mut BTreeSet<String>,
) -> Expr {
    match ty {
        TypeExpr::Named(name, _) => match name.as_str() {
            "number" => Expr::Number(0.0, span),
            "string" => Expr::Str(String::new(), span),
            "bool" => Expr::Bool(false, span),
            other => {
                if let Some(shape) = file.shapes.iter().find(|s| s.name == other) {
                    if !visiting.insert(other.to_owned()) {
                        return Expr::Ident("?".into(), span);
                    }
                    let mut args = Vec::with_capacity(shape.fields.len());
                    for field in &shape.fields {
                        let override_val = overrides.iter().find_map(|a| match a {
                            Expr::NamedArg(n, v, _) if n == &field.name => Some((**v).clone()),
                            _ => None,
                        });
                        let val = override_val.unwrap_or_else(|| {
                            build_zero_expr(&field.ty, &[], file, span, visiting)
                        });
                        args.push(Expr::NamedArg(field.name.clone(), Box::new(val), span));
                    }
                    visiting.remove(other);
                    Expr::Call(shape.name.clone(), args, span)
                } else if let Some(en) = file.enums.iter().find(|e| e.name == other) {
                    if let Some(first) = en.variants.first() {
                        let vargs = first
                            .fields
                            .iter()
                            .map(|f| build_zero_expr(&f.ty, &[], file, span, visiting))
                            .collect();
                        Expr::EnumVariant {
                            enum_name: en.name.clone(),
                            variant: first.name.clone(),
                            args: vargs,
                            span,
                        }
                    } else {
                        Expr::Str(String::new(), span)
                    }
                } else {
                    Expr::Str(String::new(), span)
                }
            }
        },
        TypeExpr::Enum(values, _) => Expr::Typed(
            Box::new(Expr::Str(values.first().cloned().unwrap_or_default(), span)),
            ty.clone(),
            span,
        ),
        TypeExpr::Id(entity, carrier, _) => Expr::ParseId {
            entity: entity.clone(),
            carrier: *carrier,
            expr: Box::new(match carrier {
                IdCarrier::Number => Expr::Number(0.0, span),
                IdCarrier::String => Expr::Str(String::new(), span),
            }),
            span,
        },
        TypeExpr::Option(_, _) => Expr::Typed(Box::new(Expr::None(span)), ty.clone(), span),
        TypeExpr::List(_, _) | TypeExpr::BoundedList(_, _, _) => {
            Expr::Typed(Box::new(Expr::List(Vec::new(), span)), ty.clone(), span)
        }
        TypeExpr::Action(_, _) | TypeExpr::Infer(_) => Expr::None(span),
    }
}

pub(in crate::inline) fn restoration_errors(file: &File) -> Vec<SyntaxError> {
    let mut errors = Vec::new();
    for row in file.routes.iter().flat_map(|routes| &routes.rows) {
        let mut fields = row.fields.iter().filter(|f| f.name == "restore");
        let Some(field) = fields.next() else { continue };
        let resource = row
            .component
            .as_ref()
            .and_then(|name| file.components.iter().find(|c| c.name == *name))
            .and_then(|c| {
                c.resources
                    .iter()
                    .find(|r| matches!(&field.value, Expr::Ident(n, _) if *n == r.name))
            });
        let reason = match resource {
            _ if fields.next().is_some() => "has multiple dependencies",
            None => "needs a resource declared on the route component",
            Some(r) if r.gate.is_some() || r.each.is_some() || r.pages.is_some() || r.keep => {
                "cannot wait on a gated, repeated, paginated or kept resource"
            }
            Some(r) => match file.modules.iter().find(|m| m.name == r.source) {
                Some(m) if m.live => "cannot wait on a live source",
                Some(m) if m.local_read => continue,
                _ => "requires an app module read without network grants",
            },
        };
        errors.push(SyntaxError {
            id: "syntax-route-restore",
            message: format!("`restore=` on route `{}` {reason}, so name one unconditional local lookup with `restore=position`.", row.name),
            span: field.span,
        });
    }
    errors
}

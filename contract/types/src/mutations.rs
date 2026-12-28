//! A mutation's declaration: what it refreshes, and what its handlers receive.

use super::{err, infer, ComponentTypes, Scope, Shapes, Sink, Ty, TypeError};
use contract_syntax::{Component, Expr, MutationDecl, MutationMode, Stmt};

/// Check mutation `m` of `c`.
pub(crate) fn check(c: &Component, m: &MutationDecl, sink: &mut Sink) {
    // @ref LLP 1172.013 E11 — the slot shows only the latest of a parallel
    // mutation's replies, so its `then` action takes each one.
    if let (MutationMode::Parallel, Some((then, span))) = (m.mode, &m.then) {
        let action = c.actions.iter().find(|a| &a.name == then);
        if action.is_some_and(|a| !(1..=2).contains(&a.params.len())) {
            let shown = contract_syntax::inline::calls::shown(then);
            sink.push(TypeError::new("type-parallel-then", format!(
                "`{}` is `parallel`, so it can skip a reply that another overtakes. Declare `action {shown}(reply)` to run once with each reply, or `action {shown}(reply, key)` when each send has `key=`",
                m.name
            ), *span));
        }
    }
    // @ref LLP 1054.000.000 D1 — what a send to this mutation refreshes.
    for (i, (name, span)) in m.refreshes.iter().enumerate() {
        if !c.resources.iter().any(|r| &r.name == name) {
            sink.push(TypeError::new(
                "type-refreshes-not-resource",
                format!("`{name}` is not a resource of this component. To refresh a root resource, declare the mutation in the root and pass the save action to the child."),
                *span,
            ));
        } else if m.refreshes[..i].iter().any(|(n, _)| n == name) {
            sink.push(TypeError::new(
                "type-refreshes-duplicate",
                format!("`{name}` is already named in `refreshes`"),
                *span,
            ));
        }
    }
}

pub(super) fn check_key(
    name: &str,
    key: &Expr,
    expected: &Ty,
    scope: &Scope,
    shapes: &Shapes,
) -> Result<Ty, TypeError> {
    let ty = infer(key, scope, shapes)?;
    if let (Ty::Unknown, Expr::Ident(n, _)) = (&ty, key) {
        if matches!(scope.lookup(n), Some((crate::Ref::Param(_), _))) {
            return crate::err_for_type(
                &ty,
                "type-cannot-infer",
                format!("Cannot infer the type of key `{n}` for `{name}`. Give the action parameter a type or call the action from a handler."),
                key.span(),
            );
        }
    }
    let ty = match ty {
        Ty::Enum(_) => Ty::String,
        ty @ (Ty::String | Ty::Number | Ty::Bool | Ty::Id(..)) => ty,
        other => return crate::err_for_type(&other, "type-send-key", format!("Use a string, number or bool as the key for `{name}`. This expression has type `{other}`."), key.span()),
    };
    if *expected != Ty::Unknown && expected != &ty {
        return err("type-send-key", format!("Use a `{expected}` key for `{name}` here as on its other sends. This key has type `{ty}`."), key.span());
    }
    Ok(ty)
}

pub(super) fn send_key(
    m: &MutationDecl,
    index: usize,
    stmt: &Stmt,
    ct: &mut ComponentTypes,
    scope: &Scope,
    shapes: &Shapes,
) -> Result<(), TypeError> {
    let name = &m.name;
    let expected = ct.send_keys.get(&index);
    if let Some(key) = stmt.send_key() {
        if m.mode != MutationMode::Parallel {
            return err(
                "type-send-key",
                format!("Declare `{name}` as `parallel` or remove `key=` from this send."),
                key.span(),
            );
        }
        let ty = check_key(name, key, expected.unwrap_or(&Ty::Unknown), scope, shapes)?;
        if expected != Some(&ty) {
            std::sync::Arc::make_mut(&mut ct.send_keys).insert(index, ty);
        }
    } else if expected.is_some() {
        return err(
            "type-send-key",
            format!("Supply `key=` on every send to `{name}`."),
            stmt.span(),
        );
    }
    Ok(())
}

/// Give the `then` action that takes a reply the type of that reply.
pub(super) fn bind_replies(
    c: &Component,
    ct: &mut ComponentTypes,
    names: &crate::calls::Handlers<'_>,
) {
    for (i, action) in receivers(c, names) {
        if let Some(param @ Ty::Unknown) = ct.actions[action].get_mut(0) {
            *param = ct.mutations[i].clone();
        }
    }
}

/// Each mutation whose `then` action has a parameter, with that action.
fn receivers<'a>(
    c: &'a Component,
    names: &'a crate::calls::Handlers<'_>,
) -> impl Iterator<Item = (usize, usize)> + 'a {
    c.mutations.iter().enumerate().filter_map(|(i, m)| {
        let (then, _) = m.then.as_ref()?;
        let action = *names.actions.get(then.as_str())?;
        (!c.actions[action].params.is_empty()).then_some((i, action))
    })
}

pub(super) fn bind_keys(
    c: &Component,
    ct: &mut ComponentTypes,
    names: &crate::calls::Handlers<'_>,
) {
    let failed = c.mutations.iter().enumerate().filter_map(|(i, m)| {
        let (name, _) = m.failed.as_ref()?;
        Some((i, *names.actions.get(name.as_str())?))
    });
    for (i, action) in failed.chain(receivers(c, names)) {
        let (Some(ty), Some(None)) = (
            ct.send_keys.get(&i),
            c.actions[action].params.get(1).map(|p| p.ty.as_ref()),
        ) else {
            continue;
        };
        ct.actions[action][1] = ty.clone();
    }
}

pub(super) fn check_handlers(
    c: &Component,
    ct: &ComponentTypes,
    names: &crate::calls::Handlers<'_>,
    sink: &mut Sink,
) {
    for (i, m) in c.mutations.iter().enumerate() {
        let Some((name, _)) = &m.failed else { continue };
        let Some(&action) = names.actions.get(name.as_str()) else {
            continue;
        };
        if !ct.send_keys.contains_key(&i) {
            if let Some(param) = c.actions[action].params.get(1) {
                sink.push(TypeError::new(
                    "type-send-key",
                    format!(
                        "Use `on failed(e)` or supply `key=` on every parallel send to `{}`.",
                        m.name
                    ),
                    param.span,
                ));
            }
        }
    }
    // The analyzer checks the action of any other mutation, which takes the reply alone.
    let parallel = |(i, _): &(usize, usize)| c.mutations[*i].mode == MutationMode::Parallel;
    for (i, action) in receivers(c, names).filter(parallel) {
        let name = &c.mutations[i].name;
        let params = &c.actions[action].params;
        let types = &ct.actions[action];
        let (reply, found) = (&ct.mutations[i], &types[0]);
        if found != reply {
            sink.push(TypeError::new(
                "type-parallel-then",
                format!("`{}` receives each reply to `{name}`, of type `{reply}`. This parameter has type `{found}`.", params[0].name),
                params[0].span,
            ));
        }
        let Some(param) = params.get(1) else { continue };
        match ct.send_keys.get(&i) {
            None => sink.push(TypeError::new(
                "type-send-key",
                format!("Remove `{}` or supply `key=` on every send to `{name}`.", param.name),
                param.span,
            )),
            Some(key) if key != &types[1] => sink.push(TypeError::new(
                "type-send-key",
                format!("`{}` receives the key of each send to `{name}`, of type `{key}`. This parameter has type `{}`.", param.name, types[1]),
                param.span,
            )),
            Some(_) => {}
        }
    }
}

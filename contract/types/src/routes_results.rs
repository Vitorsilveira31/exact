use super::*;
use contract_syntax::{inline::routes::result_call, RoutesDecl, Stmt};

pub(crate) fn declare(
    file: &File,
    routes: &RoutesDecl,
    shapes: &mut Shapes,
) -> Result<(), TypeError> {
    let mut receivers = BTreeMap::new();
    let mut returns = Vec::new();
    for c in &file.components {
        for a in &c.actions {
            let Some((_, value, path)) = result_call(&a.body, &routes.slot) else {
                continue;
            };
            let at = value.span();
            if !shapes.route_components.contains(&c.name) {
                return err(
                    "route-result",
                    "Use `result` in a route component or open a visit-local `dialog`.",
                    at,
                );
            }
            let Some(path) = path else {
                returns.push((&c.name, a.span, at));
                continue;
            };
            let screens = match path {
                Expr::Call(f, args, _) if f == "path" => match args.first() {
                    Some(Expr::Str(name, _)) => screens(routes, &c.name, name),
                    _ => None,
                },
                _ => None,
            };
            let Some(screens) = screens else {
                return err("route-result", "Push a named destination with a route component, as in `push(nav, path(\"pick\"), result=choose)`.", path.span());
            };
            let receiver = c
                .actions
                .iter()
                .find(|r| matches!(value, Expr::Ident(n, _) if *n == r.name));
            let local = |s: &Stmt| {
                matches!(s, Stmt::Assign { target, .. }
                if c.states.iter().any(|st| st.name == *target))
            };
            let Some(r) = receiver
                .filter(|r| r.params.len() == 1 && !r.body.is_empty() && r.body.iter().all(local))
            else {
                return err("route-result", "Name an action of this visit with one typed parameter that writes local state, such as `result=choose`.", at);
            };
            let Some(ty) = r.params[0].ty.as_ref() else {
                return err(
                    "route-result",
                    "Declare the result parameter type, as in `action choose(value: string)`.",
                    at,
                );
            };
            let ty = shapes.resolve(ty)?;
            for screen in screens {
                if receivers
                    .insert(screen, ty.clone())
                    .is_some_and(|other| other != ty)
                {
                    return err(
                        "route-result",
                        format!("Use the same result type for every push of `{screen}`."),
                        at,
                    );
                }
            }
        }
    }
    for (screen, action, at) in returns {
        let Some(ty) = receivers.get(screen) else {
            return err("route-result", format!("No push supplies a result action for `{screen}`. Add `result=choose` on push or use plain Back."), at);
        };
        shapes.route_returns.insert(action, ty.clone());
    }
    Ok(())
}

/// The components a destination can open. `./child` names one child for each route of `caller`.
fn screens<'a>(routes: &'a RoutesDecl, caller: &str, name: &str) -> Option<Vec<&'a String>> {
    let screen = |name: &str| {
        let row = routes.rows.iter().find(|r| r.name == name)?;
        row.component.as_ref()
    };
    let Some(child) = name.strip_prefix("./") else {
        return Some(vec![screen(name)?]);
    };
    routes
        .rows
        .iter()
        .filter(|r| r.component.as_deref() == Some(caller))
        .map(|r| screen(&format!("{}.{child}", r.name)))
        .collect()
}

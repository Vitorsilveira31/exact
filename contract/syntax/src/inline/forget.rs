//! `forget units` (LLP 1172.009 E7): the state's initial value again, and nothing in the store.
//!
//! The parser cannot see the state's declaration, which can stand below the action or in another
//! of the component's files. Expansion writes the two effects out as an assignment of the initial
//! value and a [`FORGET`] command that names the state.

use super::routes::collect_expr_idents;
use crate::ast::{Action, Component, Expr, File, Stmt};
use crate::parser::SyntaxError;
use crate::Span;
use std::collections::BTreeSet;

/// The command of a `forget` statement: its argument is the state's name as written, and after
/// expansion the name as a string. `@` cannot begin an authored name.
pub const FORGET: &str = "@forget";

/// The state and place of a `forget` that is not written out yet.
fn target(stmt: &Stmt) -> Option<(&str, Span)> {
    match stmt {
        Stmt::Command { name, args, .. } if name == FORGET => match args.as_slice() {
            [Expr::Ident(state, span)] => Some((state, *span)),
            _ => None,
        },
        _ => None,
    }
}

/// The file with every `forget` written out, or `None` when it has none.
pub(super) fn expand(file: &File) -> Result<Option<File>, Vec<SyntaxError>> {
    let mut out: Option<File> = None;
    let mut errors = Vec::new();
    for (ci, c) in file.components.iter().enumerate() {
        for (ai, action) in c.actions.iter().enumerate() {
            let pending =
                |name: &str, args: &[Expr]| name == FORGET && matches!(args, [Expr::Ident(..)]);
            if super::any_command(&action.body, &pending) {
                let mut body = action.body.clone();
                block(&mut body, c, action, &mut errors);
                let out = out.get_or_insert_with(|| file.clone());
                out.components[ci].actions[ai].body = body;
            }
        }
    }
    if errors.is_empty() {
        Ok(out)
    } else {
        Err(errors)
    }
}

fn block(body: &mut Vec<Stmt>, c: &Component, action: &Action, errors: &mut Vec<SyntaxError>) {
    let mut at = 0;
    while at < body.len() {
        if let Some((state, span)) = target(&body[at]) {
            match initial(state, span, c, action) {
                Ok(expr) => {
                    let target = state.to_owned();
                    let command = Stmt::Command {
                        name: FORGET.into(),
                        args: vec![Expr::Str(target.clone(), span)],
                        span,
                    };
                    let assign = Stmt::Assign { target, expr, span };
                    body.splice(at..=at, [assign, command]);
                    at += 1;
                }
                Err(error) => errors.push(error),
            }
        }
        for nested in blocks(&mut body[at]) {
            block(nested, c, action, errors);
        }
        at += 1;
    }
}

/// The statement lists inside `stmt`.
fn blocks(stmt: &mut Stmt) -> Vec<&mut Vec<Stmt>> {
    match stmt {
        Stmt::If {
            then, otherwise, ..
        } => vec![then, otherwise],
        Stmt::Match { some, none, .. } => vec![&mut some.1, none],
        Stmt::MatchArms { arms, .. } => arms.iter_mut().map(|arm| &mut arm.body).collect(),
        Stmt::Call { body, .. } => vec![body],
        _ => Vec::new(),
    }
}

/// The initial value of the kept `state`, which `action` can evaluate where it stands.
fn initial(state: &str, span: Span, c: &Component, action: &Action) -> Result<Expr, SyntaxError> {
    let refuse = |id, message| Err(SyntaxError { id, message, span });
    let Some(declared) = c.states.iter().find(|s| s.name == state) else {
        return refuse(
            "syntax-forget-target",
            format!("`forget` removes a kept value; `{}` declares no state `{state}`. Name a state that says `persist`", c.name),
        );
    };
    if !c.persists(state) {
        return refuse(
            "syntax-forget-target",
            format!(
                "`forget` removes a kept value; `{state}` is not kept. Assign its initial value"
            ),
        );
    }
    let mut read = BTreeSet::new();
    collect_expr_idents(&declared.expr, &mut BTreeSet::new(), &mut read);
    let mut bound: BTreeSet<_> = action.params.iter().map(|p| p.name.clone()).collect();
    names(&action.body, &mut bound);
    if let Some(name) = read.intersection(&bound).next() {
        return refuse(
            "syntax-forget-name",
            format!("the initial value of `{state}` reads `{name}`, which is another value in `{}`. Rename it in the action", action.name),
        );
    }
    Ok(declared.expr.clone())
}

/// The names that the statements of an action bind.
fn names(body: &[Stmt], out: &mut BTreeSet<String>) {
    for stmt in body {
        match stmt {
            Stmt::Let { name, .. } => {
                out.insert(name.clone());
            }
            Stmt::If {
                then, otherwise, ..
            } => {
                names(then, out);
                names(otherwise, out);
            }
            Stmt::Match { some, none, .. } => {
                out.insert(some.0.clone());
                names(&some.1, out);
                names(none, out);
            }
            Stmt::MatchArms { arms, .. } => {
                for arm in arms {
                    out.extend(arm.pattern.bindings().iter().cloned());
                    names(&arm.body, out);
                }
            }
            _ => {}
        }
    }
}

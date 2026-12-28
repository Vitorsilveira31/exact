//! `lower-shared-then`: several mutations run one action after `then`, and an `if` there asks
//! whose answer came. A mutation keeps its answer, so the first branch that was true once is
//! taken for every later answer.
//!
//! Only an `if` whose condition reads one of these mutations and nothing else is named, and
//! only before an `elif` for another. The action stays quiet when it sends one of the two
//! itself, when the app clears the first, and when the branch leaves the screen or writes a
//! state of another component, which can take this one away with its answers.

use super::{clock::visit_statements, launch::authored};
use crate::LowerError;
use contract_syntax::inline::routes::collect_expr_idents;
use contract_syntax::{Component, Expr, MutationDecl, Stmt};
use contract_types::Checked;
use std::collections::BTreeSet;

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let root = &checked.expanded.root;
    let router = checked.file.routes.as_ref().map(|r| &*r.slot);
    let mut said = BTreeSet::new();
    for action in &root.actions {
        let runs = |m: &&MutationDecl| {
            m.then
                .as_ref()
                .is_some_and(|(then, _)| *then == action.name)
        };
        let shared: BTreeSet<_> = root
            .mutations
            .iter()
            .filter(runs)
            .map(|m| &*m.name)
            .collect();
        if shared.len() < 2 {
            continue;
        }
        for (cond, then, otherwise) in branches(&action.body) {
            let Some(first) = answer(root, cond).filter(|m| shared.contains(m)) else {
                continue;
            };
            let mut later = branches(otherwise).into_iter();
            let Some(second) = later.find_map(|(cond, ..)| {
                answer(root, cond).filter(|m| *m != first && shared.contains(m))
            }) else {
                continue;
            };
            let asks = |s: &Stmt| matches!(s, Stmt::Send { target, .. } if target == first || target == second);
            let clears = |s: &Stmt| matches!(s, Stmt::Assign { target, .. } if target == first);
            let leaves = |s: &Stmt| matches!(s, Stmt::Assign { target, .. } if Some(&**target) == router || instance(target) != instance(first));
            if any(&action.body, &asks)
                || root.actions.iter().any(|a| any(&a.body, &clears))
                || any(then, &leaves)
                || !said.insert(cond.span())
            {
                continue;
            }
            let (name, first, second) = (authored(&action.name), authored(first), authored(second));
            out.push(LowerError {
                id: "lower-shared-then",
                message: format!(
                    "`{name}` runs after an answer to `{first}` and after one to `{second}`, and each keeps its last answer. Once this is true for `{first}`, a later answer to `{second}` takes this branch too. Write an action for each after `then`, and put what they share in a third action that both call"
                ),
                span: cond.span(),
            });
        }
    }
}

/// Each `if` that every run of `body` reaches with the ones in its `elif`s, and what follows
/// when the condition is false.
fn branches(body: &[Stmt]) -> Vec<(&Expr, &[Stmt], &[Stmt])> {
    let mut found = Vec::new();
    for s in body {
        match s {
            Stmt::Call { body, .. } => found.extend(branches(body)),
            Stmt::If {
                cond,
                then,
                otherwise,
                ..
            } => {
                found.push((cond, then, otherwise));
                if let [Stmt::If { .. }] = &otherwise[..] {
                    found.extend(branches(otherwise));
                }
            }
            _ => {}
        }
    }
    found
}

/// The one mutation whose answer decides `cond`, also through derives. `pending(m)` and
/// `failed(m)` change with each send.
fn answer<'a>(root: &'a Component, cond: &'a Expr) -> Option<&'a str> {
    let (mut reach, mut read) = (vec![cond], BTreeSet::new());
    while let Some(e) = reach.pop() {
        let changes = |e: &Expr| matches!(e, Expr::Call(call, ..) if matches!(&**call, "pending" | "failed" | "failure" | "current" | "performanceNow"));
        if e.walk().any(changes) {
            return None;
        }
        let mut idents = BTreeSet::new();
        collect_expr_idents(e, &mut BTreeSet::new(), &mut idents);
        for name in idents {
            match root.derives.iter().find(|d| d.name == name) {
                Some(derive) => reach.push(&derive.expr),
                None => {
                    read.insert(name);
                }
            }
        }
    }
    let name = read.pop_first().filter(|_| read.is_empty())?;
    let decl = root.mutations.iter().find(|m| m.name == name)?;
    Some(&decl.name)
}

/// What expansion adds to the names of one use of a component.
fn instance(name: &str) -> &str {
    name.find('#').map_or("", |at| &name[at..])
}

fn any(body: &[Stmt], is: &impl Fn(&Stmt) -> bool) -> bool {
    let mut found = false;
    visit_statements(body, &mut Vec::new(), &|_, _| (), &mut |s,
                                                              _: &[(
        String,
        (),
    )]| {
        found |= is(s);
    });
    found
}

//! `lower-unheard-failure`: a person presses a button, the request brings no answer, and
//! nothing says so. `then` runs only after a good answer, so a "could not" message there is
//! never shown, and a state that the action set for the request stays set.
//!
//! One warning names every such request of the app: to a declared `source`, with a `then`, sent
//! from a `press` or a `submit` or from the `then` of another. Any reading of the failure keeps
//! it quiet. A request that no person started has nobody to tell.

use super::{clock::visit_statements, first_page::exprs, launch::authored};
use crate::LowerError;
use contract_syntax::{Attr, BinOp, Component, Expr, MutationDecl, Node, Stmt, UnOp};
use contract_types::Checked;
use std::collections::{BTreeMap, BTreeSet};

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let root = &checked.expanded.root;
    let silent = |m: &&MutationDecl| m.then.is_some() && m.failed.is_none();
    let mut unheard: Vec<_> = root.mutations.iter().filter(silent).collect();
    unheard.retain(|m| !heard(root, &m.name));
    if unheard.is_empty() {
        return;
    }
    let sent = by_hand(checked);
    unheard.retain(|m| sent.contains(&*m.name));
    let Some(first) = unheard.first() else {
        return;
    };
    let mut names: Vec<_> = unheard.iter().map(|m| authored(&m.name)).collect();
    let mut said = BTreeSet::new();
    names.retain(|name| said.insert(*name));
    let (one, all) = (names[0], names.join("`, `"));
    out.push(LowerError {
        id: "lower-unheard-failure",
        message: format!(
            "nothing reads the failure of `{all}`. `then` runs only after a good answer, so after a lost connection the person who pressed hears nothing, and any state set for the request stays set. Add `on failed(e):` that says what happened and sets the state back, or show `failed({one})`"
        ),
        span: first.span,
    });
}

/// The mutations whose request to a declared source a press or a submit starts.
fn by_hand<'a>(checked: &'a Checked<'_>) -> BTreeSet<&'a str> {
    let root = &checked.expanded.root;
    let starts = |a: &&Attr| matches!(&*a.name, "press" | "submit");
    let mut next: Vec<&str> = Vec::new();
    for node in Node::walk(&root.view) {
        let Node::Element { attrs, .. } = node else {
            continue;
        };
        for e in attrs.iter().filter(starts).flat_map(|a| a.value.walk()) {
            if let Expr::Ident(name, _) | Expr::Call(name, ..) = e {
                next.push(name);
            }
        }
    }
    let actions: BTreeMap<_, _> = root.actions.iter().map(|a| (&*a.name, a)).collect();
    let (mut ran, mut sent) = (BTreeSet::new(), BTreeSet::new());
    while let Some(name) = next.pop() {
        let Some(action) = actions.get(name).filter(|_| ran.insert(name)) else {
            continue;
        };
        let mut send = |s: &'a Stmt, _: &[(String, ())]| {
            if let Stmt::Send { target, source, .. } = s {
                if checked.file.sources.iter().any(|s| s.name == *source) {
                    sent.insert(target.as_str());
                }
                let of = root.mutations.iter().filter(|m| m.name == *target);
                next.extend(of.filter_map(|m| m.then.as_ref()).map(|(then, _)| &**then));
            }
        };
        visit_statements(&action.body, &mut Vec::new(), &|_, _| (), &mut send);
    }
    sent
}

/// Whether anything reads that `name` failed. A view does so too with `!pending(name) && held`:
/// the wait is over and the answer did not clear `held`.
fn heard(root: &Component, name: &str) -> bool {
    let is = |e: &Expr| matches!(e, Expr::Ident(n, _) if n == name);
    let over = |e: &Expr| {
        matches!(e, Expr::Unary(UnOp::Not, e, _)
        if matches!(&**e, Expr::Call(call, args, _) if call == "pending" && args.iter().any(is)))
    };
    let mut heard = Node::walk(&root.view).any(|n| match n {
        Node::MatchArms {
            outcome: Some(o), ..
        } => o.name == name,
        Node::When {
            cond: e @ Expr::Binary(BinOp::And, ..),
            ..
        } => e.walk().any(over),
        _ => false,
    });
    exprs(root, &mut |e| {
        heard |= e.walk().any(|e| match e {
            Expr::Call(call, args, _) => {
                matches!(&**call, "failed" | "failure") && args.iter().any(is)
            }
            Expr::EnumMatch {
                outcome: Some(o), ..
            } => o.name == name,
            _ => false,
        });
    });
    heard
}

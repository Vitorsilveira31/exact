//! `lower-signed-out-answer`: a resource that is asked with what a sign-out clears keeps its last
//! answer after the sign-out, and shows it to the next person until the new one arrives. A `when`
//! that turns false drops the answer (LLP 1161.002 D2).
//!
//! A sign-out is an action that calls `reset` and sets a state, or a field of its record, to `""`
//! or `none`. The host clears a `{secret:}` that a header sends, so any `reset` can be the sign-out
//! of such a request. Only a declared `source` can be slow or fail. A list's requests and a page
//! sequence start again for new arguments. One warning names all resources with the same repair.

use super::{clock::visit_statements, launch::authored};
use crate::{header_secrets, LowerError};
use contract_syntax::{Expr, ResourceDecl, Stmt};
use contract_types::Checked;
use std::cmp::Reverse;
use std::collections::{BTreeMap, BTreeSet};

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let (file, root) = (checked.file, &checked.expanded.root);
    let Some(routes) = &file.routes else { return };
    let (mut clears, mut resets) = (Vec::new(), false);
    for action in &root.actions {
        let (mut sets, mut leaves) = (Vec::new(), false);
        let mut assign = |s: &Stmt, _: &[(String, ())]| {
            if let Stmt::Assign { target, expr, .. } = s {
                let reset = |e: &Expr| matches!(e, Expr::Call(name, ..) if name == "reset");
                leaves |= *target == routes.slot && expr.walk().any(reset);
                cleared(target.clone(), expr, &mut sets);
            }
        };
        visit_statements(&action.body, &mut Vec::new(), &|_, _| (), &mut assign);
        if leaves {
            resets = true;
            clears.extend(sets.into_iter().map(|set| (&action.name, set)));
        }
    }
    let derives = root.derives.iter().map(|d| (&*d.name, &d.expr));
    let derives: BTreeMap<_, _> = derives.collect();
    let source = |r: &ResourceDecl| file.sources.iter().find(|s| s.name == r.source);
    let open = |r: &&ResourceDecl| r.gate.is_none() && r.each.is_none() && r.pages.is_none();
    let open = root.resources.iter().filter(open);
    let open: Vec<_> = open.filter_map(|r| Some((r, source(r)?))).collect();
    if open.is_empty() {
        return;
    }
    let asked = |r: &ResourceDecl, state: &str| {
        let mut seen = BTreeSet::new();
        let mut read = |arg| reads(arg, state, &derives, &mut seen);
        r.args.iter().any(&mut read)
    };
    // A sign-out also clears a search or a place in a list. The person's own state is the one that
    // most requests read.
    clears.sort_by_cached_key(|(_, (state, _))| {
        Reverse(root.resources.iter().filter(|r| asked(r, state)).count())
    });
    let mut found = BTreeMap::new();
    for (r, source) in open {
        let clear = clears.iter().find(|(_, (state, _))| asked(r, state));
        let said = if let Some((action, (state, empty))) = clear {
            let (action, state) = (authored(action), authored(state));
            format!("The request reads `{state}`, which `{action}` clears. Add `when {state} != {empty}`")
        } else if let Some((secret, _)) = header_secrets(source).next().filter(|_| resets) {
            format!("The request sends the secret `{secret}`. Add a `when` that is false while nobody is signed in")
        } else {
            continue;
        };
        let (_, names) = found.entry(said).or_insert((r.span, Vec::new()));
        names.push(authored(&r.name));
    }
    for (said, (span, names)) in found {
        out.push(LowerError {
            id: "lower-signed-out-answer",
            message: format!(
                "after a sign-out the next person sees what `{}` loaded for the one who left, until a new answer arrives, or for good if that request fails. {said}, which removes the answer as soon as it is false",
                names.join("`, `")
            ),
            span,
        });
    }
}

/// The parts of `state` that `value` sets to nothing, each with how nothing is written.
fn cleared(state: String, value: &Expr, sets: &mut Vec<(String, &'static str)>) {
    match value {
        Expr::Str(text, _) if text.is_empty() => sets.push((state, "\"\"")),
        Expr::None(_) => sets.push((state, "none")),
        Expr::Typed(value, ..) => cleared(state, value, sets),
        Expr::RecordUpdate { fields, .. } | Expr::Call(_, fields, _) => {
            for field in fields {
                if let Expr::NamedArg(name, value, _) = field {
                    cleared(format!("{state}.{name}"), value, sets);
                }
            }
        }
        _ => {}
    }
}

/// Whether `e` reads `state` or a record around it, also through derives, each of which is `seen`
/// once.
fn reads<'a>(
    e: &'a Expr,
    state: &str,
    derives: &BTreeMap<&str, &'a Expr>,
    seen: &mut BTreeSet<&'a str>,
) -> bool {
    let holds = |path: &str| {
        let rest = state.strip_prefix(path);
        rest.is_some_and(|rest| rest.is_empty() || rest.starts_with('.'))
    };
    match e {
        Expr::Ident(name, _) => match derives.get(&**name) {
            Some(derive) => seen.insert(name) && reads(derive, state, derives, seen),
            None => holds(name),
        },
        Expr::Member(of, field, _) => match &**of {
            Expr::Ident(name, _) if !derives.contains_key(&**name) => {
                holds(&format!("{name}.{field}")) || *name == state
            }
            of => reads(of, state, derives, seen),
        },
        _ => e.operands().any(|e| reads(e, state, derives, seen)),
    }
}

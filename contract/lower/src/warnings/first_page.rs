//! `lower-first-page-only`: a declared source answers with a list and an optional `next`, the
//! token that asks for the rows after it. A resource that shows the list, takes no `pages` and
//! never reads `next` stops at the end of the first page, and nothing on the screen says so.
//!
//! A page of fewer than [`LONG`] rows is quiet. Its limit is mostly the length that was wanted,
//! as for the five latest. An answer handed on whole, to a component, a function or a `match`,
//! is quiet too: what takes it may read `next`.

use super::launch::authored;
use crate::theme::scan::stmts;
use crate::LowerError;
use contract_syntax::{Component, Expr, Field, File, Node, ResourceDecl, TypeExpr};
use contract_types::Checked;
use std::collections::BTreeSet;

/// The fewest rows of a page that stands for a long list.
const LONG: u32 = 50;

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let (file, root) = (checked.file, &checked.expanded.root);
    let mut said = BTreeSet::new();
    for of in root.resources.iter().filter(|r| r.pages.is_none()) {
        let Some(rows) = paged(file, of) else {
            continue;
        };
        let (mut shown, mut on) = (false, false);
        exprs(root, &mut |e| {
            read(e, &of.name, &mut |field| match field {
                Some("next") | None => on = true,
                Some(field) => shown |= field == rows,
            })
        });
        if shown && !on && said.insert(of.span) {
            let name = authored(&of.name);
            out.push(LowerError {
                id: "lower-first-page-only",
                message: format!(
                    "`{name}` holds only the first page of `{rows}`, and nothing reads `{name}.next`. When there are more rows, they are not shown and nothing says so. Load them with `pages`, or show that there are more when `{name}.next != none`"
                ),
                span: of.span,
            });
        }
    }
}

/// The long list beside an optional `next` in the answer of a declared source.
fn paged<'a>(file: &'a File, of: &ResourceDecl) -> Option<&'a str> {
    let source = file.sources.iter().find(|s| s.name == of.source)?;
    let TypeExpr::Named(answer, _) = &source.shape else {
        return None;
    };
    let fields = &file.shapes.iter().find(|s| s.name == *answer)?.fields;
    let next = |f: &Field| f.name == "next" && matches!(f.ty, TypeExpr::Option(..));
    let list = |ty: &TypeExpr| match ty {
        TypeExpr::List(..) => true,
        TypeExpr::BoundedList(_, most, _) => most.get() >= LONG,
        _ => false,
    };
    let rows = fields.iter().find(|f| match &f.ty {
        TypeExpr::Option(ty, _) => list(ty),
        ty => list(ty),
    })?;
    fields.iter().any(next).then_some(&rows.name)
}

/// The fields of `name` that `e` reads, and `None` where it hands the whole answer on.
fn read(e: &Expr, name: &str, found: &mut impl FnMut(Option<&str>)) {
    let is = |e: &Expr| matches!(e, Expr::Ident(n, _) if n == name);
    match e {
        Expr::Member(of, field, _) if is(of) => found(Some(field)),
        Expr::Call(call, args, _)
            if matches!(&**call, "current" | "pending" | "failed" | "failure")
                && args.iter().all(is) => {}
        e if is(e) => found(None),
        _ => e.operands().for_each(|e| read(e, name, found)),
    }
}

/// Every expression of the root.
pub(super) fn exprs(root: &Component, visit: &mut dyn FnMut(&Expr)) {
    root.bindings().for_each(|b| visit(&b.expr));
    for r in &root.resources {
        r.args.iter().chain(&r.gate).for_each(&mut *visit);
        r.each.iter().for_each(|each| visit(&each.list));
    }
    for t in &root.tasks {
        t.gate.iter().chain(&t.key).for_each(&mut *visit);
    }
    for a in &root.actions {
        stmts(&a.body, &mut |e| visit(e));
    }
    for node in Node::walk(&root.view) {
        node.exprs().for_each(&mut *visit);
    }
}

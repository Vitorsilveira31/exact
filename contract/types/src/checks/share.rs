//! `share(title=, text=, html=, url=, files=)` (LLP 1069.003 D1; LLP 1125 D12):
//! the Web Share API's member names, named only, at least one of `text`,
//! `url` and `files`; each a string but `files`, a list of strings. `html` is
//! a second version of `text`, which a receiver of plain text gets. A
//! literal file is an `app:/` path or an element's `"#id"`. Whether `url`
//! is absolute and whether the grants cover a path are the host's to
//! refuse: a value is not known here.

use super::{err, infer, Scope, Shapes, Ty, TypeError};
use contract_syntax::{Expr, Span};
use std::collections::BTreeSet;

pub(super) fn args(
    args: &[Expr],
    scope: &Scope,
    shapes: &Shapes,
    span: Span,
) -> Result<(), TypeError> {
    const NAMES: [&str; 5] = ["title", "text", "html", "url", "files"];
    let mut seen = BTreeSet::new();
    for arg in args {
        let Expr::NamedArg(name, value, at) = arg else {
            return err(
                "type-share-argument",
                "`share` takes named arguments: `share(title=…, text=…, url=…)`",
                arg.span(),
            );
        };
        if !NAMES.contains(&name.as_str()) {
            return err(
                "type-share-argument",
                format!(
                    "`share` has no argument `{name}`; it takes title=, text=, html=, url= and files="
                ),
                *at,
            );
        }
        if !seen.insert(name.as_str()) {
            return err(
                "type-share-argument",
                format!("`{name}=` is given twice"),
                *at,
            );
        }
        let t = infer(value, scope, shapes)?;
        if name == "files" {
            files(value, &t)?;
            continue;
        }
        if Ty::String.unify(&t).is_none() {
            return err(
                "type-share-argument",
                format!("`{name}=` is a string, not `{t}`"),
                value.span(),
            );
        }
    }
    if seen.contains("html") && !seen.contains("text") {
        return err(
            "type-share-argument",
            "`html=` needs `text=` beside it, for a receiver of plain text",
            span,
        );
    }
    if !seen.contains("text") && !seen.contains("url") && !seen.contains("files") {
        return err(
            "type-share-argument",
            "`share` needs `text=`, `url=` or `files=`",
            span,
        );
    }
    Ok(())
}

/// `files=`: a list of strings; a literal list shares something, and each
/// literal entry is an `app:/` path or an `"#id"` (LLP 1125 D12).
fn files(value: &Expr, t: &Ty) -> Result<(), TypeError> {
    if Ty::List(Box::new(Ty::String)).unify(t).is_none() {
        return err(
            "type-share-argument",
            format!(
                "`files=` is a list of strings, `app:/` paths and `\"#id\"` entries, not `{t}`"
            ),
            value.span(),
        );
    }
    let Expr::List(items, at) = value else {
        return Ok(());
    };
    if items.is_empty() {
        return err("type-share-argument", "`files=[]` shares nothing", *at);
    }
    for item in items {
        let Expr::Str(s, at) = item else { continue };
        let id = s.strip_prefix('#');
        if id.is_some_and(str::is_empty) || (id.is_none() && !s.starts_with("app:/")) {
            return err(
                "type-share-argument",
                format!("`files=` takes `app:/` paths and an element's `\"#id\"`, not \"{s}\""),
                *at,
            );
        }
    }
    Ok(())
}

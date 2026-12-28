//! URL commands report to the named element’s `change` (LLP 1258.001 D3).

use super::{err, infer, Scope, Shapes, Ty, TypeError};
use contract_syntax::{Expr, Span};

/// One or two strings, positional.
pub(super) fn args(
    name: &str,
    args: &[Expr],
    scope: &Scope,
    shapes: &Shapes,
    span: Span,
) -> Result<(), TypeError> {
    const USAGE: &str = "`openURL` takes the URL, then optionally the `id` of the element whose `change` hears `opened` or `failed`: `openURL(url)`, `openURL(url, \"opened\")`";
    let query = name == "canOpenURL";
    let usage = if query {
        "`canOpenURL` takes a URL and the id of the element whose `change` hears `available` or `unavailable`. Call `canOpenURL(url, \"link\")`."
    } else {
        USAGE
    };
    if args.len() < 1 + usize::from(query)
        || args.len() > 2
        || args.iter().any(|a| matches!(a, Expr::NamedArg(..)))
    {
        return err("type-open-url-argument", usage, span);
    }
    for arg in args {
        if Ty::String.unify(&infer(arg, scope, shapes)?).is_none() {
            return err("type-open-url-argument", usage, arg.span());
        }
    }
    Ok(())
}

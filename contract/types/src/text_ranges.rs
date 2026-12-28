//! `TextRange` and the send that takes it back (LLP 1258.001 D3.2).
use crate::{enums, err, infer, Scope, Shapes, Ty, TypeError};
use contract_syntax::{Expr, File, Span};
use exact_plan::{COMMIT_TEXT_RANGE, TEXT_RANGE, TEXT_RANGE_TEXT};

const RESULT: &str = "RangeResult";
/// How a commit can end, in the words the host answers.
const STATUSES: [&str; 6] = [
    "applied",
    "current",
    "stale",
    "composing",
    "readonly",
    "invalid",
];

/// An app's own type keeps its name. Such an app cannot use the built-in ranges.
pub(crate) fn declare(file: &File, shapes: &mut Shapes) {
    let own = |name: &str| {
        file.shapes.iter().any(|s| s.name == name) || file.enums.iter().any(|e| e.name == name)
    };
    if own(TEXT_RANGE) || own(RESULT) {
        return;
    }
    let range = vec![
        ("start".into(), Ty::Number),
        ("end".into(), Ty::Number),
        (TEXT_RANGE_TEXT.into(), Ty::String),
    ];
    shapes.map.insert(TEXT_RANGE.into(), range);
    let result = vec![
        ("status".into(), Ty::Enum(STATUSES.map(Into::into).into())),
        (
            "range".into(),
            Ty::Option(Box::new(Ty::Record(TEXT_RANGE.into()))),
        ),
    ];
    shapes.map.insert(RESULT.into(), result);
}

fn built_in(shapes: &Shapes) -> bool {
    let fields = shapes.map.get(TEXT_RANGE);
    fields.is_some_and(|f| f.iter().any(|(name, _)| name == TEXT_RANGE_TEXT))
}

/// The parameter types of `commitTextRange`, or `None` for another source.
pub(crate) fn send(
    source: &str,
    args: &[Expr],
    scope: &Scope,
    shapes: &Shapes,
    result: &Ty,
    span: Span,
) -> Result<Option<Vec<Ty>>, TypeError> {
    if source != COMMIT_TEXT_RANGE {
        return Ok(None);
    }
    if !built_in(shapes) {
        return err(
            "type-text-range",
            "`commitTextRange` uses the built-in types `TextRange` and `RangeResult`. Rename the app's own type of that name.",
            span,
        );
    }
    if *result != Ty::Record(RESULT.into()) {
        return err(
            "type-text-range",
            "`commitTextRange` answers a `RangeResult`: declare `mutation result as shape RangeResult`",
            span,
        );
    }
    let mut params = vec![
        Ty::Record(TEXT_RANGE.into()),
        Ty::Option(Box::new(Ty::String)),
    ];
    if args.len() == 4 {
        params.extend([Ty::Number, Ty::Number]);
    }
    for ((arg, want), usage) in args.iter().zip(&params).zip([
        "`range=` takes the `TextRange` that a field's `selectionchange` or a selection action gave",
        "`replacement=` takes the new text as `some(text)`, or `none` to only check the range",
        "`start=` takes a UTF-16 offset at or before the saved start",
        "`end=` takes a UTF-16 offset at or after the saved end",
    ]) {
        let ty = infer(arg, scope, shapes)?;
        if want.unify(&ty).is_none() || !enums::accepts_expr(want, arg, &ty, scope, shapes) {
            return err("type-text-range", format!("{usage}, not `{ty}`"), arg.span());
        }
    }
    Ok(Some(params))
}

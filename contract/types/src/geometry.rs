//! Geometry reads (LLP 1051.000 D1/D2): `frame(id)` and `measure(id)`
//! answer a `Geometry`, only inside an action, and `measure`'s id is a string
//! literal, so the runner can answer it before the action's body runs.
//! `elementFromPoint(x, y)` and `elementsFromPoint(x, y)` (LLP 1094 D10)
//! read the same boxes; `querySelectorAll` (LLP 1075.003 §9.1) reads the
//! mounted tree. `scrollMetrics(id)` reads one scroller, and `langOf(id)` the language
//! around an element. All are action reads.
//!
//! A derive or a view that read layout would feed layout back into the tree
//! it lays out, the loop LLP 1039 D5 declines. An action reads once, at the
//! event, and decides.

use super::{err, Scope, Shapes, Ty, TypeError};
use contract_syntax::{Expr, File, Span};
use exact_plan::Stdlib;

/// What `scrollMetrics` answers: the numbers of a `scroll` event, in its order.
const METRICS: &str = "ScrollMetrics";

/// What `graphemes` lists.
const GRAPHEME: &str = "Grapheme";

/// Whether the app declares a type of this name. That type stays, and the call that
/// answers the compiler's is refused.
fn declares(file: &File, name: &str) -> bool {
    (file.shapes.iter().map(|s| &s.name))
        .chain(file.enums.iter().map(|e| &e.name))
        .chain(file.data_decls().iter().map(|d| &d.name))
        .chain(file.names.vnext().iter().flat_map(|v| v.enum_vocabs.keys()))
        .any(|own| own == name)
}

/// Declare `Grapheme`, what `graphemes(text)` lists: a segment of `Intl.Segmenter`.
pub(super) fn declare_grapheme(file: &File, shapes: &mut Shapes) {
    if !declares(file, GRAPHEME) {
        let fields = [("segment", Ty::String), ("index", Ty::Number)];
        let fields = fields.map(|(name, ty)| (name.into(), ty));
        shapes.map.insert(GRAPHEME.into(), fields.into());
    }
}

/// The record both reads answer, in the order the runner builds it:
/// the border box, then whether it is provisional or unavailable.
pub(super) fn declare(file: &File, shapes: &mut Shapes) {
    shapes.map.insert(
        "Geometry".into(),
        vec![
            ("x".into(), Ty::Number),
            ("y".into(), Ty::Number),
            ("width".into(), Ty::Number),
            ("height".into(), Ty::Number),
            ("provisional".into(), Ty::Bool),
            ("unavailable".into(), Ty::Bool),
        ],
    );
    if declares(file, METRICS) {
        return;
    }
    let numbers = [
        "scrollLeft",
        "scrollTop",
        "scrollWidth",
        "scrollHeight",
        "clientWidth",
        "clientHeight",
    ];
    let fields = numbers.map(|name| (name.into(), Ty::Number));
    shapes.map.insert(METRICS.into(), fields.into());
}

/// Refuse a geometry read outside an action, and a computed id for `measure`.
pub(super) fn check_call(
    f: Stdlib,
    args: &[Expr],
    scope: &Scope,
    shapes: &Shapes,
    span: Span,
) -> Result<(), TypeError> {
    let own_type = |name| shapes.declared.contains(name) || !shapes.map.contains_key(name);
    let duplicate = |shape: &str| {
        err(
            "type-duplicate-shape",
            format!(
                "`{}` answers the compiler's shape `{shape}`; name the app's type another way",
                f.name()
            ),
            span,
        )
    };
    if f == Stdlib::Graphemes && own_type(GRAPHEME) {
        return duplicate(GRAPHEME);
    }
    if !matches!(
        f,
        Stdlib::Frame
            | Stdlib::RangeFrame
            | Stdlib::Measure
            | Stdlib::ElementFromPoint
            | Stdlib::ElementsFromPoint
            | Stdlib::QuerySelectorAll
            | Stdlib::ScrollMetrics
            | Stdlib::LangOf
    ) {
        return Ok(());
    }
    if f == Stdlib::ScrollMetrics && !scope.in_action() {
        return err(
            "type-geometry-outside-action",
            "`scrollMetrics` reads a scroller, which only an action may do. Read it in an action; use `scroll=` to follow the position",
            span,
        );
    }
    if f == Stdlib::ScrollMetrics && own_type(METRICS) {
        return duplicate(METRICS);
    }
    if f == Stdlib::LangOf && !scope.in_action() {
        return err(
            "type-geometry-outside-action",
            "`langOf` reads the elements on the screen, which only an action may do. Read it in an action and keep the answer in state",
            span,
        );
    }
    if !scope.in_action() {
        return err(
            "type-geometry-outside-action",
            format!(
                "`{}` reads layout, which only an action may do: a derive, a view or a `fn` that read it would feed layout back into the tree it lays out",
                f.name()
            ),
            span,
        );
    }
    if f == Stdlib::Measure {
        if let Some(arg) = args.first().filter(|a| !matches!(a, Expr::Str(..))) {
            return err(
                "type-measure-literal-id",
                "`measure`'s id is written as a string literal: the runner answers it before the action runs",
                arg.span(),
            );
        }
    }
    if f == Stdlib::QuerySelectorAll {
        if let Some(Expr::Str(selector, at)) = args.first() {
            if !data_selector(selector) {
                return err(
                    "type-data-selector",
                    "`querySelectorAll` accepts only `[data-word~=\"value\"]`",
                    *at,
                );
            }
        }
    }
    Ok(())
}

fn data_selector(selector: &str) -> bool {
    let Some(rest) = selector.strip_prefix("[data-") else {
        return false;
    };
    let Some((word, value)) = rest.split_once("~=\"") else {
        return false;
    };
    let Some(value) = value.strip_suffix("\"]") else {
        return false;
    };
    !word.is_empty()
        && word.split('-').all(|part| {
            let mut chars = part.chars();
            chars.next().is_some_and(|c| c.is_ascii_lowercase())
                && chars.all(|c| c.is_ascii_lowercase() || c.is_ascii_digit())
        })
        && !value.is_empty()
        && !value.chars().any(|c| matches!(c, '"' | '\\' | '\n' | '\r'))
}

//! Where a `TextRange` cannot come from (LLP 1258.001 D3.2).
use contract_syntax::{Action, Expr, File, Node, Span, TypeExpr};
use exact_plan::TEXT_RANGE;

/// An action receives every range, so its parameter shows the use of one.
fn parameter(action: &Action) -> Option<Span> {
    let param = action
        .params
        .iter()
        .find(|p| matches!(&p.ty, Some(TypeExpr::Named(name, _)) if name == TEXT_RANGE))?;
    Some(param.span)
}

pub(crate) fn refuse(file: &File, host: Option<&str>) -> Result<(), contract_lower::LowerError> {
    if file.shapes.iter().any(|s| s.name == TEXT_RANGE) {
        return Ok(());
    }
    let refused = |message: &str, span| {
        Err(contract_lower::LowerError {
            id: "lower-text-range",
            message: message.into(),
            span,
        })
    };
    let elsewhere = !matches!(host, None | Some("web" | "ios" | "macos"));
    for component in &file.components {
        let ranges = || {
            component
                .actions
                .iter()
                .filter_map(|a| Some((a, parameter(a)?)))
        };
        if let Some((_, span)) = ranges().next().filter(|_| elsewhere) {
            return refused(
                "`TextRange` requires the web, iOS or macOS, where the editor checks and undoes the edit. On this host take the `InputEvent` and write the field's whole value.",
                span,
            );
        }
        for node in Node::walk(&component.view) {
            let Node::Element { tag, attrs, .. } = node else {
                continue;
            };
            let kind = crate::lowered::word(attrs, "type");
            if tag != "input" || !kind.is_some_and(|k| k.eq_ignore_ascii_case("password")) {
                continue;
            }
            let taken = attrs.iter().find(|a| {
                let handler = match &a.value {
                    Expr::Ident(name, _) | Expr::Call(name, ..) => name,
                    _ => return false,
                };
                a.name == "selectionchange" && ranges().any(|(action, _)| action.name == *handler)
            });
            if let Some(attr) = taken {
                return refused(
                    "A password field gives no `TextRange`, because the range would lead back to the secret. Let the person edit the field.",
                    attr.span,
                );
            }
        }
    }
    Ok(())
}

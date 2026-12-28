/// Where a `scroll` opens: at the end of the one axis it scrolls along, `x`.
fn validate_scroll_start(
    expanded: &[contract_syntax::Attr],
    start: &contract_syntax::Attr,
) -> Result<(), crate::LowerError> {
    use contract_syntax::Expr;
    if !matches!(&start.value, Expr::Str(s, _) if matches!(s.as_str(), "start" | "end")) {
        return crate::err(
            "lower-attr-value",
            "`scroll-start` is `start` (the default) or `end` (the scroll opens at its trailing edge)",
            start.span,
        );
    }
    if !crate::overflow::Overflow::of(expanded, "scroll").clipped_horizontal() {
        return crate::err(
            "lower-scroll-start",
            "`scroll-start` on a `scroll` needs one that scrolls sideways only: write `overflow-x=\"scroll\" overflow-y=\"hidden\"`. A vertical transcript is a `list virtualized=true` (`contract vocab chat-thread`)",
            start.span,
        );
    }
    if let Some(offset) = expanded
        .iter()
        .find(|a| matches!(a.name.as_str(), "scrollLeft" | "scrollTop"))
    {
        return crate::err(
            "lower-scroll-start",
            format!(
                "`{}` and `scroll-start` both say where this scroll opens; keep one",
                offset.name
            ),
            offset.span,
        );
    }
    Ok(())
}

// A list's row-size estimate is the virtualized list's host policy (LLP 1010
// §6.5); the fixed-height windowed list it once also named is deleted (LLP
// 1070 stage 1), so a hint without `virtualized=true` says how to migrate.
pub(crate) fn validate_list(
    tag: &str,
    expanded: &[contract_syntax::Attr],
    span: contract_syntax::Span,
) -> Result<(), crate::LowerError> {
    use contract_syntax::Expr;
    let virtualized = tag == "list"
        && expanded
            .iter()
            .any(|a| a.name == "virtualized" && matches!(a.value, Expr::Bool(true, _)));
    // A virtualized list's first window, and where it opens (its value is
    // checked with the list's, `collection.rs`).
    for name in ["initial-item-count", "scroll-start"] {
        if let Some(a) = expanded.iter().find(|a| a.name == name && !virtualized) {
            if name == "scroll-start" && tag == "scroll" {
                validate_scroll_start(expanded, a)?;
                continue;
            }
            let why =
                format!("`{name}` is a virtualized list's; it goes on `list virtualized=true` (a chat's transcript: `contract vocab chat-thread`)");
            return crate::err("lower-list-virtualized", why, a.span);
        }
    }
    if let Some(count) = expanded.iter().find(|a| a.name == "initial-item-count") {
        if !matches!(count.value, Expr::Number(n, _) if n.fract() == 0.0 && (1.0..=64.0).contains(&n))
        {
            return crate::err(
                "lower-list-height",
                "`initial-item-count` is one literal whole number of rows, 1 to 64",
                count.span,
            );
        }
    }
    if let Some(fixed) = expanded.iter().find(|a| a.name == "item-height") {
        return crate::err(
            "lower-list-height",
            "`item-height` was the deleted windowed list's; write `virtualized=true estimated-item-height=N`, which measures every row",
            fixed.span,
        );
    }
    let Some(estimate) = expanded.iter().find(|a| {
        matches!(
            a.name.as_str(),
            "estimated-item-height" | "estimated-item-width"
        )
    }) else {
        return Ok(());
    };
    if tag != "list" {
        return crate::err(
            "lower-list-height",
            "row height hints belong on `list`",
            span,
        );
    }
    if !expanded
        .iter()
        .any(|a| a.name == "virtualized" && matches!(a.value, Expr::Bool(true, _)))
    {
        return crate::err(
            "lower-list-virtualized",
            format!("`{}` is a virtualized list's estimate; add `virtualized=true` (the windowed list without it is deleted)", estimate.name),
            estimate.span,
        );
    }
    // A computed estimate is read again as it changes (LLP 1070); a literal one is positive.
    let positive = match (
        crate::values::numeric_literal(&estimate.value),
        &estimate.value,
    ) {
        (Some(n), _) => n.is_finite() && n > 0.0,
        (None, Expr::Str(..) | Expr::Bool(..)) => false,
        _ => true,
    };
    if !positive {
        return crate::err(
            "lower-list-height",
            format!(
                "virtualized lists accept one positive `{}`, a literal or a computed number",
                estimate.name
            ),
            estimate.span,
        );
    }
    Ok(())
}

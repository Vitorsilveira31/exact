//! Axis edits and the modes left at the end of a transaction.
use super::{refuse, step, Op};
use crate::syntax::{Axis, Design};
use crate::{Diagnostic, Vocab};

/// Axis operations depend only on the axes. Replay just those operations
/// once for a mixed transaction. If an operation is malformed, let the
/// normal pass report it in source order.
pub(super) fn final_axes(src: &str, ops: &[Op], vocab: &Vocab) -> Option<Vec<Axis>> {
    if !ops.iter().any(|op| matches!(op, Op::RenameToken { .. })) {
        return None;
    }
    let mut text = None;
    for op in ops {
        if matches!(
            op,
            Op::AddAxis { .. } | Op::AddAxisValue { .. } | Op::RemoveAxisValue { .. }
        ) {
            let prev = text.as_deref().unwrap_or(src);
            let (next, _) = step(prev, op, vocab, &crate::params::NONE, None).ok()?;
            text = Some(next);
        }
    }
    Some(crate::parse(&text?).ok()?.axes)
}

/// A rename may change names, never the values read in any surviving mode.
pub(super) fn prove_rename(
    src: &str,
    renamed: &str,
    vocab: &Vocab,
    params: &crate::params::Params,
    modes: Option<&[Axis]>,
) -> Result<(), Vec<Diagnostic>> {
    let folded = |text: &str| {
        let design = crate::parse(text)?;
        let mut design = crate::params::defaults(crate::params::laid(&design, params));
        if let Some(axes) = modes {
            design.axes = axes.to_vec();
            // Restrict only the comparison. The final check reads the
            // written text and refuses any condition still dangling.
            for token in design.tokens.iter_mut().chain(&mut design.icons) {
                token.whens.retain(|w| {
                    w.conds.iter().all(|(axis, value)| {
                        axes.iter()
                            .find(|a| a.name.value == *axis)
                            .is_some_and(|a| a.values.contains(value))
                    })
                });
            }
        }
        crate::check_design(design, vocab).map(|f| {
            let values = f.tokens.into_iter().map(|t| t.values).collect::<Vec<_>>();
            let icons = f
                .icons
                .into_iter()
                .map(|i| (i.sf, i.material, i.svg, i.role))
                .collect::<Vec<_>>();
            (values, icons)
        })
    };
    // Proved only where both sides check and fold the same.
    match (folded(src), folded(renamed)) {
        (Ok(was), Ok(now)) if was == now => Ok(()),
        (Ok(_), Ok(_)) => Err(refuse(
            "the rename would change what a value folds to (a word it reads that is no token): rename it by hand",
        )),
        (Err(errors), _) | (_, Err(errors)) => Err(errors),
    }
}

/// Writing an empty axis would leave no parseable declaration and lose
/// the source locations of the conditions the author needs to change.
pub(super) fn last_value(design: &Design, axis: &Axis, value: &str) -> Vec<Diagnostic> {
    let name = &axis.name.value;
    let mut errors = super::refuse_at(
        axis.name.line,
        format!(
            "axis `{name}` needs at least one value: add a replacement before removing `{value}`"
        ),
    );
    for (kind, rows) in [
        ("token", &design.tokens),
        ("icon", &design.icons),
        ("parameter", &design.params),
    ] {
        for row in rows {
            for w in &row.whens {
                if w.conds.iter().any(|(a, v)| a == name && v == value) {
                    errors.push(Diagnostic::new(
                        "forma-edit",
                        format!(
                            "{kind} `{}` still uses `when {}`",
                            row.name.value,
                            super::conditions(&w.conds)
                        ),
                        w.line,
                        w.col,
                    ));
                }
            }
        }
    }
    errors
}

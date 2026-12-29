//! The refusals of an app whose design file does not fold.

use crate::CompileError;
use contract_lower::LowerError;
use contract_syntax::File;

/// Refusals that each use of a token, an axis or an icon gets while the design declares none, or
/// while a token has no kind.
const UNKNOWN: [&str; 6] = [
    "forma-icon-missing",
    "forma-kind",
    "forma-mode",
    "forma-unknown-token",
    "lower-attr-value",
    "lower-css-shorthand",
];

/// `all` with the faults of the design file first and without the refusals that they cause. A
/// type error stops the build before lowering reads the design, so they can be missing in `all`.
pub(crate) fn first(file: &File, all: Vec<CompileError>) -> Vec<CompileError> {
    // The design server stops a build without an error.
    if all.is_empty() {
        return all;
    }
    let faults = contract_lower::design_refusals(file);
    if faults.is_empty() {
        return all;
    }
    let rest = all.into_iter().filter(|e| {
        let said = |fault: &LowerError| fault.id == e.id && fault.span == e.span;
        !UNKNOWN.contains(&e.id.as_str()) && !faults.iter().any(said)
    });
    let rest: Vec<CompileError> = rest.collect();
    let faults = faults.into_iter().map(CompileError::from);
    faults.chain(rest).collect()
}

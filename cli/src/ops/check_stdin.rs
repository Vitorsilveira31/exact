//! The text that `exact check --stdin` reads.
use exact_diag::{ids, Diagnostic};
use exact_op::Outcome;

/// Maximum bytes accepted from `stdin` for `exact check --stdin` (16 MiB).
pub(in crate::ops) const MAX_CHECK_STDIN_BYTES: usize = 16 * 1024 * 1024;

pub(super) fn check_stdin() -> Result<String, Outcome> {
    // Input that is not UTF-8 or is over the bound is the caller's, as for
    // `--overlays-stdin`: a usage refusal, never `cli.internal`.
    read_bounded_stdin(std::io::stdin(), MAX_CHECK_STDIN_BYTES).map_err(|e| {
        Outcome::refused(vec![Diagnostic::new(
            ids::CLI_ARGUMENT_MALFORMED,
            format!("cannot read stdin: {e}"),
        )
        .expected("UTF-8 text of at most 16 MiB")])
    })
}

pub(super) fn read_bounded_stdin<R: std::io::Read>(
    reader: R,
    limit: usize,
) -> std::io::Result<String> {
    use std::io::Read as _;
    let mut raw = Vec::new();
    reader
        .take((limit as u64).saturating_add(1))
        .read_to_end(&mut raw)?;
    if raw.len() > limit {
        return Err(std::io::Error::new(
            std::io::ErrorKind::InvalidData,
            format!("stdin exceeds {limit} byte limit"),
        ));
    }
    String::from_utf8(raw).map_err(|e| std::io::Error::new(std::io::ErrorKind::InvalidData, e))
}

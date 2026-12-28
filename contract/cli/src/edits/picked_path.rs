//! The edit that reads the path of a `Picked` where a string belongs.

use super::{single_edit_fix, DiagnosticFix, FixApplicability};
use crate::CompileError;

/// Add what the message names after a name or a field. A longer expression is left to the author.
pub(super) fn picked_path_fix(
    error: &CompileError,
    file_display: &str,
    text: &str,
    (start, end): (usize, usize),
    revision: String,
) -> Option<DiagnosticFix> {
    let (_, read) = error.message.rsplit_once("file's path, add `")?;
    let read = read.strip_suffix('`')?;
    // An assignment is reported at its target.
    let (start, end) = if error.id == "type-assign" {
        let value = end + text[end..].find('=')? + 1;
        (value, value + text[value..].lines().next()?.len())
    } else {
        (start, end)
    };
    let written = text[start..end].trim_end();
    let end = start + written.len();
    let name = |c: char| c.is_alphanumeric() || matches!(c, '_' | '.');
    if !written.trim_start().chars().all(name) || text[end..].starts_with(['.', '(']) {
        return None;
    }
    Some(single_edit_fix(
        format!("Add `{read}`"),
        FixApplicability::MachineApplicable,
        file_display,
        revision,
        (end, end),
        read.to_owned(),
    ))
}

//! The link through which an action measures a range of a field's text.

/// The field code of either host, and the engine's entry under the name that the code calls.
pub fn emit(prefix: &str, header: &mut String, swift: &mut String) {
    *header += &format!(
        "void {prefix}read_ranges(void *, void *, bool (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *), void (*)(void *));\n"
    );
    if prefix != "exact_session_" {
        *swift += &format!("let exact_session_read_ranges = {prefix}read_ranges\n");
    }
    *swift += include_str!("../../../scene/RangeFrames.swift");
}

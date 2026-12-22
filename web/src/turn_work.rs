//! Development instruments; no release publication links them.
use crate::active::events::replace_once;

/// Count each turn, and print why one was refused: the page shows no change then.
/// A refused length reports itself.
pub(crate) fn instrument(runtime: &str) -> Result<String, String> {
    let counted = "function turn(body){$work.turns++;";
    let runtime = replace_once(runtime, "function turn(body){", counted)?;
    let told = "if(!error?.handleLength)console.error('exact: refused turn, changes undone.',error);turn.error=error;";
    replace_once(&runtime, "turn.error=error;", told)
}
#[test]
fn seeded_turn_instruments_require_one_hook_each() {
    let turn = "function turn(body){turn.error=error;";
    for source in ["absent", "function turn(body){", &turn.repeat(2)] {
        assert!(instrument(source).is_err());
    }
    assert!(instrument(turn).is_ok());
}

pub(crate) fn number(source: &str) -> Result<String, String> {
    replace_once(source, "$num=s=>{", "$num=s=>{$work.parses++;")
}
#[test]
fn seeded_number_counter_requires_one_hook() {
    assert!(number("missing").is_err());
    assert!(number("$num=s=>{$num=s=>{").is_err());
    assert!(number("const $num=s=>{return s};")
        .unwrap()
        .contains("$work.parses++"));
}

pub(crate) fn rows(source: &str) -> Result<String, String> {
    let counted = "rows.flatMap(v=>{$work.rowVisits++;";
    replace_once(source, "rows.flatMap(v=>{", counted)
}
#[test]
fn seeded_row_counter_requires_one_hook() {
    for source in ["absent", "rows.flatMap(v=>{rows.flatMap(v=>{"] {
        assert!(rows(source).is_err());
    }
    assert!(rows("rows.flatMap(v=>{")
        .unwrap()
        .contains("$work.rowVisits++"));
}

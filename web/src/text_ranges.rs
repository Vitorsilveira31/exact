//! `TextRange` and `commitTextRange` in a page (LLP 1258.001 D3.2).
use exact_plan::{bytecode::Instruction, Opcode, Plan, StrId, COMMIT_TEXT_RANGE};

/// The range of a selection event. Without a commit no script names the text.
pub(crate) const PAYLOAD: &str =
    "e.range??(t=>[t.selectionStart??0,t.selectionEnd??0,''])(e.target)";

/// Whether `op` hands a mutation the edit of a range.
pub(crate) fn sent(plan: &Plan, op: &Instruction) -> bool {
    op.op == Opcode::Send && plan.str(StrId(op.args[1] as u32)) == COMMIT_TEXT_RANGE
}

/// Whether the page can check or replace a range.
pub(crate) fn commits(plan: &Plan) -> bool {
    (plan.sources.iter()).any(|source| plan.str(source.name) == COMMIT_TEXT_RANGE)
}

pub(crate) fn script(plan: &crate::plan::Plan) -> String {
    let call = "commitRange(range)";
    let answer = crate::test_hooks::source_call(plan, "'commitTextRange'", "range", call, "entry");
    let mut script =
        include_str!("text-range.js").replace(&format!("()=>{call}"), &format!("()=>{answer}"));
    // The Markdown editor has its own copy.
    if !plan.facts.replies.editor {
        script.push_str(include_str!("replace-editor.js"));
    }
    script
}

//! Why a check for a host reads both alternatives of a condition on the platform (LLP 1258.003
//! D4): beside a refusal in one of them, and as the answer of `exact why <host>/platform`.

use super::check_admit::rel_display;
use contract::CompileSession;
use contract_syntax::UndecidedPlatform;
use exact_diag::{ids, Applicability, Diagnostic, Fix, Range, Severity};
use exact_op::{Outcome, Request};
use serde_json::json;
use std::path::Path;

/// Add to each refusal in an alternative that stayed what its condition waits for.
pub(super) fn explain(
    (cwd, path, host): (&Path, &Path, &str),
    session: &mut CompileSession,
    findings: &mut [Diagnostic],
) {
    let mut refused: Vec<_> = (findings.iter_mut())
        .filter(|d| d.severity == Severity::Error && d.range.is_some())
        .collect();
    if refused.is_empty() {
        return;
    }
    let Ok(undecided) = session.undecided_platform(path, host) else {
        return;
    };
    for undecided in undecided {
        let UndecidedPlatform {
            condition,
            input,
            reason,
            advice,
            kept,
        } = undecided;
        let start = |range: &Range| (rel_display(cwd, &range.file), range.start);
        let kept: Vec<_> = kept.iter().map(start).collect();
        for d in &mut refused {
            let related = d.related.iter().map(|r| &r.range);
            if d.range
                .iter()
                .chain(related)
                .any(|r| kept.contains(&start(r)))
            {
                let line = condition.line;
                let note = format!("Every alternative of the condition on line {line} is checked, because {reason}. {advice}");
                let range = shown(cwd, &input);
                d.related.push(exact_diag::Related { range, note });
            }
        }
    }
}

fn shown(cwd: &Path, range: &Range) -> Range {
    Range {
        file: rel_display(cwd, &range.file),
        ..range.clone()
    }
}

/// The host of the subject `<host>/platform`.
pub(crate) fn subject(subject: &str) -> Option<&'static str> {
    let host = subject.strip_suffix("/platform")?;
    exact_plan::page::PLATFORMS.into_iter().find(|h| *h == host)
}

pub(crate) fn why(request: &Request, host: &str) -> Outcome {
    let path = request.cwd.join("app.contract");
    let Ok(undecided) = CompileSession::new().undecided_platform(&path, host) else {
        let message = "No app.contract that compiles in this folder.";
        let hosts = crate::operation("check").map_or(&[][..], |check| check.hosts);
        let host = hosts.iter().copied().filter(|h| *h == host);
        let argv = ["exact", "check"].into_iter().chain(host);
        let check = Fix::command("See what stops it", Applicability::None, argv);
        return Outcome::refused(vec![
            Diagnostic::new(ids::SESSION_WHY_UNANSWERED, message).fix(check)
        ]);
    };
    let mut text = match undecided.len() {
        0 => format!("A build for {host} decides every condition on the platform.\n"),
        _ => format!("A build for {host} keeps every alternative of these conditions:\n"),
    };
    let mut conditions = Vec::new();
    for undecided in undecided {
        let (reason, advice) = (undecided.reason, undecided.advice);
        let at = [&undecided.condition, &undecided.input].map(|range| shown(&request.cwd, range));
        let place = |r: &Range| format!("{}:{}:{}", r.file, r.line, r.column);
        text += &format!(
            "  {}\n    {}: {reason}. {advice}\n",
            place(&at[0]),
            place(&at[1])
        );
        let [condition, input] = at;
        conditions.push(
            json!({"condition": condition, "input": input, "reason": reason, "advice": advice}),
        );
    }
    let why = json!({"platform": {"host": host, "undecided": conditions}});
    let subject = request.target.as_deref();
    Outcome::new(json!({"subject": subject, "why": why, "text": text}), text)
}

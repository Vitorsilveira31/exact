//! A `share` whose outcome a mutation takes (LLP 1069.003).
use crate::{CompileError, SourceMap};
use contract_syntax::{Expr, File, Span, Stmt};
use exact_plan::{ActionsId, Opcode, Plan, StrId, SHARE_SEND};
use exact_plan_analysis::page;

/// Whether a share never runs on `host`. `files` says whether that host delivers app files.
pub(crate) fn skips_share(
    plan: &Plan,
    (id, pc): (ActionsId, usize),
    host: &str,
    files: bool,
) -> bool {
    let body = plan.code_at(plan.action(id).body);
    let ops: Vec<_> = exact_plan::bytecode::instructions_of(body)
        .flatten()
        .collect();
    let at = ops.iter().position(|op| op.pc == pc);
    at.is_some_and(|at| page::skips_with_file_sharing(plan, &ops, at, host, files))
}

/// Tell the built-in `send outcome = share(url=link)` from an app's own `share`, which takes its
/// arguments in order or is declared. `shown` is the file of a declaration, as a refusal names it.
pub(crate) fn name_sends(
    file: &mut File,
    shown: impl Fn(Span) -> String,
) -> Result<(), Vec<CompileError>> {
    if file.modules.iter().any(|m| m.name == "share") {
        return Ok(());
    }
    let mut sends = Vec::new();
    for action in file.components.iter_mut().flat_map(|c| &mut c.actions) {
        name_in(&mut action.body, &mut sends);
    }
    let Some(own) = file.sources.iter().find(|s| s.name == "share") else {
        sends
            .into_iter()
            .for_each(|(source, _)| *source = SHARE_SEND.into());
        return Ok(());
    };
    let message = format!(
        "`source share` in `{}` takes the place of the built-in `share` in the whole app: rename the source to send the built-in one, or pass the source's arguments in order, without names",
        shown(own.span)
    );
    let refused = sends.into_iter().map(|(_, span)| {
        CompileError::from(contract_types::TypeError::new(
            "type-named-argument",
            message.clone(),
            span,
        ))
    });
    let refused: Vec<_> = refused.collect();
    if refused.is_empty() {
        Ok(())
    } else {
        Err(refused)
    }
}

/// Each `send` of a `share` that names its arguments.
fn name_in<'a>(body: &'a mut [Stmt], sends: &mut Vec<(&'a mut String, Span)>) {
    for stmt in body {
        match stmt {
            Stmt::Send {
                source, args, span, ..
            } if source == "share" => {
                if args.iter().any(|arg| matches!(arg, Expr::NamedArg(..))) {
                    sends.push((source, *span));
                }
            }
            Stmt::If {
                then, otherwise, ..
            } => {
                name_in(then, sends);
                name_in(otherwise, sends);
            }
            Stmt::Match { some, none, .. } => {
                name_in(&mut some.1, sends);
                name_in(none, sends);
            }
            Stmt::MatchArms { arms, .. } => {
                arms.iter_mut()
                    .for_each(|arm| name_in(&mut arm.body, sends));
            }
            Stmt::Call { body, .. } => name_in(body, sends),
            _ => {}
        }
    }
}

/// One refusal for each such `send` on a host that cannot say how a share ended.
pub(crate) fn refusals(plan: &Plan, target: &str, map: Option<&SourceMap>) -> Vec<CompileError> {
    let sends = |op: &exact_plan::bytecode::Instruction| {
        op.op == Opcode::Send && plan.str(StrId(op.args[1] as u32)) == SHARE_SEND
    };
    let code = plan.code_bytes();
    if matches!(target, "web" | "ios" | "macos")
        || !exact_plan::bytecode::instructions(&code)
            .flatten()
            .any(|op| sends(&op))
    {
        return Vec::new();
    }
    let instead = match target {
        "android" => {
            "Call `share(…)` without `send` there: the sheet opens and the app gets no answer"
        }
        _ => "Copy the text or the link with `copyText` there",
    };
    let message = format!(
        "`{target}` cannot answer `send … = share(…)` yet. iOS, macOS and the web report the outcome. {instead}."
    );
    let refused = |file: Option<&std::path::Path>, span| {
        let mut error = CompileError::from(contract_lower::LowerError {
            id: "share-outcome-target",
            message: message.clone(),
            span,
        });
        error.file = file.map(Into::into);
        error
    };
    let sites = map.map_or_else(Default::default, |map| {
        let actions = (0..plan.actions.len() as u32).map(exact_plan::ActionsId);
        map.call_sites(plan, actions, |op, _| sends(&op))
    });
    if sites.is_empty() {
        return vec![refused(None, Span::default())];
    }
    let sites = sites.into_iter();
    sites
        .map(|(file, span)| refused(Some(file), span))
        .collect()
}

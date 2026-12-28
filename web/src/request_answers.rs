//! The reader of the answers that a document rendered for a request carries (LLP 1153.004 §8).
use crate::control_emission::{choose, pick};
use crate::{census::Census, plan::Plan};
use exact_plan::RenderPolicy;
use std::collections::BTreeSet;

/// Marks the data in the document, and lists the resources that it answers.
pub(crate) const MARK: &str = "data-exact-answers";

/// Whether the app's pages can open from a document with answers. Any other app keeps its script.
pub(crate) fn enabled(plan: &Plan, census: &Census) -> bool {
    plan.routes
        .iter()
        .any(|r| r.render == RenderPolicy::Request)
        && has_data(plan)
        && refusal(plan).is_none()
        && crate::routes::enabled(plan)
        && census.fragment.is_none()
        && census.embed.is_none()
        && !census.development
        && !census.split_regions
}

/// Whether the app has a resource that a server can answer. The browser answers its own sources.
pub(crate) fn has_data(plan: &Plan) -> bool {
    let mut resources = plan.resources.iter();
    resources.any(|row| !crate::resource::sources::platform(plan, row))
}

/// Why the client could not start from the answers of this app's resources.
pub(crate) fn refusal(plan: &Plan) -> Option<&'static str> {
    let login = crate::admission::auth::declared(plan);
    login.then_some("Serve the published shell for a login")
}

/// The resources whose failures the app reads, not only that they failed.
pub(crate) fn failure_reads(plan: &Plan) -> BTreeSet<usize> {
    let mut reads = BTreeSet::new();
    plan.each_code(&mut |body| {
        for op in exact_plan::bytecode::instructions(&plan.code_at(body)).flatten() {
            if op.op == exact_plan::Opcode::FailureResource {
                reads.insert(op.args[0] as usize);
            }
        }
    });
    reads
}

/// Refuses the answers of another plan. The server looks for this text in what it publishes.
pub(crate) fn check(digest: &str) -> String {
    format!("sent?.exactPlan!=={}", crate::resource::quote(digest))
}

/// The reader for a page whose runtime is `js`. It runs before the guards, and again after them
/// for what they held. A start that is only `asked` for its views reads too, and starts no wait.
pub(crate) fn reader(plan: &Plan, js: &str, asked: bool) -> String {
    let check = check(&crate::web_keep::plan_digest12(plan));
    let live = crate::live_reads::enabled(plan);
    let shell = plan.facts.route_options.client_shell;
    crate::events::compact_script(include_str!("request-answers.js"))
        .replace("/*plan*/", &check)
        .replace(
            "/*failure*/",
            pick(
                !failure_reads(plan).is_empty(),
                "if(reply.code){answer.failure[0]=reply.code;answer.failure[2]=reply.reason;}",
            ),
        )
        .replace("/*gates*/", crate::resource::sources::gate_call(js))
        .replace(
            "/*pages*/",
            pick(
                !plan.resource_pages.is_empty(),
                "if(row.pageLimit){pageAnswer(row,entry,answer);continue;}",
            ),
        )
        // The answer starts the wait of a live read, as a fetched one does.
        // A client shell adopts no markup of another address.
        .replace("/*asked*/", pick(asked, "asked"))
        .replace("/*shell*/", pick(shell, "let answered=false;"))
        .replace("/*answered*/", pick(shell, "answered=true;"))
        .replace(
            "/*feeds*/",
            pick(live, choose(asked, "if(!asked)feedAsks();", "feedAsks();")),
        )
        .replace(
            "decodeReply(entry,reply)",
            choose(live, "feedAnswer(entry,reply)", "decodeReply(entry,reply)"),
        )
        .replace(
            "row.value=answer.value;",
            choose(
                js.contains("function keptPersist("),
                "{row.value=answer.value;keptPersist(id,entry.request,reply);}",
                "row.value=answer.value;",
            ),
        )
        .replace(
            "/*guards*/",
            // A guard waits until its source has answered, which only a turn would note.
            pick(
                crate::resource::sources::guards_wait(plan),
                "routeSettled.add(id);",
            ),
        )
        .replace(
            "/*settled*/",
            pick(js.contains("function $settled("), "$settled();"),
        )
}

pub(crate) const READ: &str = "readAnswers();";

//! The app's `tool` lines as tools of the browser's assistant, for pages of an app whose
//! manifest gives a tool a web face.
use crate::expr::Scope;
use crate::{plan::Plan, resource, routes::select_template};
use exact_plan::{ActionsId, DerivesId};
use serde_json::Value;

/// Each tool that the web offers: its row in the plan, what the browser is told of it, and what
/// the page asks the person first.
pub(crate) type Offered = Vec<(usize, Value, Option<Value>)>;

fn offered<'a>(plan: &'a Plan) -> &'a Result<Offered, String> {
    plan.facts.web_tools.get_or_init(|| {
        if plan.tools.is_empty() {
            return Ok(Vec::new());
        }
        let manifest = contract::agent_manifest::agent_manifest(plan)?;
        let tools = contract::agent_manifest::project_webmcp(&manifest);
        let row = |mut entry: Value| {
            let tool = entry["tool"].take();
            let named = |t: &exact_plan::ToolsRow| tool["name"] == plan.str(t.name);
            let index = plan.tools.iter().position(named);
            index.map(|index| (index, tool, entry.get("confirm").cloned()))
        };
        Ok(tools.into_iter().filter_map(row).collect())
    })
}

/// Whether the page offers a tool. A manifest that cannot be read is refused by [`runtime`].
pub(crate) fn enabled(plan: &Plan) -> bool {
    offered(plan)
        .as_ref()
        .map_or(true, |tools| !tools.is_empty())
}

/// Whether the page asks the person before a tool runs.
pub(crate) fn confirms(plan: &Plan) -> bool {
    let mut tools = offered(plan).iter().flatten();
    tools.any(|(_, _, confirm)| confirm.is_some())
}

pub(crate) fn actions<'a>(plan: &'a Plan) -> impl Iterator<Item = ActionsId> + 'a {
    let tools = offered(plan).iter().flatten();
    tools.map(|(index, ..)| plan.tools[*index].action)
}

pub(crate) fn runtime(plan: &Plan) -> Result<String, String> {
    let mut rows = String::new();
    for (index, tool, confirm) in offered(plan).as_ref().map_err(String::clone)? {
        let row = &plan.tools[*index];
        let action = plan.action(row.action);
        let mut scope = Scope::default();
        scope.tool = true;
        let body = crate::expr::lower(plan, action.body, &scope)?;
        let params: Vec<_> = (0..action.params.len).map(|i| format!("p{i}")).collect();
        let described = tool.to_string();
        rows.push_str(&crate::sanitize::escape_inline_script(
            described.strip_suffix('}').unwrap(),
        ));
        rows.push_str(&format!(
            ",run:({})=>({})=>{{{body}}}",
            params.join(","),
            crate::window_mode::argument(plan),
        ));
        if let Some(confirm) = confirm {
            let confirm = crate::sanitize::escape_inline_script(&confirm.to_string());
            rows.push_str(&format!(",confirm:{confirm}"));
        }
        let mut clause = |name: &str, id: Option<DerivesId>| -> Result<(), String> {
            if let Some(id) = id {
                let value = resource::expr(plan, plan.derive(id).body)?;
                rows.push_str(&format!(",{name}:()=>{value}"));
            }
            Ok(())
        };
        clause("returns", row.returns)?;
        clause("fails", row.fails)?;
        clause("available", row.available)?;
        rows.push_str("},");
    }
    if rows.is_empty() {
        return Ok(rows);
    }
    let (reads, writes) = (!plan.resources.is_empty(), !plan.mutations.is_empty());
    let mut source = include_str!("webmcp.js").to_owned();
    for (part, kept) in [
        ("development", plan.facts.development),
        ("reads", reads),
        ("writes", writes),
        ("work", reads || writes),
        ("confirms", confirms(plan)),
    ] {
        source = select_template(&source, part, kept);
    }
    Ok(crate::events::compact_script(&source).replace("/*tools*/", &rows))
}

/// Report each turn's verdict to the tools, before the turn returns it.
pub(crate) fn turn(plan: &Plan, runtime: &mut String) -> Result<(), String> {
    if !enabled(plan) {
        return Ok(());
    }
    let tail = "turn.error=error;";
    let anchor = "return verdict;";
    let at = runtime.find(tail).and_then(|start| {
        let rest = &runtime[start..];
        rest.find(anchor).map(|at| start + at)
    });
    runtime.insert_str(
        at.ok_or("The page's turn does not end in its verdict")?,
        "turn.settled?.(verdict);",
    );
    Ok(())
}

//! A numbered call lets a host distinguish every admitted send, including waiting heads.
pub fn source(mode: &str, follow: &str) -> String {
    let then = if follow.is_empty() {
        ""
    } else {
        " then finish"
    };
    let action = if follow.is_empty() {
        String::new()
    } else {
        let reply = if mode == "parallel" { "(reply)" } else { "" };
        format!("  action finish{reply}\n    {follow}\n")
    };
    format!(
        r#"source fetch(q: string) as shape number
  url "https://data.example.test/item"
  header "X-Item" "{{q}}"

component App
  state count = 0
  state previous = 0
  state divisor = 0
  resource feed = watch() as shape number
  mutation answer as shape number {mode} refreshes feed{then}
  mutation other as shape number parallel
  derive senders = count == 0 ? [1] : []
  derive shown = match answer {{ case some(n) => n, case none => -1 }}
  derive reader = range(match answer {{ case some(n) => n, case none => 0 }}).length
{action}  action ask
    send answer = lookup(count)
    count = count + 1
  action assign
    answer = some(3)
  action refreshFeed
    refresh feed
  action invalid
    send other = fetch("a\nb")
  view
    column
      button "Ask" press=ask testId="ask" width=96
      button "Assign" press=assign testId="assign" width=96
      button "Refresh" press=refreshFeed testId="refresh" width=96
      button "Invalid" press=invalid testId="invalid" width=96
      text `${{count}} ${{shown}} ${{reader}} ${{previous}} ${{pending(answer)}} ${{failed(answer)}} ${{failed(other)}}` testId="state"
      for sender in senders key=sender
        button "Send once" press=ask testId="sender" width=96
"#
    )
}

pub fn compile(source: &str) -> exact_plan::Plan {
    let mut plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    if source.contains("testId=\"sender\"") {
        // A second handler at the same mounted event must leave the first one's
        // ordinal and captured arguments intact.
        let node = plan
            .nodes
            .to_mut()
            .iter_mut()
            .rev()
            .find(|n| n.handlers.len > 0)
            .unwrap();
        let first = plan.handlers[node.handlers.start as usize].clone();
        let mut second = first.clone();
        second.action = exact_plan::ActionsId(
            plan.actions
                .iter()
                .position(|a| &plan.strings[a.name.0 as usize] == "assign")
                .unwrap() as u32,
        );
        node.handlers = exact_plan::HandlersRange {
            start: plan.handlers.len() as u32,
            len: 2,
        };
        plan.handlers.extend([first, second]);
    }
    plan
}

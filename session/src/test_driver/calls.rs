//! The questions a hostless test asks its session, and the window sizes it sets.
use super::{settle, Answer, Client, Op, Step, TestOrientation};
use exact_engine_api::{Answered, Question, Verdict, Viewport, DEFAULT_VIEWPORT};

pub(super) fn call(client: &Client, op: Op) -> Result<Answer, String> {
    client.call(op).map_err(|refusal| refusal.message)
}

pub(super) fn read_text(client: &Client, node: u32, target: &str) -> Result<String, String> {
    match call(client, Op::Sync(Question::Text { node }))? {
        Answer::Answered(Answered::Texts(parts)) => Ok(parts.concat()),
        _ => Err(format!("could not read text for {target:?}")),
    }
}

pub(super) fn find(client: &Client, target: &str) -> Result<Option<u32>, String> {
    let question = Question::Find {
        test_id: target.into(),
    };
    match call(client, Op::Sync(question))? {
        Answer::Answered(Answered::Node(node)) => Ok(node),
        _ => Err(format!("could not read the test witness {target:?}")),
    }
}

/// The control a press names by its accessible name, where no node has that test ID: the
/// one pressable control so named. With several, the press would have to choose among them.
pub(super) fn named(client: &Client, target: &str) -> Result<u32, String> {
    let Answer::Named(read) = call(client, Op::Named(target.into()))? else {
        return Err(format!("could not read the controls named {target:?}"));
    };
    match read?.as_slice() {
        [] => Err(format!("the Contract test found no control {target:?}")),
        [node] => Ok(*node),
        several => Err(format!(
            "the Contract test found {} controls named {target:?}; give the one to press a testId",
            several.len()
        )),
    }
}

/// The button of the action that `node` offers under this name, and whether it is disabled.
pub(super) fn action(
    client: &Client,
    node: u32,
    target: &str,
    name: &str,
) -> Result<(u32, bool), String> {
    let Answer::ElementActions(offered) = call(client, Op::ElementActions(node))? else {
        return Err(format!("could not read the actions of {target:?}"));
    };
    let offered = offered.map_err(|why| format!("{target:?} offers no action {name:?}: {why}"))?;
    let mut named = offered.iter().filter(|(offer, ..)| offer == name);
    match (named.next(), named.next()) {
        (Some(&(_, button, disabled)), None) => Ok((button, disabled)),
        (Some(_), Some(_)) => Err(format!(
            "{target:?} offers several actions named {name:?}. Give their buttons different names"
        )),
        (None, _) => {
            let enabled = offered.iter().filter(|(_, _, disabled)| !disabled);
            let names: Vec<_> = enabled.map(|(offer, ..)| format!("{offer:?}")).collect();
            Err(match names.is_empty() {
                true => format!("{target:?} offers no action {name:?}. It offers none now"),
                false => format!(
                    "{target:?} offers no action {name:?}. It offers {}",
                    names.join(", ")
                ),
            })
        }
    }
}

/// The button of an action that a screen reader can run on `node` now.
pub fn action_button(client: &Client, node: u32, target: &str, name: &str) -> Result<u32, String> {
    match action(client, node, target, name)? {
        (button, false) => Ok(button),
        _ => Err(disabled_action(target, name)),
    }
}

pub(super) fn disabled_action(target: &str, name: &str) -> String {
    format!("{target:?} does not offer {name:?} now, because the button of that action is disabled")
}

pub(super) fn open(client: &Client, location: &str, before_data: bool) -> Result<(), String> {
    match call(client, Op::Open(location.into()))? {
        Answer::Opened(Ok(_)) if before_data => Ok(()),
        Answer::Opened(Ok(_)) => settle(client),
        Answer::Opened(Err(why)) => Err(format!(
            "the Contract test could not open {location}: {}",
            why.refusal().detail
        )),
        _ => Err(format!("the Contract test could not open {location}")),
    }
}

pub(super) fn size(width: f64, height: f64) -> Viewport {
    Viewport {
        width: width as f32,
        height: height as f32,
        ..DEFAULT_VIEWPORT
    }
}

pub(super) fn insets(value: &str) -> Result<[f32; 4], String> {
    distances(
        value,
        "prefer safe-area needs four finite nonnegative insets in top, right, bottom, left order",
    )
}

#[derive(Default, Clone, Copy)]
pub(super) struct Fold {
    pub(super) active: bool,
    pub(super) hinge: Option<[f32; 2]>,
    pub(super) orientation: TestOrientation,
}

pub(super) fn hinge(value: &str) -> Result<[f32; 2], String> {
    distances(value, "prefer hinge needs a nonnegative start and gap")
}

fn distances<const N: usize>(value: &str, why: &str) -> Result<[f32; N], String> {
    let mut parts = value.split_whitespace();
    let mut edges = [0.; N];
    for edge in &mut edges {
        *edge = parts
            .next()
            .and_then(|n| n.parse::<f32>().ok())
            .filter(|n| n.is_finite() && *n >= 0.)
            .ok_or(why)?;
    }
    if parts.next().is_some() {
        return Err(why.into());
    }
    Ok(edges)
}

pub(super) fn resize(
    client: &Client,
    viewport: Viewport,
    edges: Option<[f32; 4]>,
    fold: Fold,
) -> Result<(), String> {
    if fold.active
        && fold.hinge.is_some_and(|[start, gap]| {
            start <= 0. || start + gap >= viewport.width.max(viewport.height)
        })
    {
        return Err("prefer hinge must leave room for both panes".into());
    }
    match call(
        client,
        Op::TestViewport(viewport, edges, fold.active, fold.hinge, fold.orientation),
    )? {
        Answer::Verdict(Verdict::Accepted) => Ok(()),
        _ => Err(format!(
            "the session refused the {} by {} viewport",
            viewport.width, viewport.height
        )),
    }
}

pub(super) fn configure(client: &Client, step: &Step) -> Result<(), String> {
    configure_page(client, step, false).map(|_| ())
}

/// On reload only, discard samples whose page did not mount again.
pub(super) fn configure_page(client: &Client, step: &Step, reload: bool) -> Result<bool, String> {
    let (word, name, value, span) = match step {
        Step::Prefer { name, value, span } => ("prefer", name, value, span),
        Step::AnswerCall { source, body, span } => ("answer source", source, body, span),
        _ => unreachable!(),
    };
    let local = name.starts_with("reserved-regions.");
    // Resolve the page on the presented mount and present the resulting geometry.
    let present = || super::wait(client, super::Until::Presented(None), 30_000);
    if local {
        present()?;
    }
    let op = Op::TestPreference {
        name: name.clone(),
        value: value.clone(),
    };
    let line = span.line;
    match call(client, op)? {
        Answer::Verdict(Verdict::Accepted) if local => present().map(|_| true),
        Answer::Verdict(Verdict::Accepted | Verdict::Idle) => Ok(true),
        Answer::Verdict(Verdict::InvalidOwner) if local && reload => Ok(false),
        Answer::Verdict(Verdict::InvalidOwner) if local => Err(format!(
            r#"line {line}: `{}` is not a mounted page. Set `testId="owner"` on the page with `navigationKey` and use `prefer reserved-regions.owner empty` after it mounts"#,
            &name["reserved-regions.".len()..]
        )),
        Answer::Verdict(Verdict::AppRefused) if local => Err(format!(
            r#"line {line}: invalid reserved regions. Use unique positive region IDs, kind, activity, x, y, width and height, as in `prefer {name} "2 occlusion active 867 0 84 124"`, or supply `empty` or `absent`"#
        )),
        Answer::Verdict(Verdict::AppRefused) => Err(format!(
            "line {line}: unsupported test preference `{word} {name} {value}`"
        )),
        other => Err(format!(
            "line {line}: `{word} {name} {value}` returned {other:?}"
        )),
    }
}

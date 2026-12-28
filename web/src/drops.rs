//! What the drop targets of a page name in `dropAccept`, and the script that reads it.

use crate::control::Inert;
use crate::control_emission::select_template;
use crate::events::{compact_script, handles};
use exact_kernel_style::PropId;
use exact_plan::{EventKind, NodesRow, Plan};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub(crate) struct DropTokens {
    /// A target has a list. The others take any file.
    pub(crate) listed: bool,
    pub(crate) files: bool,
    pub(crate) text: bool,
}

/// A type of the app needs a drag that starts in the app, and the web refuses `draggable`.
fn own(token: &str) -> bool {
    let token = token.to_ascii_lowercase();
    token.starts_with("x-exact/") && token != "x-exact/file"
}

fn tokens<'a>(plan: &'a Plan, node: &NodesRow) -> Option<impl Iterator<Item = &'a str>> {
    let list = exact_core_plan::literal_text(plan, node, PropId::DropAccept)?;
    Some(list.split(',').map(str::trim))
}

impl DropTokens {
    pub(crate) const FILES: Self = Self {
        listed: false,
        files: true,
        text: false,
    };

    pub(crate) fn of(plan: &Plan) -> Self {
        if !plan.handlers.iter().any(|h| h.event == EventKind::Drop) {
            return Self::default();
        }
        (plan.nodes.iter())
            .filter(|node| handles(plan, node, EventKind::Drop))
            .map(|node| Self::on(plan, &node))
            .fold(Self::default(), |all, one| Self {
                listed: all.listed | one.listed,
                files: all.files | one.files,
                text: all.text | one.text,
            })
    }

    pub(crate) fn on(plan: &Plan, node: &NodesRow) -> Self {
        let Some(tokens) = tokens(plan, node) else {
            return Self::FILES;
        };
        let (text, files): (Vec<_>, Vec<_>) = tokens.filter(|t| !own(t)).partition(|t| {
            t.eq_ignore_ascii_case("text/plain") || t.eq_ignore_ascii_case("text/uri-list")
        });
        Self {
            listed: true,
            files: !files.is_empty(),
            text: !text.is_empty(),
        }
    }

    /// The scripts of the drop targets. `record` hands an action the drag, and `drag` follows it
    /// over the page.
    pub(crate) fn scripts(self, record: bool, drag: bool, inert: Inert) -> String {
        let script = |source: &str, on: &[(&str, bool)]| {
            let source = on.iter().fold(source.to_owned(), |source, (name, on)| {
                select_template(&source, name, *on)
            });
            compact_script(&source)
        };
        let text = ("text", self.text);
        let mut out = String::new();
        if record {
            let source = include_str!("read-drop.js");
            out += &script(source, &[text, ("drag", drag || self.text)]);
        }
        if self.listed {
            out += &script(include_str!("drop-accept.js"), &[text]);
        }
        if drag {
            let on = [
                text,
                ("record", record),
                ("accept", self.listed),
                ("modal", inert != Inert::Ancestors),
            ];
            out += &inert.guard(&script(include_str!("drag.js"), &on));
        }
        if self.files {
            out += &script(include_str!("drop-guard.js"), &[]);
        }
        out
    }
}

/// Why the web cannot hear a drop on the element.
pub(crate) fn refused(plan: &Plan, node: &NodesRow) -> Option<String> {
    let token = tokens(plan, node)?.find(|t| own(t))?;
    Some(format!("no drag on the web can carry `{token}`, because the web refuses `draggable`. In `dropAccept`, name files, `text/plain` or `text/uri-list`"))
}

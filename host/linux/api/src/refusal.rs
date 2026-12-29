//! Why Linux cannot run an app, and what in the plan each reason is about.
use exact_core_plan::{binding_closed_values, AdmissionSite};
use exact_plan::{BindingsRow, Plan, Value};
use std::collections::BTreeSet;

pub(super) const BORDER_REPAIR: &str = r#"Linux draws only solid borders. Keep the border's style `solid` or `none`, and compute its width or colour, as in `border-style="solid" border-width=1 border-color=(on ? "red" : "gray")`."#;

pub(super) const CURSOR_REPAIR: &str = "Linux keeps the pointer of the desktop. Write `cursor` as `auto`, `default` or `pointer`, which change nothing here, or remove it from the Linux entry.";

pub(super) const SPLIT_REPAIR: &str = r#"Without a split route, this `navigationSplit` splits only a web page. Write `navigationSplit="none"`, remove it from the Linux entry, or add `split` to the route."#;

pub(super) const SPLIT_PANE_REPAIR: &str = "In an app with a split route, Linux reads `navigationSplit` on the keyed pane of a route, and `navigationSplit=\"placeholder\"` on a box inside it. Remove it from this element.";

#[derive(Debug, PartialEq)]
pub struct Refusal {
    pub message: String,
    /// Empty when the reason is about the app and not about a part of it.
    pub sites: BTreeSet<AdmissionSite>,
}

/// The reasons why Linux cannot run an app. It reads as their messages, one on each line.
#[derive(Debug, Default, PartialEq)]
pub struct Refusals {
    text: String,
    list: Vec<Refusal>,
}

impl Refusals {
    pub fn list(&self) -> &[Refusal] {
        &self.list
    }

    /// Keep the reason and its site if a check refused. Equal reasons share one refusal.
    pub(super) fn check(&mut self, site: AdmissionSite, result: Result<(), String>) {
        let Err(message) = result else { return };
        if let Some(known) = self.list.iter_mut().find(|known| known.message == message) {
            known.sites.insert(site);
            return;
        }
        if !self.text.is_empty() {
            self.text.push('\n');
        }
        self.text.push_str(&message);
        self.list.push(Refusal {
            message,
            sites: [site].into(),
        });
    }

    pub(super) fn finish(&mut self) -> Result<(), Self> {
        match self.list.is_empty() {
            true => Ok(()),
            false => Err(std::mem::take(self)),
        }
    }
}

impl std::ops::Deref for Refusals {
    type Target = str;
    fn deref(&self) -> &str {
        &self.text
    }
}

impl std::fmt::Display for Refusals {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(self)
    }
}

impl PartialEq<&str> for Refusals {
    fn eq(&self, text: &&str) -> bool {
        self.text == *text
    }
}

impl From<String> for Refusals {
    fn from(message: String) -> Self {
        Self {
            text: message.clone(),
            list: vec![Refusal {
                message,
                sites: BTreeSet::new(),
            }],
        }
    }
}

impl From<&str> for Refusals {
    fn from(message: &str) -> Self {
        message.to_owned().into()
    }
}

impl From<Refusals> for String {
    fn from(refusals: Refusals) -> Self {
        refusals.text
    }
}

fn only(p: &Plan, b: &BindingsRow, words: &[&str]) -> bool {
    let known = |v: Value| match v {
        // An arm without the declaration leaves the initial value.
        Value::Option(None) => Some(()),
        v => words.contains(&v.as_str()?).then_some(()),
    };
    binding_closed_values(p, b, known).is_some()
}

/// Whether a border style is always one that the painter draws. A shorthand with a condition
/// makes its style conditional too, also when only the colours differ.
pub(super) fn plain_border(p: &Plan, b: &BindingsRow) -> bool {
    only(p, b, &["solid", "none", "-exact-grouped-card-edge-style"])
}

/// Whether a cursor asks for no more than the desktop's own pointer, which stays an arrow over a
/// button. Another word names a shape that Linux would not show.
pub(super) fn desktop_cursor(p: &Plan, b: &BindingsRow) -> bool {
    only(p, b, &["auto", "default", "pointer"])
}

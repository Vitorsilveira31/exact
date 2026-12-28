//! The beside plan, whose rows stand in a condition inside the one occurrence of an outer
//! region, and the root plan, whose rows stand in a condition of the root. A relabel shows
//! or hides a text on each side of them, and one in four takes the rows away until the next.
use super::*;

/// How many rows a list of the root's has at least when a render keeps it.
const LEAST: usize = 64;

const CONTENT: &str = r#"if title.length % 2 == 1:
  text "before"
text "rows"
if title.length % 4 != 3:
  for item in list key=item.id:
    Counter(item=item)
if title.length % 2 == 1:
  text "after"
"#;

pub(super) fn source(variant: Variant) -> String {
    let (mut content, pad) = match variant {
        Variant::Root => (String::new(), "      "),
        _ => (
            "      for screen in [1] key=screen:\n        view:\n".into(),
            "          ",
        ),
    };
    for line in CONTENT.lines() {
        content += &format!("{pad}{line}\n");
    }
    let rows = "      for item in list key=item.id:\n        Counter(item=item)\n";
    replaced(&super::source(Variant::Parent), &[(rows, &content)])
}

/// Whether the root keeps the list before a turn and after it: a list that a render finds
/// short is not kept, and one that becomes short stays kept until it renders again.
pub(super) fn kept(shown: &[Row], reply: Option<&[Row]>) -> bool {
    shown.len() >= LEAST && reply.is_none_or(|rows| rows.len() >= LEAST)
}

/// Append rows until the root keeps the list, whichever row the next edit removes.
pub(super) fn lengthen(rows: &mut Vec<Row>, ids: &mut i64) {
    while rows.len() < LEAST + 2 {
        *ids += 1;
        rows.push((*ids, "more".into()));
    }
}

/// Take from `lines` what the session retains.
#[cfg_attr(not(debug_assertions), allow(unused_variables))]
pub(super) fn without_retained(host: &Host, lines: &mut Vec<String>) {
    #[cfg(debug_assertions)]
    if let Some(session) = &host.engine.session {
        let retained = session.retained();
        lines.retain(|line| !retained.lines().any(|kept| kept == line));
    }
}

impl Model {
    /// How many rows the last list has, shown or not.
    pub(super) fn rows(&self) -> usize {
        self.list.as_ref().map_or(0, Vec::len)
    }

    /// Take an accepted relabel, which makes the title of four letters one longer. A row that
    /// leaves the scene loses its presses.
    pub(super) fn relabel(&mut self, variant: Variant) {
        self.labels += 1;
        self.hidden = matches!(variant, Variant::Beside | Variant::Root) && self.labels % 4 == 3;
        if self.hidden {
            self.counts.clear();
        }
    }
}

//! The lists that `aria-details` names, as a host reads them (LLP 1114.008).
use exact_core::{
    scene_delta::{ReaderProjection, StringProperty},
    SlotId,
};

/// The nodes of a term's `dt`s and of the `dd`s that describe it.
#[derive(Default)]
struct Group {
    terms: Vec<String>,
    descriptions: Vec<String>,
}

/// Each term with its descriptions in a `dl`, as in `4,5:6 7:8`.
pub(super) fn groups(reader: &ReaderProjection, list: SlotId) -> String {
    let mut groups = vec![Group::default()];
    let mut pending = vec![list];
    while let Some(slot) = pending.pop() {
        let Some(row) = reader.get(slot) else {
            continue;
        };
        let tag = row.properties.string(StringProperty::SemanticTag);
        let is = |name: &str| tag.as_ref().is_some_and(|tag| *tag == name);
        let last = groups.len() - 1;
        if is("dt") {
            if groups[last].descriptions.is_empty() {
                groups[last].terms.push(row.number.to_string());
            } else {
                groups.push(Group {
                    terms: vec![row.number.to_string()],
                    ..Group::default()
                });
            }
        } else if is("dd") {
            groups[last].descriptions.push(row.number.to_string());
        } else {
            let order = reader.child_order(slot);
            pending.extend((0..order.len()).rev().filter_map(|i| order.get(i)));
        }
    }
    groups
        .iter()
        .filter(|group| !group.terms.is_empty() && !group.descriptions.is_empty())
        .map(|group| format!("{}:{}", group.terms.join(","), group.descriptions.join(",")))
        .collect::<Vec<_>>()
        .join(" ")
}

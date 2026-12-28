//! The record of a drawing with the shapes of each item that its loops have now.

use super::{Drawing, Element};
use crate::record::*;
use std::collections::{BTreeMap, HashMap};

/// The nodes and the rows that the record holds once for an element inside a loop.
#[derive(Debug, Clone)]
pub(super) struct Template {
    node: u16,
    nodes: u16,
    rows: Vec<u16>,
    /// The group that stands at the place of the outermost loop.
    group: u16,
}

pub(super) fn templates(record: &Record, parts: &[Part]) -> BTreeMap<u32, Template> {
    let part_of = |n: u16| parts.iter().find(|p| (p.node..p.node + u16::from(p.nodes)).contains(&n));
    let template = |part: &Part| {
        let parent = |n: u16| record.nodes[usize::from(n)].parent.expect("a part stands in a group");
        let mut group = parent(part.node);
        while part_of(group).is_some() {
            group = parent(group);
        }
        let rows = record.rows.iter().zip(0..).filter(|(row, _)| row.site == part.site).map(|(_, i)| i).collect();
        (part.site, Template { node: part.node, nodes: part.nodes.into(), rows, group })
    };
    parts.iter().map(template).collect()
}

pub(super) struct Copies {
    pub record: Record,
    pub from: Vec<Option<usize>>,
    pub path_lengths: BTreeMap<u16, f32>,
}

/// Where the nodes and the rows of an element begin.
struct Copy<'a> {
    template: &'a Template,
    parent: Option<u32>,
    node: u16,
    row: u16,
}

/// Writes the nodes in document order. A record holds at most 65,535 nodes and as many rows, and the
/// items after them are not drawn.
pub(super) fn of(drawing: &Drawing, elements: &[Element<'_>]) -> Copies {
    let source = &*drawing.record;
    let mut own = HashMap::new();
    let mut groups = HashMap::<u16, Vec<usize>>::new();
    for (i, element) in elements.iter().enumerate() {
        match drawing.templates.get(&element.site) {
            Some(template) => groups.entry(template.group).or_default().push(i),
            None => _ = own.insert(element.site, i),
        }
    }
    let mut out = Copies {
        record: Record { nodes: Vec::new(), rows: Vec::new(), ..source.clone() },
        from: Vec::new(),
        path_lengths: BTreeMap::new(),
    };
    // The new places of the rows and nodes outside loops.
    let mut rows = HashMap::new();
    for (row, i) in source.rows.iter().zip(0u16..) {
        if !drawing.templates.contains_key(&row.site) {
            rows.insert(i, out.record.rows.len() as u16);
            out.record.rows.push(*row);
            out.from.push(own.get(&row.site).copied());
        }
    }
    let still = out.record.rows.len();
    let mut nodes = HashMap::new();
    let mut copies = HashMap::<u32, Copy<'_>>::new();
    let mut room = usize::from(u16::MAX) - source.nodes.len();
    let inside = |n: u16| drawing.templates.values().any(|t| (t.node..t.node + t.nodes).contains(&n));
    for (node, i) in source.nodes.iter().zip(0u16..).filter(|(_, i)| !inside(*i)) {
        let at = out.record.nodes.len() as u16;
        nodes.insert(i, at);
        let paint = |paint| moved(paint, |row| rows.get(&row).copied().unwrap_or(row));
        out.record.nodes.push(repainted(node, node.parent.map(|p| nodes[&p]), paint));
        out.path_lengths.extend(drawing.path_lengths.get(&i).map(|&units| (at, units)));
        for &e in groups.get(&i).into_iter().flatten() {
            let element = &elements[e];
            let template = &drawing.templates[&element.site];
            let (base, row) = (out.record.nodes.len() as u16, out.record.rows.len());
            if usize::from(template.nodes) > room || row + template.rows.len() > usize::from(u16::MAX) {
                room = 0;
                continue;
            }
            room -= usize::from(template.nodes);
            let parent = element.parent.and_then(|p| copies.get(&p)).map_or(at, |copy| copy.node);
            copies.insert(element.node, Copy { template, parent: element.parent, node: base, row: row as u16 });
            for &i in &template.rows {
                let Row { site, what } = source.rows[usize::from(i)];
                out.record.rows.push(Row { site, what: what.moved(|n| n - template.node + base) });
                out.from.push(Some(e));
            }
            // A paint comes from the row of this element, of a group around it in the loop, or outside.
            let paint = |paint| {
                moved(paint, |row| {
                    let mut copy = copies.get(&element.node);
                    while let Some(Copy { template, parent, row: first, .. }) = copy {
                        if let Some(place) = template.rows.iter().position(|&r| r == row) {
                            return first + place as u16;
                        }
                        copy = parent.and_then(|p| copies.get(&p));
                    }
                    rows.get(&row).copied().unwrap_or(row)
                })
            };
            for i in template.node..template.node + template.nodes {
                let parent = if i == template.node { parent } else { base };
                let node = repainted(&source.nodes[usize::from(i)], Some(parent), paint);
                out.record.nodes.push(node);
                let units = drawing.path_lengths.get(&i);
                out.path_lengths.extend(units.map(|&units| (i - template.node + base, units)));
            }
        }
    }
    for row in &mut out.record.rows[..still] {
        row.what = row.what.moved(|n| nodes[&n]);
    }
    out
}

fn moved(paint: Paint, place: impl Fn(u16) -> u16) -> Paint {
    match paint {
        Paint::Row(row) => Paint::Row(place(row)),
        paint => paint,
    }
}

fn repainted(node: &Node, parent: Option<u16>, paint: impl Fn(Paint) -> Paint) -> Node {
    let mut node = Node { parent, ..node.clone() };
    if let Some(shape) = &mut node.shape {
        (shape.fill, shape.stroke) = (paint(shape.fill), paint(shape.stroke));
    }
    node
}

//! The elements that hold a reader's paragraphs: headings, lists and quotations.
//!
//! The publisher compiles this file for text that it knows, and the browser's reader compiles it
//! for text that changes. Each lowers the runs of a line in its own way.
use exact_markdown::{Paragraph, ParagraphKind, Piece, Role};

/// Attributes in the order of their names, without the code of a map in the reader.
#[derive(Default)]
pub(crate) struct Attrs(pub(crate) Vec<(&'static str, String)>);
impl Attrs {
    pub(crate) fn insert(&mut self, name: &'static str, value: String) {
        let at = self.0.partition_point(|a| a.0 < name);
        self.0.insert(at, (name, value));
    }
    pub(crate) fn get(&self, name: &str) -> Option<&String> {
        self.0.iter().find(|a| a.0 == name).map(|a| &a.1)
    }
}

pub(crate) struct Node<T> {
    pub(crate) tag: &'static str,
    pub(crate) attrs: Attrs,
    pub(crate) text: Option<T>,
    pub(crate) children: Vec<Node<T>>,
}
impl<T> Node<T> {
    pub(crate) fn new(tag: &'static str) -> Self {
        Self {
            tag,
            attrs: Attrs::default(),
            text: None,
            children: Vec::new(),
        }
    }
    pub(crate) fn styled(tag: &'static str, style: impl Into<String>) -> Self {
        let mut node = Self::new(tag);
        let style = style.into();
        if !style.is_empty() {
            node.attrs.insert("style", style);
        }
        node
    }
}

/// How a host draws the runs inside the elements.
pub(crate) trait Lower {
    type Text;
    /// The quote bars before the text of an item's marker.
    fn bars(&self, marker: &Piece, bars: &str) -> Self::Text;
    /// One line of runs. `bars` begins each line of a quotation. An element of its own ends the
    /// line when `closed`, so its last line break adds nothing.
    fn line(&self, nodes: &mut Vec<Node<Self::Text>>, runs: &[Piece], bars: &str, closed: bool);
}

#[derive(Clone, Copy, Default)]
pub(crate) struct Markers {
    pub(crate) outside: bool,
    pub(crate) inside: bool,
}

/// A line break that the reader adds after a block.
pub(crate) fn synthetic(piece: &Piece) -> bool {
    piece.source.is_none() && piece.role == Role::Ink
}

/// Only quote bars remain in the DOM when CSS draws a list marker.
pub(crate) fn marker_parts(prefix: &str) -> (&str, &str) {
    let symbol = prefix.trim_start_matches("▎ ");
    prefix.split_at(prefix.len() - symbol.len())
}

/// `aligned` puts each marker inside its line, where it follows the alignment of the text.
pub(crate) fn structure<L: Lower>(
    lower: &L,
    blocks: Vec<Paragraph>,
    pieces: &[Piece],
    aligned: bool,
) -> Option<(Vec<Node<L::Text>>, Markers)> {
    use ParagraphKind::{Bullet, Fence, Heading, Ordered, Task};
    let mut nodes: Vec<Node<L::Text>> = Vec::new();
    let mut markers = Markers::default();
    let mut levels: Vec<(u8, f32)> = Vec::new();
    let mut quote: u8 = 0;
    // Check the parser's UTF-16 ranges and synthetic prefixes before assigning
    // a row to a paragraph. If either stream gets ahead, keep the entire flat
    // document.
    let ends_row = |p: &Piece| synthetic(p) && p.scale == 1.0;
    // The newline of a block without text joins the previous block's. Give
    // each block its own.
    let split = pieces.iter().flat_map(|p| {
        let rows = if ends_row(p) { p.text.len() } else { 1 };
        let mut piece = p.clone();
        if rows > 1 {
            piece.text.truncate(1);
        }
        std::iter::repeat_n(piece, rows)
    });
    let split: Vec<_> = split.collect();
    let mut rows = split.split_inclusive(ends_row);
    let mut blocks = blocks.into_iter().filter(|b| b.kind != Fence).peekable();
    while let Some(block) = blocks.next() {
        // The reader leaves out the last newline, which can be a whole row.
        let row = match rows.next() {
            None if blocks.peek().is_none() => &[],
            row => row?,
        };
        let (gap, mut runs) = row.split_at(row.partition_point(|p| synthetic(p) && p.scale != 1.0));
        let marker = runs
            .first()
            .filter(|p| p.source.is_none() && p.role == Role::Marker);
        let prefix = marker.map_or("", |p| p.text.as_str());
        let (bars, symbol) = marker_parts(prefix);
        let item = marker.filter(|p| p.hang);
        let range = block.range;
        let mut sources = runs.iter().filter_map(|p| p.source);
        if sources.any(|r| r.start < range.start || r.end > range.end)
            || bars.len() != usize::from(block.quote) * "▎ ".len()
            || item.is_some() != matches!(block.kind, Bullet | Ordered | Task(_))
        {
            return None;
        }
        let mut parent = &mut nodes;
        for _ in 0..quote.min(block.quote) {
            parent = &mut parent.last_mut().unwrap().children;
        }
        if quote != block.quote || item.is_none() {
            levels.clear();
        }
        let tag = if block.kind == Ordered { "ol" } else { "ul" };
        let depth = levels.partition_point(|&(depth, _)| depth < block.depth);
        parent = last_item(parent, depth);
        let continues = levels.get(depth).is_some_and(|l| l.0 == block.depth)
            && parent.last().is_some_and(|n| n.tag == tag);
        levels.truncate(depth);
        if !gap.is_empty() {
            // Keep spacing inside a loose list's previous item. Between
            // lists of different kinds the gap belongs to their parent.
            let mut target = &mut *parent;
            if continues || depth > 0 {
                let space = last_item(target, usize::from(continues)).push_mut(Node::new("div"));
                target = &mut space.children;
            }
            lower.line(target, gap, "", false);
        }
        for _ in quote..block.quote {
            let container = parent.push_mut(Node::styled("blockquote", "margin:0"));
            parent = &mut container.children;
        }
        quote = block.quote;
        if let Some(marker) = item {
            if !continues {
                let indent = marker.indent - levels.last().map_or(0.0, |l| l.1);
                let mut style = format!("margin:0;padding:0 0 0 {}px", indent as u32);
                if depth > 0 {
                    style.push_str(";text-indent:0");
                }
                parent.push(Node::styled(tag, style));
            }
            levels.push((block.depth, marker.indent));
            let list = parent.last_mut().unwrap();
            let task = matches!(block.kind, Task(_));
            let bars = (!bars.is_empty()).then(|| lower.bars(marker, bars));
            parent = list_item(list, marker, bars, symbol, aligned || task, &mut markers);
            runs = &runs[1..];
        }
        if let Heading(level) = block.kind {
            let tag = ["h1", "h2", "h3", "h4", "h5", "h6"][usize::from(level - 1)];
            let heading = parent.push_mut(Node::styled(tag, "margin:0;font:inherit"));
            parent = &mut heading.children;
        }
        let closed = item.is_some() || matches!(block.kind, Heading(_));
        lower.line(parent, runs, if item.is_some() { "" } else { bars }, closed);
    }
    rows.next().is_none().then_some((nodes, markers))
}

fn last_item<T>(mut nodes: &mut Vec<Node<T>>, levels: usize) -> &mut Vec<Node<T>> {
    for _ in 0..levels {
        let items = &mut nodes.last_mut().unwrap().children;
        nodes = &mut items.last_mut().unwrap().children;
    }
    nodes
}

fn list_item<'a, T>(
    list: &'a mut Node<T>,
    marker: &Piece,
    bars: Option<T>,
    symbol: &str,
    inline: bool,
    markers: &mut Markers,
) -> &'a mut Vec<Node<T>> {
    // Only the reader's hanging prefix reaches CSS. A quote bar is
    // decoration, separate from the item's bullet, task box or number.
    let number = symbol.trim_end_matches(['.', ')', ' ']).parse::<u32>().ok();
    let mut li = Node::new("li");
    if let Some(n) = number {
        let previous = list.children.last().and_then(|p| p.attrs.get("value"));
        if n as usize != list.children.len() + 1 || previous.is_some() {
            li.attrs.insert("value", n.to_string());
        }
    }
    let decimal = number.is_some_and(|n| symbol == format!("{n}. "));
    let inside = inline || bars.is_some() || marker.scale != 1.0;
    if inside {
        markers.inside = true;
        li.attrs.insert("data-exact-layout", "i".into());
        let mut line = Node::new("span");
        if marker.scale != 1.0 {
            // The only other scale is below one. Formatting a float would grow the reader.
            line.attrs.insert(
                "style",
                format!("font-size:0.{}em", (marker.scale * 100.0) as u32),
            );
        }
        if let Some(bars) = bars {
            let mut decoration = Node::new("span");
            decoration.attrs.insert("aria-hidden", "true".into());
            decoration.text = Some(bars);
            line.children.push(decoration);
        }
        let mut glyph = Node::new("span");
        glyph.attrs.insert("role", "none".into());
        line.children.push(glyph);
        li.children.push(line);
    } else {
        markers.outside = true;
        if list.attrs.get("data-exact-layout").is_none() {
            list.attrs.insert("data-exact-layout", "m".into());
            if list.tag == "ul" {
                // The list has its style from the start.
                let style = &mut list.attrs.0.last_mut().unwrap().1;
                style.push_str(&format!(";list-style:'{symbol}'"));
            }
        }
    }
    if !decimal && (inside || number.is_some()) {
        li.attrs.insert("style", format!("list-style:'{symbol}'"));
    }
    &mut list.children.push_mut(li).children
}

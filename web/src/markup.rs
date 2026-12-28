//! Reader pieces lower into the same elements and rows as ordinary text.
#[path = "markup-row.rs"]
pub(crate) mod row;
use crate::{
    events::Template,
    plan::Plan,
    projection::{escape, props::html_attribute},
    resource::quote,
};
use exact_kernel_style::{PropId, PropValue, StyleId};
use exact_markdown::{Atoms, LinkSyntax, Piece, Role};
use exact_plan::NodesId;
use exact_plan_kernel_helpers::{bridge, decorations};
use std::collections::BTreeMap;
#[path = "markup_tree.rs"]
mod tree;
pub(crate) use tree::Markers;
use tree::{marker_parts, structure, synthetic, Lower};

type Node = tree::Node<String>;

impl Node {
    fn decoration(text: &str, style: &str) -> Self {
        let mut node = Self::styled("span", style);
        node.attrs.insert("aria-hidden", "true".into());
        node.text = Some(text.into());
        node
    }
    fn links_allowed(&self, allowed: &impl Fn(&str) -> bool) -> bool {
        self.attrs.get("href").is_none_or(|href| allowed(href))
            && self
                .children
                .iter()
                .all(|child| child.links_allowed(allowed))
    }
    fn html(
        &self,
        site: Option<(usize, &str)>,
        serial: &mut usize,
        links: &mut Option<(&Plan, &mut Vec<String>)>,
    ) -> String {
        if let Some((plan, links)) = links {
            let href = self.attrs.get("href").map(String::as_str);
            if let Some(target) = crate::routes::local_target(plan, href) {
                links.push(target.into());
            }
        }
        let n = *serial;
        *serial += 1;
        let key = site.map_or(String::new(), |(site, suffix)| {
            format!(" data-k=\"m{site}-{n}{suffix}\"")
        });
        let attrs = self
            .attrs
            .0
            .iter()
            .map(|(k, v)| html_attribute(k, v))
            .collect::<String>();
        if self.tag == "br" {
            return format!("<br{key}{attrs}>");
        }
        format!(
            "<{}{key}{attrs}>{}{}</{}>",
            self.tag,
            self.text.as_deref().map(escape).unwrap_or_default(),
            self.children
                .iter()
                .map(|n| n.html(site, serial, links))
                .collect::<String>(),
            self.tag
        )
    }
    fn row(&self, site: usize, serial: &mut usize, suffix: &str) -> String {
        let n = *serial;
        *serial += 1;
        let content = if let Some(text) = &self.text {
            format!("text:{}", quote(text))
        } else {
            format!(
                "children:[{}]",
                crate::resource::comma(self.children.iter().map(|c| c.row(site, serial, suffix)))
            )
        };
        let attrs: BTreeMap<_, _> = self.attrs.0.iter().map(|(k, v)| (k, v)).collect();
        format!(
            "{{tag:{},key:'m{site}-{n}'{suffix},attrs:{},{content}}}",
            quote(self.tag),
            crate::sanitize::escape_inline_script(&serde_json::to_string(&attrs).unwrap())
        )
    }
}
impl Markers {
    pub(crate) fn include(&mut self, content: &Content) {
        self.outside |= content.markers.outside;
        self.inside |= content.markers.inside;
    }
}

#[derive(Default)]
pub(crate) struct Content {
    markers: Markers,
    nodes: Vec<Node>,
}
impl Content {
    pub(crate) fn links_allowed(&self, allowed: impl Fn(&str) -> bool) -> bool {
        self.nodes.iter().all(|node| node.links_allowed(&allowed))
    }

    pub(crate) fn html(
        &self,
        site: Option<(usize, &str)>,
        mut links: Option<(&Plan, &mut Vec<String>)>,
    ) -> String {
        let mut serial = 0;
        self.nodes
            .iter()
            .map(|n| n.html(site, &mut serial, &mut links))
            .collect()
    }
    pub(crate) fn rows(&self, site: usize) -> String {
        self.descriptors(site, "+k")
    }
    fn data(&self, site: usize) -> String {
        self.descriptors(site, "")
    }
    fn descriptors(&self, site: usize, suffix: &str) -> String {
        let mut serial = 0;
        format!(
            "[{}]",
            crate::resource::comma(self.nodes.iter().map(|n| n.row(site, &mut serial, suffix)))
        )
    }
}
pub(crate) fn content(plan: &Plan, site: usize) -> Result<Option<Content>, String> {
    let Some(text) = text_binding(plan, NodesId(site as u32))? else {
        return Ok(None);
    };
    let Some(source) = fixed_text(plan, text.expr)? else {
        return Err("markup needs constant text; lower its reader pieces before publishing".into());
    };
    let Some(faces) = fixed_faces(plan, site)? else {
        return Err("markup needs constant `atomFaces`".into());
    };
    parse(plan, site, &source, &faces).map(Some)
}

/// The faces of the atoms in a text as the reader takes them, or `None` when they can change.
/// A text without faces has none.
fn fixed_faces(plan: &Plan, site: usize) -> Result<Option<String>, String> {
    let Some(faces) = crate::projection::props::binding(plan, site, PropId::AtomFaces) else {
        return Ok(Some(String::new()));
    };
    crate::bindings::evaluate(plan, faces.expr)
        .map(|value| {
            let faces = PropValue::Str(decorations::atom_faces(&value)?.into());
            // The faces of a settled page have their colours read already, by this same rule.
            let painted = bridge::atom_face_paint(plan, PropId::AtomFaces, faces, &mut Vec::new());
            Ok(painted.as_str().unwrap_or_default().to_owned())
        })
        .transpose()
}

pub(crate) fn may_have_links(plan: &Plan, site: usize) -> bool {
    match content(plan, site) {
        Ok(Some(text)) => !text.links_allowed(|_| false),
        Ok(None) => false,
        Err(_) => true, // A live Markdown row can receive links with its data.
    }
}

fn fixed_text(plan: &Plan, code: exact_plan::Code) -> Result<Option<String>, String> {
    match crate::lowering::text(plan, code) {
        text @ Ok(Some(_)) => text,
        other => crate::bindings::fixed_value(plan, code)
            .map_or(other, |value| Ok(value.as_str().map(str::to_owned))),
    }
}

/// Parse settled Markdown text directly on a non-live (`!live`) static document (`LLP 1235` D4).
pub(crate) fn settled_content(
    plan: &Plan,
    site: usize,
    settled_text: &str,
    settled_faces: Option<&str>,
) -> Result<Option<Content>, String> {
    let Some(_) = text_binding(plan, NodesId(site as u32))? else {
        return Ok(None);
    };
    parse(plan, site, settled_text, settled_faces.unwrap_or_default()).map(Some)
}

fn text_binding(plan: &Plan, site: NodesId) -> Result<Option<exact_plan::BindingsRow>, String> {
    let binding = |prop| crate::plan::first_prop(plan, &plan.node(site), prop);
    let Some(markup) = binding(PropId::Markup) else {
        return Ok(None);
    };
    if !matches!(crate::lowering::text(plan, markup.expr), Ok(Some(mode)) if mode == "markdown") {
        return Err(concat!(
            "The web needs literal `markup=\"markdown\"` on the Markdown element. ",
            "Use separate `if` branches and omit `markup` in the plain text branch. ",
            "In a list row, the branches need a live resource and ",
            "`\"web_live_markdown\": true` in app.json."
        )
        .into());
    }
    if crate::projection::nodes::textarea(plan, &plan.node(site)) {
        return Ok(None);
    }
    binding(PropId::Text)
        .map(Some)
        .ok_or_else(|| "markup needs text".into())
}

pub(crate) fn preview_paragraph(plan: &Plan, site: usize) -> bool {
    crate::mode::parent(plan, &plan.node(NodesId(site as u32)))
        .is_some_and(|id| crate::events::source_selection(plan, &plan.node(id)))
}

fn parse(plan: &Plan, site: usize, source: &str, faces: &str) -> Result<Content, String> {
    let aligned = crate::mode::ancestry(plan, Some(NodesId(site as u32))).any(|id| {
        [StyleId::TextAlign, StyleId::Direction]
            .into_iter()
            .any(|style| crate::mode::style(plan, &plan.node(id), style).is_some())
    });
    let kinds = crate::projection::props::direct(plan, site, PropId::Atoms).unwrap_or_default();
    let atoms = Atoms::parse(kinds, faces);
    let press = crate::live_replies::presses_atoms(plan, site);
    let preview = preview_paragraph(plan, site);
    let read = if preview {
        exact_markdown::pieces_mapped
    } else {
        exact_markdown::pieces_with
    };
    let pieces = read(source, &atoms);
    let styled = exact_markdown::style_with(source, None, &atoms);
    let html = Html {
        press,
        links: styled.links,
    };
    let structured = structure(&html, styled.paragraphs, &pieces, aligned);
    let list_markers_in_css = structured.is_some();
    let mut content = structured.map_or_else(
        || html.flat(&pieces),
        |(nodes, markers)| Content { nodes, markers },
    );
    if preview {
        // A fixed reader ships no parser. Keep its map with the first rendered
        // child so a keyed replacement also replaces the source coordinates.
        if let Some(first) = content.nodes.first_mut() {
            let mut ranges = Vec::new();
            for piece in pieces {
                let text = if list_markers_in_css && piece.hang && piece.role == Role::Marker {
                    marker_parts(&piece.text).0
                } else {
                    &piece.text
                };
                // A line break renders as an element, so only the text on
                // either side contributes to the browser's character offset.
                let widths: Vec<_> = text.split('\n').map(|s| s.encode_utf16().count()).collect();
                if widths.iter().all(|&n| n == 0) {
                    continue;
                }
                ranges.push((
                    widths,
                    piece.source.map(|r| r.start),
                    piece.source.map(|r| r.end),
                ));
            }
            first.attrs.insert(
                "data-exact-source-ranges",
                serde_json::to_string(&(source, ranges)).unwrap(),
            );
        }
    }
    Ok(content)
}

/// Elements for text that the publisher knows.
#[derive(Default)]
struct Html {
    /// The text sends the presses on its atoms.
    press: bool,
    links: Vec<LinkSyntax>,
}
impl Lower for Html {
    type Text = String;
    fn bars(&self, _: &Piece, bars: &str) -> String {
        bars.into()
    }
    fn line(&self, nodes: &mut Vec<Node>, mut runs: &[Piece], bars: &str, closed: bool) {
        if closed && runs.len() > 1 && runs.last().is_some_and(synthetic) {
            runs = &runs[..runs.len() - 1];
        }
        self.inlines(nodes, runs, Some(bars), false);
    }
}

/// The element of a link that a page may open.
fn anchor(p: &Piece, style: &str) -> Option<Node> {
    let href = p.href.trim();
    let admitted = p.role == Role::Link
        && !href.is_empty()
        && crate::sanitize::admit_url_scheme(&p.href, crate::sanitize::UrlSink::Href, &[]).is_ok()
        && url::Url::parse("https://markup.invalid/")
            .and_then(|base| base.join(href))
            .is_ok_and(|u| matches!(u.scheme(), "http" | "https" | "mailto" | "tel"));
    if !admitted {
        return None;
    }
    let mut node = Node::styled("a", style);
    node.attrs.insert("href", href.into());
    let lower = href.to_ascii_lowercase();
    if lower.starts_with("http:") || lower.starts_with("https:") {
        node.attrs.insert("target", "_blank".into());
        node.attrs.insert("rel", "external noopener".into());
    }
    Some(node)
}

impl Html {
    fn flat(&self, pieces: &[Piece]) -> Content {
        let mut content = Content::default();
        self.inlines(&mut content.nodes, pieces, None, false);
        content
    }

    // A structured row supplies its quote prefix, empty outside quotes.
    // Flat runs own their indentation and line breaks. `label` marks the runs of one link,
    // which go inside its element.
    fn inlines(&self, nodes: &mut Vec<Node>, pieces: &[Piece], prefix: Option<&str>, label: bool) {
        let flat = prefix.is_none();
        let bars = prefix.unwrap_or_default();
        let mut paragraph = None;
        let mut index = 0;
        while let Some(p) = pieces.get(index) {
            let at = index;
            if !flat && !label {
                let runs = exact_markdown::link_runs(&self.links, &pieces[at..]);
                if runs > 1 || runs == 1 && p.text.contains('\n') {
                    if let Some(mut link) = anchor(p, "") {
                        index += runs;
                        self.inlines(&mut link.children, &pieces[at..index], prefix, true);
                        nodes.push(link);
                        continue;
                    }
                }
            }
            index += 1;
            let mut style = String::new();
            if p.scale != 1.0 {
                style.push_str(&format!("font-size:{}em;", p.scale));
            }
            if p.weight != 0 {
                style.push_str(&format!("font-weight:{};", p.weight));
            }
            style.push_if(p.italic, "font-style:italic;");
            style.push_if(p.mono, "font-family:ui-monospace,monospace;");
            style.push_if(p.strike, "text-decoration:line-through;");
            style.push_if(
                matches!(p.role, Role::Marker | Role::Quote),
                "opacity:0.62;",
            );
            style.push_if(p.hang, "display:inline-flex;justify-content:flex-end;width:40px;white-space:pre;text-indent:0;");
            if let Some(atom) = &p.atom {
                style.push_str(&crate::read_atoms::paint(atom));
            }
            // An atom without a label still has a place in the text.
            let bare = p.atom.is_some() && p.text.is_empty();
            let lines = p.text.split_inclusive('\n').chain(bare.then_some(""));
            for (i, raw) in lines.enumerate() {
                let mut line = raw.strip_suffix('\n').unwrap_or(raw);
                let link = if label { None } else { anchor(p, &style) };
                // The first line of a link's label can start with a bar of its own.
                let starts = i > 0 || at == 0 && !label;
                if link.is_none() && !bars.is_empty() && starts && line.starts_with(bars) {
                    nodes.push(Node::decoration(bars, &style));
                    line = &line[bars.len()..];
                    if line.is_empty() && !raw.ends_with('\n') {
                        continue;
                    }
                }
                let mut node = link.unwrap_or_else(|| Node::styled("span", &style));
                if let Some(atom) = &p.atom {
                    let range = p.source.filter(|_| self.press);
                    for (name, value) in crate::read_atoms::attributes(atom, range) {
                        node.attrs.insert(name, value);
                    }
                }
                let newline = raw.ends_with('\n');
                if flat && p.indent > 0.0 && paragraph.is_none() {
                    let mut indent = format!("display:block;padding-left:{}px;", p.indent);
                    indent.push_if(p.hang, "text-indent:-40px;");
                    paragraph = Some(nodes.len());
                    nodes.push(Node::styled("span", indent));
                }
                if line.is_empty() && !bare || flat && newline {
                    if !line.is_empty() {
                        node.children.push_mut(Node::new("span")).text = Some(line.into());
                    }
                    node.children.push(Node::new("br"));
                } else {
                    node.text = Some(line.into());
                }
                match paragraph {
                    Some(i) => nodes[i].children.push(node),
                    None => nodes.push(node),
                }
                if newline {
                    paragraph = None;
                    if !flat && !line.is_empty() {
                        nodes.push(Node::new("br"));
                    }
                }
            }
        }
    }
}

#[cfg(test)]
#[path = "markup_tests.rs"]
mod tests;

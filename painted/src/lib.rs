//! A hostless projection of the scene (LLP 1172.023.000).
#![forbid(unsafe_code)]
use exact_scene::{
    exgl::ExglDocument, BorderPattern, ClipRect, Font, Heading, Kind, Paint, PaintOrder, Role,
    ScrollExtent, Snapshot, Text, TextColour,
};
use std::{collections::HashMap, fmt::Write, sync::Arc};

pub type Frame = (f32, f32, f32, f32);

/// The scene's accessibility shape; unnamed structural nodes remain in it.
#[derive(Clone, Debug, PartialEq)]
pub struct Accessible {
    pub node: u32,
    pub role: Role,
    pub level: Option<u32>,
    pub name: String,
    pub platform_name: bool,
    pub frame: Frame,
    pub takes_input: bool,
    pub reachable: bool,
    pub children: Vec<Accessible>,
}

/// Scroll clipping at the snapshot's offset zero; other spatial effects remain unspecified.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Clip {
    Unspecified,
    Unclipped,
    Rectangle(Frame),
}

/// A control whose appearance the painter supplies, with the scene's control state.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RoleDrawing {
    pub role: Role,
    pub flags: u32,
}

/// What an image shows, as its node says it.
#[derive(Clone, Debug, PartialEq)]
pub struct Picture {
    /// `ImageSource`'s kind: a URL, a bundled asset, a symbol or a URL read from a cache.
    pub kind: u32,
    pub source: String,
    /// `ImageStyle`'s fit: 0 when unsaid, else CSS `object-fit` in the kernel's order from 1.
    pub fit: u32,
    pub tinted: bool,
    /// The edges that the picture is painted beyond.
    pub extend: u32,
}

/// What an `svg` element shows. Its shapes are in the drawing that the app's build made of the
/// element; the scene holds the values that follow state.
#[derive(Clone, Debug, PartialEq)]
pub struct Vector {
    /// The element's place in the app, which names its drawing.
    pub site: u32,
    /// What the element says and then what each of its parts says.
    pub parts: Vec<VectorPart>,
}

/// The values of an `svg` element or of a part of one. A colour is whether it is set (1) or is
/// a platform colour (2), then its light and dark forms.
#[derive(Clone, Debug, PartialEq)]
pub struct VectorPart {
    pub site: u32,
    /// The value of `currentColor`.
    pub current: [u32; 3],
    pub fill: [u32; 3],
    pub stroke: [u32; 3],
    /// Radius, stroke width, stroke opacity and dash offset.
    pub metrics: [f32; 4],
    /// The outline that follows state, in base64, then `;` and the dashes that do.
    pub shape: String,
}

/// What an `image` or an `svg` element shows in its box.
#[derive(Clone, Debug, PartialEq)]
pub enum Figure {
    Picture(Picture),
    Vector(Vector),
}

/// A node whose opacity is less than 1. What is in it is put together before the opacity applies
/// (CSS Color 4, `opacity`), and stands together in paint order.
#[derive(Clone, Debug, PartialEq)]
pub struct Faded {
    pub node: u32,
    pub opacity: f32,
    /// The nearest box around the node that clips its content, in [`Read::clippers`].
    pub within: Option<u32>,
    /// The nearest such node around this one.
    pub around: Option<Arc<Faded>>,
}

/// A background whose colour changes along a line, over the paint's own.
#[derive(Clone, Debug, PartialEq)]
pub struct Gradient {
    /// Where the line starts and ends, each right and down, in parts of the node's rectangle.
    pub line: [f32; 4],
    /// Each colour and how far along the line it stands, in the scene's light and dark column.
    pub stops: [Vec<(f32, u32)>; 2],
}

/// A shadow that a box casts outside itself, or that its edges cast inside it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Shadow {
    pub inset: bool,
    pub offset: [f32; 2],
    pub blur: f32,
    pub spread: f32,
    /// In the scene's light and dark column.
    pub colours: [u32; 2],
}

/// What a box has around and over its background colour. Few boxes do.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Decor {
    pub gradient: Option<Gradient>,
    /// The first is nearest the reader.
    pub shadows: Vec<Shadow>,
}

/// One node in paint order, including structural nodes with no drawing facts.
#[derive(Clone, Debug, PartialEq)]
pub struct Drawing {
    pub node: u32,
    pub rectangle: Frame,
    pub paint: Option<Paint>,
    pub patterns: u32,
    pub decor: Option<Box<Decor>>,
    pub text: Option<String>,
    /// The lines of a text that the engine laid out itself, from the box's top left corner.
    pub glyphs: Option<Box<ExglDocument>>,
    /// None leaves the font metric or colour to the platform, as the scene specifies.
    pub font: Option<Font>,
    /// Resolved heading style and semantic level; authored text style has already won.
    pub heading: Option<Box<Heading>>,
    pub colour: Option<TextColour>,
    pub figure: Option<Box<Figure>>,
    pub drawn_by_role: Option<RoleDrawing>,
    /// Something the node shows that no field here holds, such as a shadow. A painter that
    /// draws from this list refuses the node by it.
    pub unread: Option<&'static str>,
    pub clip: Clip,
    /// The nearest box around the node that clips its content, in [`Read::clippers`].
    pub within: Option<u32>,
    /// The nearest translucent node, this one or around it.
    pub faded: Option<Arc<Faded>>,
}

/// A box that clips its content, and moves it when it scrolls.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Clipper {
    pub node: u32,
    /// The nearest clipper around this one.
    pub within: Option<u32>,
    /// Its own clip alone, in window space at offset zero.
    pub clip: Frame,
    /// The width and height of what a scroller scrolls, or `None` for a box that only clips.
    pub content: Option<(f32, f32)>,
}

/// The two projections name the one revision they read.
#[derive(Clone, Debug, PartialEq)]
pub struct Read {
    pub revision: u64,
    pub accessibility: Vec<Accessible>,
    pub display: Vec<Drawing>,
    /// What the drawings are within, each after the clipper it is within.
    pub clippers: Vec<Clipper>,
    /// Covered nodes omitted from `display`; only a transition may show them.
    pub covered: Vec<u32>,
    /// Dialogs and popovers that a command opens, omitted from `display` with what is in them. The
    /// platform presents each over the page, and only its presenter knows whether it is open.
    pub layers: Vec<u32>,
    /// Nodes with `display: none`, omitted from `display` with what is in them.
    pub hidden: Vec<u32>,
    /// (node, owner) pairs omitted from `display`: the owner is the control that draws their
    /// face, the paragraph whose glyph lines hold their text, or the vector they are parts of.
    pub owned: Vec<(u32, u32)>,
}

/// A part of the scene that a view of its own shows, such as a page that a push moves, a sheet or
/// the document that they are over.
#[derive(Clone, Copy, Default)]
pub struct Part<'a> {
    /// The node that the part is, with what is in it. None is every root.
    pub top: Option<u32>,
    /// The tops of other parts, which this one leaves out with what is in them. The list has
    /// [`APART`] in the place of each.
    pub apart: &'a [u32],
}

impl Part<'_> {
    /// The nodes around one, the nearest first, as far as the part goes.
    fn around(self, s: &Snapshot, node: u32) -> impl Iterator<Item = u32> + '_ {
        std::iter::successors(Some(node), move |&node| {
            s.parent(node).filter(|_| self.top != Some(node))
        })
        .skip(1)
    }

    fn holds(self, s: &Snapshot, node: u32) -> bool {
        let last = self.around(s, node).last().unwrap_or(node);
        self.top.is_none_or(|top| top == last)
    }

    /// Whether another entry of the navigation covers the node. The view that shows a part of a
    /// page moves away with it.
    fn covers(self, s: &Snapshot, node: u32) -> bool {
        self.top.is_none() && s.navigation_covered(node)
    }
}

#[derive(Default)]
struct Accum<'a> {
    part: Part<'a>,
    display: Vec<Drawing>,
    covered: Vec<u32>,
    layers: Vec<u32>,
    hidden: Vec<u32>,
    owned: Vec<(u32, u32)>,
    faded: HashMap<u32, Arc<Faded>>,
    empty_text: Option<u32>,
    #[cfg(exact_tier2_text)]
    bad_glyphs: Option<(u32, &'static str)>,
}

impl Accum<'_> {
    #[cfg(exact_tier2_text)]
    fn glyphs(&mut self, s: &Snapshot, node: u32) -> Option<Box<ExglDocument>> {
        let (_, wire) = s.row::<exact_scene::GlyphLines>(node)?;
        exact_scene::exgl::decode_base64(wire)
            .map(Box::new)
            .map_err(|why| self.bad_glyphs.get_or_insert((node, why)))
            .ok()
    }

    #[cfg(not(exact_tier2_text))]
    fn glyphs(&mut self, _: &Snapshot, _: u32) -> Option<Box<ExglDocument>> {
        None
    }

    fn faded(&mut self, s: &Snapshot, node: u32) -> Option<Arc<Faded>> {
        let (node, opacity) = translucent(s, self.part, node)?;
        if let Some(known) = self.faded.get(&node) {
            return Some(known.clone());
        }
        let faded = Arc::new(Faded {
            node,
            opacity,
            within: clipper(s, self.part, node),
            around: self
                .part
                .around(s, node)
                .next()
                .and_then(|around| self.faded(s, around)),
        });
        self.faded.insert(node, faded.clone());
        Some(faded)
    }

    /// Whether the page draws nothing for the node and what is in it.
    fn omits(&mut self, s: &Snapshot, node: u32) -> bool {
        if self.part.apart.contains(&node) {
            // The view of that part fades it by its own opacity.
            let around = self.part.around(s, node).next();
            let faded = around.and_then(|around| self.faded(s, around));
            let within = clipper(s, self.part, node);
            self.display.push(Drawing::apart(node, within, faded));
            return true;
        }
        let list = if layer(s, node) && self.part.top != Some(node) {
            &mut self.layers
        } else if hidden(s, node) {
            &mut self.hidden
        } else {
            return false;
        };
        list.push(node);
        true
    }

    fn draw(
        &mut self,
        s: &Snapshot,
        item: &exact_scene::Item,
        kind: Kind,
        rectangle: Frame,
        heading: Option<Heading>,
        text: Option<String>,
    ) {
        let node = item.node.node;
        if !kind.drawn_by_role()
            && text.as_ref().is_some_and(|t| !t.is_empty())
            && (rectangle.2 <= 0. || rectangle.3 <= 0.)
        {
            self.empty_text.get_or_insert(node);
        }
        let glyphs = self.glyphs(s, node);
        let picture = picture(s, node).map(Figure::Picture);
        let figure = picture.or_else(|| vector(s, node, kind).map(Figure::Vector));
        let unread = unread(s, self.part, node, kind, figure.is_some());
        let faded = self.faded(s, node);
        self.display.push(Drawing {
            node,
            rectangle,
            paint: s.row::<Paint>(node).map(|(r, _)| *r),
            patterns: s.row::<BorderPattern>(node).map_or(0, |(r, _)| r.styles),
            decor: decor(s, node).map(Box::new),
            text,
            glyphs,
            font: s
                .row::<Font>(node)
                .map(|(r, _)| *r)
                .or_else(|| heading.map(|h| Font::new(node, h.size))),
            heading: heading.map(Box::new),
            colour: s.row::<TextColour>(node).map(|(r, _)| *r),
            figure: figure.map(Box::new),
            drawn_by_role: kind.drawn_by_role().then_some(RoleDrawing {
                role: kind.role(),
                flags: item.node.flags,
            }),
            unread,
            clip: s.scroll_clip(node).map_or(Clip::Unclipped, Clip::Rectangle),
            within: clipper(s, self.part, node),
            faded,
        });
    }
}

impl Drawing {
    /// Stands in the list where the view of another part is, over what is before it and under what
    /// is after it.
    fn apart(node: u32, within: Option<u32>, faded: Option<Arc<Faded>>) -> Self {
        Self {
            node,
            rectangle: (0., 0., 0., 0.),
            paint: None,
            patterns: 0,
            decor: None,
            text: None,
            glyphs: None,
            font: None,
            heading: None,
            colour: None,
            figure: None,
            drawn_by_role: None,
            unread: Some(APART),
            clip: Clip::Unclipped,
            within,
            faded,
        }
    }
}

/// [`Drawing::unread`] of the top of another part.
pub const APART: &str = "a part of the page in a view of its own";
/// [`Drawing::unread`] of what a view of its own shows.
pub const VIEWS: [&str; 4] = ["a canvas", "a native view", "a web view", "a video"];
/// [`Drawing::unread`] of a box with a shadow that [`Shadow`] does not hold: that of its text or its
/// content.
pub const SHADOW: &str = "a shadow";

fn unread(s: &Snapshot, part: Part, node: u32, kind: Kind, held: bool) -> Option<&'static str> {
    match kind {
        Kind::Svg | Kind::SvgPart if !held => Some("a vector"),
        Kind::Canvas => Some(VIEWS[0]),
        Kind::NativeView => Some(VIEWS[1]),
        Kind::WebView => Some(VIEWS[2]),
        Kind::Video => Some(VIEWS[3]),
        _ => effect(s, part, node),
    }
}

/// Whether a command opens the node over the page.
#[cfg(exact_native)]
fn layer(s: &Snapshot, node: u32) -> bool {
    s.row::<exact_scene::Dialog>(node)
        .is_some_and(|(dialog, _)| dialog.commanded != 0)
}

#[cfg(not(exact_native))]
fn layer(_: &Snapshot, _: u32) -> bool {
    false
}

/// Whether the node and what is in it have no boxes. The layout gives none to the shapes of an
/// `svg` either, and those are drawn.
fn hidden(s: &Snapshot, node: u32) -> bool {
    s.display_none(node) && whole_vector(s, node).is_none()
}

/// Only a scene for a native host carries these.
#[cfg(exact_native)]
fn effect(s: &Snapshot, part: Part, node: u32) -> Option<&'static str> {
    use exact_scene::*;
    // The view that shows a part moves it.
    let own = part.top == Some(node);
    [
        (
            s.row::<BoxShadow>(node).is_some() && shadows(s, node).is_none(),
            SHADOW,
        ),
        (s.row::<ForegroundBlur>(node).is_some(), "a blur"),
        (
            !own && s.row::<KeyframeAnim>(node).is_some(),
            "an animation",
        ),
        (layered(s, node), "a radial gradient or one over another"),
        (
            s.row::<ParagraphLinks>(node).is_some(),
            "a link in Markdown",
        ),
        (s.row::<Material>(node).is_some(), "a material"),
        (!own && s.row::<Transform>(node).is_some(), "a transform"),
    ]
    .into_iter()
    .find_map(|(shown, what)| shown.then_some(what))
}

/// All the shadows of a node, or none if one of them is of another kind.
#[cfg(exact_native)]
fn shadows(s: &Snapshot, node: u32) -> Option<Vec<Shadow>> {
    let (_, wire) = s.row::<exact_scene::BoxShadow>(node)?;
    let layers = exact_scene::shadow::decode_base64_wire(wire).ok()?;
    let own = |layer: &exact_scene::shadow::ShadowLayer| {
        (!layer.drop && !layer.glyph).then_some(Shadow {
            inset: layer.inset,
            offset: [layer.offset_x, layer.offset_y],
            blur: layer.blur,
            spread: layer.spread,
            colours: [layer.light_rgba, layer.dark_rgba],
        })
    };
    layers.iter().map(own).collect()
}

#[cfg(exact_native)]
fn gradient(s: &Snapshot, node: u32) -> Option<Gradient> {
    let (row, _) = s.row::<exact_scene::LinearGradient>(node)?;
    let stops = [&row.light, &row.dark].map(|ramp| {
        let stops = ramp.stops.iter().take(ramp.count as usize);
        stops.map(|stop| (stop.at, stop.rgba)).collect()
    });
    let line = [row.start_x, row.start_y, row.end_x, row.end_y];
    Some(Gradient { line, stops })
}

#[cfg(exact_native)]
fn decor(s: &Snapshot, node: u32) -> Option<Decor> {
    let decor = Decor {
        gradient: gradient(s, node),
        shadows: shadows(s, node).unwrap_or_default(),
    };
    (decor != Decor::default()).then_some(decor)
}

#[cfg(not(exact_native))]
fn decor(_: &Snapshot, _: u32) -> Option<Decor> {
    None
}

/// Whether a background has more to it than [`Gradient`] holds.
#[cfg(all(exact_native, exact_background_layers))]
fn layered(s: &Snapshot, node: u32) -> bool {
    s.row::<exact_scene::LinearGradient>(node)
        .is_some_and(|(row, _)| (row.radial | row.conic | row.repeating | row.above_count) != 0)
}

#[cfg(all(exact_native, not(exact_background_layers)))]
fn layered(_: &Snapshot, _: u32) -> bool {
    false
}

/// The nearest node whose opacity is less than 1, this one or around it, and that opacity.
#[cfg(exact_native)]
fn translucent(s: &Snapshot, part: Part, node: u32) -> Option<(u32, f32)> {
    use exact_scene::Effect;
    if s.rows::<Effect>().is_empty() {
        return None;
    }
    let mut around = std::iter::once(node).chain(part.around(s, node));
    around.find_map(|node| {
        // The view that shows a part fades it.
        if part.top == Some(node) {
            return None;
        }
        let (row, _) = s.row::<Effect>(node)?;
        (row.opacity < 1.).then_some((node, row.opacity))
    })
}

#[cfg(not(exact_native))]
fn translucent(_: &Snapshot, _: Part, _: u32) -> Option<(u32, f32)> {
    None
}

#[cfg(not(exact_native))]
fn effect(_: &Snapshot, _: Part, _: u32) -> Option<&'static str> {
    None
}

#[cfg(exact_canvas_images)]
fn picture(s: &Snapshot, node: u32) -> Option<Picture> {
    let (row, source) = s.row::<exact_scene::ImageSource>(node)?;
    let style = s.row::<exact_scene::ImageStyle>(node).map(|(r, _)| *r);
    let style = style.unwrap_or_default();
    Some(Picture {
        kind: row.kind,
        source: source.clone(),
        fit: style.fit,
        tinted: style.tint != 0,
        extend: style.extend,
    })
}

#[cfg(not(exact_canvas_images))]
fn picture(_: &Snapshot, _: u32) -> Option<Picture> {
    None
}

/// Only the scene of a build whose app has vectors carries these.
#[cfg(exact_vectors)]
fn vector(s: &Snapshot, node: u32, kind: Kind) -> Option<Vector> {
    if kind != Kind::Svg {
        return None;
    }
    let (root, _) = s.row::<exact_scene::VectorPaint>(node)?;
    let mut parts = vec![];
    let mut left = vec![node];
    while let Some(node) = left.pop() {
        let rows = s.row::<exact_scene::VectorPaint>(node);
        parts.extend(rows.map(|(row, shape)| VectorPart {
            site: row.site,
            current: [row.current, row.light, row.dark],
            fill: [row.fill, row.fill_light, row.fill_dark],
            stroke: [row.stroke, row.stroke_light, row.stroke_dark],
            metrics: [
                row.radius,
                row.stroke_width,
                row.stroke_opacity,
                row.dash_offset,
            ],
            shape: shape.clone(),
        }));
        left.extend(s.item(node)?.children.iter().rev());
    }
    let site = root.site;
    Some(Vector { site, parts })
}

#[cfg(not(exact_vectors))]
fn vector(_: &Snapshot, _: u32, _: Kind) -> Option<Vector> {
    None
}

/// The vector that a part is drawn in.
#[cfg(exact_vectors)]
fn whole_vector(s: &Snapshot, node: u32) -> Option<u32> {
    let kind = |node| s.item(node).and_then(|item| Kind::of(item.node.kind));
    if kind(node) != Some(Kind::SvgPart) {
        return None;
    }
    std::iter::successors(s.parent(node), |&node| s.parent(node))
        .find(|&node| kind(node) == Some(Kind::Svg))
        .filter(|&node| s.row::<exact_scene::VectorPaint>(node).is_some())
}

#[cfg(not(exact_vectors))]
fn whole_vector(_: &Snapshot, _: u32) -> Option<u32> {
    None
}

fn clipper(s: &Snapshot, part: Part, node: u32) -> Option<u32> {
    if s.rows::<ClipRect>().is_empty() {
        return None;
    }
    part.around(s, node)
        .find(|&node| s.row::<ClipRect>(node).is_some())
}

/// The clippers that `display` names, and those around them.
fn clippers(s: &Snapshot, part: Part, display: &[Drawing]) -> Vec<Clipper> {
    let mut out: Vec<Clipper> = Vec::new();
    let mut known = std::collections::HashSet::new();
    let mut last = None;
    for drawing in display {
        if drawing.within == last {
            continue;
        }
        last = drawing.within;
        let new = std::iter::successors(last, |&node| clipper(s, part, node))
            .take_while(|node| known.insert(*node));
        let start = out.len();
        out.extend(new.filter_map(|node| {
            let (x, y, ..) = s.window_frame(node)?;
            let (r, _) = s.row::<ClipRect>(node)?;
            Some(Clipper {
                node,
                within: clipper(s, part, node),
                clip: (x + r.x, y + r.y, r.width, r.height),
                content: s
                    .row::<ScrollExtent>(node)
                    .map(|(r, _)| (r.width, r.height)),
            })
        }));
        out[start..].reverse();
    }
    out
}

/// The paragraph whose glyph lines hold a run's text. A run with its own background keeps its
/// place, and its empty frame is refused.
#[cfg(exact_tier2_text)]
fn paragraph(s: &Snapshot, node: u32) -> Option<u32> {
    let text = |node| {
        s.item(node)
            .is_some_and(|i| i.node.kind == Kind::Text as u32)
    };
    if !text(node) || s.row::<Paint>(node).is_some() {
        return None;
    }
    std::iter::successors(s.parent(node), |&node| s.parent(node))
        .take_while(|&node| text(node))
        .find(|&node| s.row::<exact_scene::GlyphLines>(node).is_some())
}

#[cfg(not(exact_tier2_text))]
fn paragraph(_: &Snapshot, _: u32) -> Option<u32> {
    None
}

// Even an empty text row separates the runs on a control's face.
fn append_text(s: &Snapshot, node: u32, face: &mut Option<String>) {
    if let Some((_, text)) = s.row::<Text>(node) {
        if let Some(out) = face {
            out.push(' ');
            out.push_str(text);
        } else {
            *face = Some(text.clone());
        }
    }
}

fn walk_node(
    s: &Snapshot,
    node: u32,
    mut out: Option<&mut Accum>,
    mut owner: Option<usize>,
) -> Result<Accessible, String> {
    let missing =
        || format!("node {node} lacks its role, name or frame; publish the missing scene fact");
    let item = s.item(node).ok_or_else(missing)?;
    let role = s.role(node).ok_or_else(missing)?;
    let name = s.content_name(node).ok_or_else(missing)?;
    let frame = s.window_frame(node).ok_or_else(missing)?;
    let heading = s.row::<Heading>(node).map(|(r, _)| *r);
    let mut control = None;
    if out.as_deref_mut().is_some_and(|acc| acc.omits(s, node)) {
        out = None;
    }
    if let Some(acc) = out.as_deref_mut() {
        let kind = Kind::of(item.node.kind).ok_or_else(missing)?;
        if let Some(index) = owner {
            append_text(s, node, &mut acc.display[index].text);
        }
        if acc.part.covers(s, node) {
            acc.covered.push(node);
        } else if let Some(index) = owner {
            acc.owned.push((node, acc.display[index].node));
        } else if let Some(whole) = paragraph(s, node).or_else(|| whole_vector(s, node)) {
            acc.owned.push((node, whole));
        } else {
            if kind.drawn_by_role() {
                control = Some(acc.display.len());
                owner = control;
            }
            let text = s.row::<Text>(node).map(|(_, t)| t.clone());
            acc.draw(s, item, kind, frame, heading, text);
        }
    }
    let mut children = Vec::with_capacity(item.children.len());
    for &child in &item.children {
        children.push(walk_node(s, child, out.as_deref_mut(), owner)?);
    }
    if let (Some(index), Some(acc)) = (control, out) {
        let face = &mut acc.display[index].text;
        if face.as_deref() == Some("") {
            *face = None;
        }
    }
    Ok(Accessible {
        node,
        role,
        level: heading.map(|h| h.level),
        platform_name: role == Role::Button && name.is_empty(),
        name,
        frame,
        takes_input: s.takes_input(node),
        reachable: !s.inert(node),
        children,
    })
}

fn walk_roots(s: &Snapshot, mut acc: Option<&mut Accum>) -> Result<Vec<Accessible>, String> {
    if s.header.revision == 0 {
        return Err("no scene revision applied; apply a whole snapshot before reading it".into());
    }
    let top = acc.as_deref().and_then(|acc| acc.part.top);
    let tops = top.as_ref().map_or(s.roots(), std::slice::from_ref);
    let mut out = Vec::with_capacity(tops.len());
    for &node in tops {
        out.push(walk_node(s, node, acc.as_deref_mut(), None)?);
    }
    Ok(out)
}

/// Accessibility remains readable when drawing needs a fact not yet published.
pub fn read_accessibility(s: &Snapshot) -> Result<Vec<Accessible>, String> {
    walk_roots(s, None)
}

fn face_text(s: &Snapshot, node: u32, out: &mut Option<String>) {
    if hidden(s, node) {
        return;
    }
    append_text(s, node, out);
    for &child in &s.item(node).unwrap().children {
        face_text(s, child, out);
    }
}

fn read_paint_ordered(s: &Snapshot, out: &mut Accum) -> Result<(), String> {
    let mut owners = std::collections::HashMap::new();
    let mut omitted = std::collections::HashSet::new();
    for node in s.paint_order() {
        if !out.part.holds(s, node) {
            continue;
        }
        if s.parent(node).is_some_and(|p| omitted.contains(&p)) || out.omits(s, node) {
            omitted.insert(node);
            continue;
        }
        let item = s.item(node).ok_or("missing node; publish the node")?;
        let kind = Kind::of(item.node.kind).ok_or("missing kind; publish its scene kind")?;
        if out.part.covers(s, node) {
            out.covered.push(node);
            continue;
        }
        let owner = s.parent(node).and_then(|p| owners.get(&p).copied());
        if !item.children.is_empty() {
            if let Some(control) = owner.or_else(|| kind.drawn_by_role().then_some(node)) {
                owners.insert(node, control);
            }
        }
        if let Some(control) = owner {
            out.owned.push((node, control));
            continue;
        }
        if let Some(whole) = paragraph(s, node).or_else(|| whole_vector(s, node)) {
            out.owned.push((node, whole));
            continue;
        }
        let frame = s
            .window_frame(node)
            .ok_or("missing frame; publish the node")?;
        let text = if kind.drawn_by_role() {
            let mut face = None;
            face_text(s, node, &mut face);
            face.filter(|text| !text.is_empty())
        } else {
            s.row::<Text>(node).map(|(_, t)| t.clone())
        };
        let heading = s.row::<Heading>(node).map(|(r, _)| *r);
        out.draw(s, item, kind, frame, heading, text);
    }
    Ok(())
}

fn count_display(s: &Snapshot, node: u32) -> usize {
    if s.navigation_covered(node) || layer(s, node) || hidden(s, node) {
        return 0;
    }
    let Some(item) = s.item(node) else {
        return 0;
    };
    if Kind::of(item.node.kind).is_some_and(Kind::drawn_by_role) {
        return 1;
    }
    1 + item
        .children
        .iter()
        .map(|&c| count_display(s, c))
        .sum::<usize>()
}

/// Read the applied records at scroll offset zero; live offsets await observations.
pub fn read(s: &Snapshot) -> Result<Read, String> {
    read_part(s, Part::default())
}

/// Reads as [`read`] does what one part of the scene draws. Places are those in the whole scene.
/// A top that another entry of the navigation covers is read too, because its view can show it.
pub fn read_part(s: &Snapshot, part: Part) -> Result<Read, String> {
    // Without colour roles in the scene, every colour is literal. A phone's has none.
    #[cfg(not(any(target_os = "android", target_os = "ios", exact_no_scene_colours)))]
    s.require_literal_colours("painted")?;
    if part.top.is_some_and(|top| s.item(top).is_none()) {
        return Err("the scene has no such part".into());
    }
    let mut acc = Accum {
        part,
        ..Accum::default()
    };
    if part.top.is_none() {
        acc.display
            .reserve_exact(s.roots().iter().map(|&n| count_display(s, n)).sum());
    }
    // Without stacking ranks, drawing and accessibility share one structural walk.
    let accessibility = if s.rows::<PaintOrder>().is_empty() {
        walk_roots(s, Some(&mut acc))?
    } else {
        let out = read_accessibility(s)?;
        read_paint_ordered(s, &mut acc)?;
        out
    };
    #[cfg(exact_tier2_text)]
    if let Some((node, why)) = acc.bad_glyphs {
        return Err(format!(
            "text node {node} has unreadable glyph lines: {why}"
        ));
    }
    if let Some(node) = acc.empty_text {
        return Err(format!(
            "text node {node} has an empty frame; publish text placement before drawing it"
        ));
    }
    Ok(Read {
        revision: s.header.revision,
        accessibility,
        clippers: clippers(s, part, &acc.display),
        display: acc.display,
        covered: acc.covered,
        layers: acc.layers,
        hidden: acc.hidden,
        owned: acc.owned,
    })
}

#[inline]
fn push_u32(out: &mut String, mut n: u32) {
    let mut buf = [0u8; 10];
    let mut i = 10;
    while {
        i -= 1;
        buf[i] = b'0' + (n % 10) as u8;
        n /= 10;
        n != 0
    } {}
    out.push_str(std::str::from_utf8(&buf[i..]).expect("ascii"));
}

#[inline]
fn push_frame(out: &mut String, (x, y, w, h): Frame) {
    out.push('(');
    for (idx, v) in [x, y, w, h].into_iter().enumerate() {
        if idx > 0 {
            out.push_str(", ");
        }
        if v.is_sign_positive() && v.fract() == 0.0 && v < 1_000_000.0 {
            push_u32(out, v as u32);
            out.push_str(".0");
        } else {
            write!(out, "{v:?}").unwrap();
        }
    }
    out.push(')');
}

#[inline]
fn push_quoted(out: &mut String, s: &str) {
    if s.bytes()
        .all(|b| (0x20..=0x7e).contains(&b) && !matches!(b, b'"' | b'\\' | b'\''))
    {
        out.push('"');
        out.push_str(s);
        out.push('"');
    } else {
        write!(out, "{s:?}").unwrap();
    }
}

fn push_opt<T: std::fmt::Debug>(out: &mut String, label: &str, v: &Option<T>) {
    let _ = match v {
        Some(x) => write!(out, "{label}Some({x:?})"),
        None => write!(out, "{label}None"),
    };
}

impl Read {
    /// Stable text of roles, names, window bounds, gates and the child relation.
    pub fn accessibility_text(&self) -> String {
        fn write_nodes(out: &mut String, nodes: &[Accessible], depth: usize) {
            for n in nodes {
                for _ in 0..depth {
                    out.push_str("  ");
                }
                push_u32(out, n.node);
                write!(out, " {:?} ", n.role).unwrap();
                push_quoted(out, &n.name);
                out.push(' ');
                push_frame(out, n.frame);
                out.push_str(match (n.takes_input, n.reachable) {
                    (true, true) => " input=true reachable=true\n",
                    (true, false) => " input=true reachable=false\n",
                    (false, true) => " input=false reachable=true\n",
                    (false, false) => " input=false reachable=false\n",
                });
                if let Some(level) = n.level {
                    writeln!(out, "{:width$}level={level}", "", width = depth * 2 + 2).unwrap();
                }
                if n.platform_name {
                    writeln!(out, "{:width$}name=platform", "", width = depth * 2 + 2).unwrap();
                }
                write_nodes(out, &n.children, depth + 1);
            }
        }
        let total = self.display.len() + self.owned.len() + self.covered.len();
        let mut out =
            String::with_capacity(total.max(self.accessibility.len()).saturating_mul(112));
        write_nodes(&mut out, &self.accessibility, 0);
        out
    }

    /// Stable text, one node per line in paint order.
    pub fn display_text(&self) -> String {
        let cap = self.display.len().saturating_mul(160)
            + self.covered.len().saturating_mul(8)
            + self.owned.len().saturating_mul(14);
        let mut out = String::with_capacity(cap);
        for d in &self.display {
            push_u32(&mut out, d.node);
            out.push(' ');
            push_frame(&mut out, d.rectangle);
            push_opt(&mut out, " paint=", &d.paint);
            out.push_str(" patterns=");
            push_u32(&mut out, d.patterns);
            if let Some(decor) = &d.decor {
                write!(out, " decor={decor:?}").unwrap();
            }
            if let Some(t) = &d.text {
                out.push_str(" text=Some(");
                push_quoted(&mut out, t);
                out.push(')');
            } else {
                out.push_str(" text=None");
            }
            if let Some(glyphs) = &d.glyphs {
                write!(out, " lines={}", glyphs.lines.len()).unwrap();
            }
            push_opt(&mut out, " font=", &d.font);
            push_opt(&mut out, " colour=", &d.colour);
            if let Some(figure) = &d.figure {
                write!(out, " figure={figure:?}").unwrap();
            }
            push_opt(&mut out, " role=", &d.drawn_by_role);
            if let Some(faded) = &d.faded {
                write!(out, " faded={faded:?}").unwrap();
            }
            match d.clip {
                Clip::Unclipped => out.push_str(" clip=Unclipped\n"),
                Clip::Unspecified => out.push_str(" clip=Unspecified\n"),
                Clip::Rectangle(r) => {
                    out.push_str(" clip=Rectangle(");
                    push_frame(&mut out, r);
                    out.push_str(")\n");
                }
            }
        }
        if !self.covered.is_empty() {
            writeln!(out, "covered={:?}", self.covered).unwrap();
        }
        if !self.layers.is_empty() {
            writeln!(out, "layers={:?}", self.layers).unwrap();
        }
        if !self.hidden.is_empty() {
            writeln!(out, "hidden={:?}", self.hidden).unwrap();
        }
        if !self.owned.is_empty() {
            writeln!(out, "owned={:?}", self.owned).unwrap();
        }
        out
    }

    /// A rasterizer must not mistake an unspecified clip for no clip.
    pub fn require_clips(&self) -> Result<(), String> {
        if self.display.iter().any(|d| d.clip == Clip::Unspecified) {
            Err(
                "clip facts are unspecified; publish clip and spatial records before rasterizing"
                    .into(),
            )
        } else {
            Ok(())
        }
    }
}

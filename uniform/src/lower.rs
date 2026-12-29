use crate::{
    Gradient, LetterKey, Outline, Pictures, Shadow, Vectors,
    picture::{Fit, RasterKey},
};
use exact_painted::{APART, Clip, Clipper, Drawing, Figure};
use exact_scene::{
    Paint,
    exgl::{ExglDocument, ExglRun},
};
use exact_uniform_text::{Face, GlyphKey, crossing, line_through};
use std::{ops::Range, sync::Arc};

/// Which of the scene's two colour columns is drawn.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Scheme {
    Light,
    Dark,
}

impl Scheme {
    /// The colour of what has none of its own.
    pub(crate) fn ink(self) -> u32 {
        match self {
            Self::Light => 0x000000ff,
            Self::Dark => 0xffffffff,
        }
    }
}

/// The horizontal and vertical radii of a box's corners, each in the order top-left,
/// top-right, bottom-right, bottom-left.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Corners {
    pub x: [f32; 4],
    pub y: [f32; 4],
}

/// A box with rounded corners: its left, top, right and bottom edges in device pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Shape {
    pub edges: [f32; 4],
    pub corners: Corners,
}

/// One fill: `outer` less `hole`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Quad {
    pub outer: Shape,
    /// The padding box when the fill is a border. Empty for a background.
    pub hole: Shape,
    /// The index of its group in the page.
    pub group: u32,
    /// Red, green, blue and alpha, not premultiplied.
    pub colour: [u8; 4],
}

/// One glyph, with its origin on a whole device pixel.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Glyph {
    pub key: GlyphKey,
    /// Where the pen stands on the baseline, right and down.
    pub origin: [i32; 2],
    /// The index of its group in the page.
    pub group: u32,
    /// Red, green, blue and alpha, not premultiplied.
    pub colour: [u8; 4],
}

/// One fill or stroke of a vector.
#[derive(Clone, Debug, PartialEq)]
pub struct Outlined {
    pub outline: Arc<Outline>,
    /// The device pixel that the outline's own positions are from.
    pub origin: [i32; 2],
    /// The index of its group in the page.
    pub group: u32,
    /// Red, green, blue and alpha, not premultiplied.
    pub colour: [u8; 4],
}

/// One picture in its box.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Image {
    pub key: RasterKey,
    /// The raster's first pixel is the one that holds the top left corner.
    pub shape: Shape,
    /// The index of its group in the page.
    pub group: u32,
}

/// One thing drawn.
#[derive(Clone, Debug, PartialEq)]
pub enum Item {
    Quad(Quad),
    Glyph(Glyph),
    Outlined(Outlined),
    Image(Image),
    Gradient(Gradient),
    Shadow(Shadow),
}

/// What moves together under one clip (LLP 1172.023.007 D6). Positions are those of a page
/// that is not scrolled.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Group {
    /// The node whose content this is, or 0 for the page's own.
    pub node: u32,
    /// The index of the group that the clip moves with.
    pub within: usize,
    pub clip: [f32; 4],
    /// Those of the clip.
    pub corners: Corners,
    /// Whether the content moves in the clip.
    pub scrolls: bool,
}

/// Everything a page draws, in paint order, in device pixels.
#[derive(Clone, Debug, PartialEq)]
pub struct Page {
    pub items: Vec<Item>,
    /// The page's own group, then each group after the one it is within.
    pub groups: Vec<Group>,
    /// Each after the one it is in, and otherwise in paint order.
    pub fades: Vec<Fade>,
    /// The parts of the page that views of their own show, in paint order.
    pub apart: Vec<Apart>,
    /// The pictures that are not drawn, as the host did not have them.
    pub lacks: Vec<Lack>,
}

/// Where a picture belongs that the host did not have when the page was lowered.
#[derive(Clone, Debug, PartialEq)]
pub struct Lack {
    pub source: String,
    pub edges: [f32; 4],
    /// The index of the group that it is in.
    pub group: usize,
}

/// A part of the page that a view of its own shows.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Apart {
    pub node: u32,
    /// How many items are under that view. The others are over it.
    pub over: usize,
    /// The index of the group that it is in.
    pub group: usize,
}

/// Items that are put together before an opacity applies to them.
#[derive(Clone, Debug, PartialEq)]
pub struct Fade {
    pub items: Range<usize>,
    pub opacity: u8,
    /// The index of the group that the translucent box is in.
    pub group: u32,
}

/// Each group's offset and clip when `scrolled` gives how far, in device pixels, a node's
/// content has moved right and down.
pub(crate) fn placed(groups: &[Group], scrolled: impl Fn(u32) -> [i32; 2]) -> Vec<Placed> {
    let base = Placed {
        offset: [0.; 2],
        clip: UNCLIPPED,
        edges: UNCLIPPED,
        round: 0,
        next: 0,
    };
    placed_in(groups, base, scrolled)
}

/// The same for a page that is placed itself.
pub(crate) fn placed_in(
    groups: &[Group],
    base: Placed,
    scrolled: impl Fn(u32) -> [i32; 2],
) -> Vec<Placed> {
    let mut out: Vec<Placed> = Vec::with_capacity(groups.len());
    for group in groups {
        let around = out.get(group.within).copied().unwrap_or(base);
        let [x, y] = around.offset;
        let edges: [f32; 4] = std::array::from_fn(|i| group.clip[i] + [x, y][i % 2]);
        let rounded = group.corners != Corners::default();
        let moved = scrolled(group.node).map(|by| by as f32);
        out.push(Placed {
            offset: [x + moved[0], y + moved[1]],
            // A rounded box cuts by itself what is in the pixels of its edges.
            clip: std::array::from_fn(|i| match (i, rounded) {
                (0 | 1, true) => edges[i].floor().max(around.clip[i]),
                (0 | 1, false) => edges[i].max(around.clip[i]),
                (_, true) => edges[i].ceil().min(around.clip[i]),
                (_, false) => edges[i].min(around.clip[i]),
            }),
            edges,
            round: if rounded { out.len() } else { around.round },
            next: around.round,
        });
    }
    out
}

/// Where a page is that is moved, and that shows only in `clip`.
pub(crate) fn base(at: [i32; 2], clip: [i32; 4]) -> Placed {
    Placed {
        offset: at.map(|by| by as f32),
        clip: clip.map(|edge| edge as f32),
        edges: UNCLIPPED,
        round: 0,
        next: 0,
    }
}

/// Where a group is drawn: added to each position in it, and the clip on the screen.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(crate) struct Placed {
    pub offset: [f32; 2],
    pub clip: [f32; 4],
    /// The edges of its own clip alone.
    pub edges: [f32; 4],
    /// The index of the nearest group with a rounded clip, this one or around it, or 0.
    pub round: usize,
    /// That of the nearest one around this.
    pub next: usize,
}

impl Placed {
    /// How far a box in the group is from the screen and from the clip, in parts of the screen.
    pub(crate) fn away(&self, edges: [f32; 4], screen: [f32; 2]) -> f32 {
        let axis = |axis: usize| {
            let start = edges[axis] + self.offset[axis];
            let end = edges[axis + 2] + self.offset[axis];
            let gap = |from: f32, to: f32| (from - end).max(start - to).max(0.);
            gap(0., screen[axis]).max(gap(self.clip[axis], self.clip[axis + 2])) / screen[axis]
        };
        axis(0).max(axis(1))
    }
}

/// The tallest font drawn from the atlas, in device pixels. A larger glyph would fill it.
const TALLEST: f32 = 512.;

/// `ImageSource`'s kind for a symbol.
const SYMBOL: u32 = 2;

/// The widest and tallest picture that every device's textures hold, in device pixels.
const WIDEST: u32 = 8192;

/// Clips nothing. Finite, so that arithmetic on it is defined on every GPU.
pub(crate) const UNCLIPPED: [f32; 4] = [-16_777_216., -16_777_216., 16_777_216., 16_777_216.];

/// A position in device pixels, to a 256th of one. At 2.75 of them a point a box that is as wide as
/// the screen is otherwise a hair narrower, and does not cover it.
fn on_device(position: f32, scale: f32) -> f32 {
    (position * scale * 256.).round() / 256.
}

impl Shape {
    /// The scene's box in device pixels. Radii that overlap are reduced together
    /// (CSS Backgrounds 3 §5.5).
    fn border_box((x, y, w, h): exact_painted::Frame, p: &Paint, scale: f32) -> Self {
        let mut corners = Corners {
            x: [
                p.top_left_x,
                p.top_right_x,
                p.bottom_right_x,
                p.bottom_left_x,
            ],
            y: [
                p.top_left_y,
                p.top_right_y,
                p.bottom_right_y,
                p.bottom_left_y,
            ],
        };
        let (rx, ry) = (corners.x, corners.y);
        let fit = [
            (w, rx[0] + rx[1]),
            (w, rx[3] + rx[2]),
            (h, ry[0] + ry[3]),
            (h, ry[1] + ry[2]),
        ]
        .into_iter()
        .filter(|(side, radii)| radii > side)
        .fold(1f32, |fit, (side, radii)| fit.min(side / radii));
        for radius in corners.x.iter_mut().chain(&mut corners.y) {
            *radius *= fit * scale;
        }
        Self {
            edges: [x, y, x + w, y + h].map(|edge| on_device(edge, scale)),
            corners,
        }
    }

    /// The box inside borders of these widths (top, right, bottom, left): each radius less
    /// the width beside it (CSS Backgrounds 3 §5.2).
    fn inset(self, [top, right, bottom, left]: [f32; 4]) -> Self {
        let less = |radii: [f32; 4], widths: [f32; 4]| {
            std::array::from_fn(|i| (radii[i] - widths[i]).max(0.))
        };
        let [l, t, r, b] = self.edges;
        let (l, t) = (l + left, t + top);
        Self {
            edges: [l, t, (r - right).max(l), (b - bottom).max(t)],
            corners: Corners {
                x: less(self.corners.x, [left, right, right, left]),
                y: less(self.corners.y, [top, top, bottom, bottom]),
            },
        }
    }

    pub(crate) fn is_empty(&self) -> bool {
        let [l, t, r, b] = self.edges;
        r <= l || b <= t
    }
}

/// The bits of a run's decorations for a line under it and one through it.
const UNDERLINE: u8 = 1;
const LINE_THROUGH: u8 = 2;

/// The lines that go under a run's letters and over them, in whole device pixels down. CSS leaves
/// their places open, and these are Chrome's.
fn rules(
    run: &ExglRun,
    letters: &[Item],
    corner: [f32; 2],
    scale: f32,
    group: u32,
    colour: [u8; 4],
) -> [Vec<Item>; 2] {
    let [mut under, mut over] = [vec![], vec![]];
    let Some(first) = run.glyphs.first().filter(|_| run.decorations != 0) else {
        return [under, over];
    };
    let line = |left: f32, top: f32, right: f32, thickness: f32| {
        Item::Quad(Quad {
            outer: Shape {
                edges: [left, top, right, top + thickness],
                ..Shape::default()
            },
            hole: Shape::default(),
            group,
            colour,
        })
    };
    let size = f32::from_bits(run.size_bits);
    let baseline = ((corner[1] + first.y) * scale + 0.5).floor();
    let ends = run
        .glyphs
        .iter()
        .map(|glyph| [glyph.x, glyph.x + glyph.advance]);
    let ends = ends.fold([f32::MAX, f32::MIN], |[left, right], [start, end]| {
        [left.min(start), right.max(end)]
    });
    let [left, right] = ends.map(|x| (corner[0] + x) * scale);
    let [middle, long] = line_through(size).map(|length| length * scale);
    let thickness = long.floor().max(1.);
    if run.decorations & UNDERLINE != 0 {
        let below = (long / 2.).ceil().max(1.);
        // A letter that crosses the line stands in a gap (CSS Text Decoration 4,
        // `text-decoration-skip-ink`). On each side the gap is wider than its ink by the line's
        // thickness, up to 13 device pixels.
        let clear = thickness.min(13.);
        let within = [below, below + thickness].map(f64::from);
        let gap = |letter: &Item| {
            let Item::Glyph(glyph) = letter else {
                return None;
            };
            let [from, to] = crossing(&glyph.key, within)?.map(|x| x as f32);
            let edges = [from - clear, to + clear];
            Some(edges.map(|x| (glyph.origin[0] as f32 + x - 0.5).ceil()))
        };
        let mut gaps: Vec<_> = letters.iter().filter_map(gap).collect();
        gaps.sort_by(|a, b| a[0].total_cmp(&b[0]));
        let mut from = left;
        for [start, end] in gaps.into_iter().chain([[right, right]]) {
            if start.min(right) > from {
                under.push(line(from, baseline + below, start.min(right), thickness));
            }
            from = from.max(end);
        }
    }
    if run.decorations & LINE_THROUGH != 0 {
        let top = (baseline - middle - thickness / 2. + 0.5).floor();
        over.push(line(left, top, right, thickness));
    }
    [under, over]
}

/// The glyphs of a text whose box has its top left corner at `corner`, in points. A glyph
/// stands on a quarter of a device pixel across and a whole one down, so that a line's letters
/// keep their spacing and share a sharp baseline.
fn glyphs(
    text: &ExglDocument,
    corner: [f32; 2],
    scale: f32,
    group: u32,
    colour: [u8; 4],
    pictures: &Pictures,
    out: &mut Vec<Item>,
) -> Result<(), String> {
    for run in text.lines.iter().flat_map(|line| &line.runs) {
        let face = Face::of(run.face_index);
        if let Some(absent) = face.absent() {
            return Err(format!("text {absent}"));
        }
        if run.decorations & !(UNDERLINE | LINE_THROUGH) != 0 {
            return Err("text with a line of another kind".into());
        }
        let size = f32::from_bits(run.size_bits);
        if size * scale > TALLEST {
            return Err(format!("text taller than {TALLEST} device pixels"));
        }
        let colour = match run.color_rgba {
            0 => colour,
            own => own.to_be_bytes(),
        };
        let letters = out.len();
        for glyph in &run.glyphs {
            if glyph.gid == 0 && face.platform().is_none() {
                let missing = text.source_text[glyph.source_start as usize..]
                    .chars()
                    .next();
                match missing.filter(|ch| !ch.is_whitespace() && !ch.is_control()) {
                    Some(ch) => return Err(format!("{ch:?}, which its font does not hold,")),
                    None => continue,
                }
            }
            let quarters = ((corner[0] + glyph.x) * scale * 4. + 0.5).floor() as i32;
            let baseline = ((corner[1] + glyph.y) * scale + 0.5).floor() as i32;
            let key = GlyphKey {
                face,
                glyph: glyph.gid,
                size: run.size_bits,
                scale: scale.to_bits(),
                quarter: quarters.rem_euclid(4) as u8,
            };
            let origin = [quarters.div_euclid(4), baseline];
            if face.platform().is_some() {
                let named = LetterKey {
                    face: run.face_index,
                    size: run.size_bits,
                    glyph: glyph.gid,
                };
                let letter = pictures
                    .find_letter(&named)
                    .ok_or("text in a font that the host did not give")?;
                out.extend(letter.item(key, origin, group, colour));
                continue;
            }
            out.push(Item::Glyph(Glyph {
                key,
                origin,
                group,
                colour,
            }));
        }
        let [under, over] = rules(run, &out[letters..], corner, scale, group, colour);
        out.splice(letters..letters, under);
        out.extend(over);
    }
    Ok(())
}

/// What a display list draws, in paint order, at `scale` device pixels a point.
///
/// Refuses, by node, what this renderer does not draw yet, so that no page is drawn with a
/// part silently missing.
pub fn lower(
    list: &[Drawing],
    clippers: &[Clipper],
    pictures: &Pictures,
    vectors: &Vectors,
    scheme: Scheme,
    scale: f32,
) -> Result<Page, String> {
    let mut groups = vec![Group {
        node: 0,
        within: 0,
        clip: UNCLIPPED,
        corners: Corners::default(),
        scrolls: false,
    }];
    // The scene gives a clip's edges. Its corners are those inside the box's border.
    let corners = |drawing: &Drawing| {
        let paint = drawing.paint.as_ref()?;
        let corners = padding_box(drawing.rectangle, paint, scale).corners;
        (corners != Corners::default()).then_some((drawing.node, corners))
    };
    let corners: std::collections::HashMap<u32, Corners> = match clippers {
        [] => Default::default(),
        _ => list.iter().filter_map(corners).collect(),
    };
    let mut indices = std::collections::HashMap::new();
    for clipper in clippers {
        let within = clipper.within.map_or(0, |node| indices[&node]);
        indices.insert(clipper.node, groups.len());
        let (x, y, w, h) = clipper.clip;
        let mut clip = [x, y, x + w, y + h].map(|edge| on_device(edge, scale));
        let corners = corners.get(&clipper.node).copied().unwrap_or_default();
        let scrolls = clipper.content.is_some();
        // A window system cuts a layer at whole pixels.
        if scrolls || corners == Corners::default() {
            clip = clip.map(f32::round);
        }
        groups.push(Group {
            node: clipper.node,
            within,
            clip,
            corners,
            scrolls,
        });
    }
    // Most items are letters. A list that grows to their number leaves its smaller memory behind,
    // which an allocator can keep.
    let letters = |drawing: &Drawing| {
        let lines = drawing.glyphs.iter().flat_map(|text| &text.lines);
        let runs = lines.flat_map(|line| &line.runs);
        runs.map(|run| run.glyphs.len()).sum::<usize>()
    };
    let mut out = Vec::with_capacity(list.iter().map(|drawing| 1 + letters(drawing)).sum());
    let mut fades: Vec<Fade> = vec![];
    let (mut apart, mut lacks) = (vec![], vec![]);
    // The translucent nodes around what is drawn now, the outermost first, each with its fade.
    let mut open: Vec<(u32, usize)> = vec![];
    for drawing in list {
        // Every field is named, so a new fact in the list fails to compile here.
        let Drawing {
            node,
            rectangle,
            paint,
            patterns,
            decor,
            text,
            glyphs: lines,
            font: _,
            heading: _,
            colour,
            figure,
            drawn_by_role,
            unread,
            clip,
            within,
            faded,
        } = drawing;
        let mut around: Vec<_> =
            std::iter::successors(faded.as_deref(), |faded| faded.around.as_deref()).collect();
        around.reverse();
        let kept = open.iter().zip(&around);
        let kept = kept.take_while(|((node, _), faded)| *node == faded.node);
        let kept = kept.count();
        for (_, fade) in open.drain(kept..) {
            fades[fade].items.end = out.len();
        }
        let opacity = |opacity: f32| (opacity.clamp(0., 1.) * 255. + 0.5) as u8;
        for faded in &around[kept..] {
            open.push((faded.node, fades.len()));
            fades.push(Fade {
                items: out.len()..out.len(),
                opacity: opacity(faded.opacity),
                group: faded.within.map_or(0, |node| indices[&node]) as u32,
            });
        }
        if around.iter().any(|faded| opacity(faded.opacity) == 0) {
            continue;
        }
        if *unread == Some(APART) {
            // What fades together is put together in one place.
            if open.is_empty() {
                apart.push(Apart {
                    node: *node,
                    over: out.len(),
                    group: within.map_or(0, |node| indices[&node]),
                });
            }
            continue;
        }
        let refuse = |what: &str| {
            format!(
                "node {node}: the uniform renderer does not draw {what} yet; \
                 fix: draw this page with the platform's renderer"
            )
        };
        if let Some(control) = drawn_by_role {
            return Err(refuse(&format!("a control ({:?})", control.role)));
        }
        if let Some(what) = unread {
            return Err(refuse(what));
        }
        if *clip == Clip::Unspecified {
            return Err(refuse("inside a clip the scene does not state"));
        }
        let group = within.map_or(0, |node| indices[&node]) as u32;
        if paint.is_some() || decor.is_some() {
            let paint = &paint.unwrap_or_default();
            fills(
                *rectangle,
                paint,
                *patterns,
                decor.as_deref(),
                scheme,
                scale,
                group,
                &mut out,
            )
            .map_err(refuse)?;
        }
        if let Some(figure) = figure {
            let shape = padding_box(*rectangle, &paint.unwrap_or_default(), scale);
            match &**figure {
                Figure::Picture(picture) => {
                    if pictures.find(&picture.source).is_none() {
                        lacks.push(Lack {
                            source: picture.source.clone(),
                            edges: shape.edges,
                            group: group as usize,
                        });
                    }
                    out.extend(image(picture, shape, pictures, group, scale).map_err(refuse)?);
                }
                Figure::Vector(vector) => {
                    crate::vector::vector(vector, shape, vectors, scheme, scale, group, &mut out)
                        .map_err(refuse)?;
                }
            }
        }
        // A paragraph of several runs has lines and no text of its own.
        let Some(lines) = lines else {
            if text.as_ref().is_some_and(|text| !text.is_empty()) {
                return Err(refuse("text that the engine did not lay out"));
            }
            continue;
        };
        let colour = match (colour, scheme) {
            (Some(colour), Scheme::Light) => colour.light,
            (Some(colour), Scheme::Dark) => colour.dark,
            (None, scheme) => scheme.ink(),
        };
        let corner = [rectangle.0, rectangle.1];
        let colour = colour.to_be_bytes();
        glyphs(lines, corner, scale, group, colour, pictures, &mut out)
            .map_err(|what| refuse(&what))?;
    }
    for (_, fade) in open {
        fades[fade].items.end = out.len();
    }
    fades.retain(|fade| !fade.items.is_empty());
    Ok(Page {
        items: out,
        groups,
        fades,
        apart,
        lacks,
    })
}

/// The shadow of a box, if it shows: outside its border box, or inside its padding box.
fn cast(
    shadow: &exact_painted::Shadow,
    shape: Shape,
    scheme: Scheme,
    scale: f32,
    group: u32,
) -> Option<Item> {
    let colour = shadow.colours[scheme as usize].to_be_bytes();
    let offset = shadow.offset.map(|by| by * scale);
    if colour[3] == 0 || shape.is_empty() {
        return None;
    }
    if shadow.inset {
        // What the light that comes in through the box reaches is without shadow.
        let quad = |hole| {
            let outer = shape;
            Item::Quad(Quad {
                outer,
                hole,
                group,
                colour,
            })
        };
        let caster = crate::shadow::caster(shape, offset, -shadow.spread * scale);
        return Some(match (caster, shadow.blur * scale) {
            (Some(caster), blur) if blur > 0. => Item::Shadow(Shadow {
                inset: true,
                ..Shadow::new(caster, blur, shape, group, colour)
            }),
            (caster, _) => quad(caster.unwrap_or_default()),
        });
    }
    let caster = crate::shadow::caster(shape, offset, shadow.spread * scale)?;
    Some(match shadow.blur * scale {
        blur if blur > 0. => Item::Shadow(Shadow::new(caster, blur, shape, group, colour)),
        _ => Item::Quad(Quad {
            outer: caster,
            hole: shape,
            group,
            colour,
        }),
    })
}

/// The box inside the borders, where a picture is drawn.
fn padding_box(rectangle: exact_painted::Frame, paint: &Paint, scale: f32) -> Shape {
    let widths = [paint.top, paint.right, paint.bottom, paint.left];
    Shape::border_box(rectangle, paint, scale).inset(widths.map(|width| width * scale))
}

/// The picture of an image, or `None` while the host does not have it.
fn image(
    picture: &exact_painted::Picture,
    shape: Shape,
    pictures: &Pictures,
    group: u32,
    scale: f32,
) -> Result<Option<Item>, &'static str> {
    if picture.kind == SYMBOL {
        return Err("a symbol");
    }
    if picture.tinted {
        return Err("a tinted picture");
    }
    if picture.extend != 0 {
        return Err("a picture that extends beyond its box");
    }
    let fit = match picture.fit {
        0 | 1 => Fit::Fill,
        2 => Fit::Contain,
        3 => Fit::Cover,
        4 => Fit::None,
        5 => Fit::ScaleDown,
        _ => return Err("a picture that fits its box in an unknown way"),
    };
    let Some((index, natural)) = pictures.find(&picture.source) else {
        return Ok(None);
    };
    if shape.is_empty() {
        return Ok(None);
    }
    let key = RasterKey::new(index, natural, fit, &shape, scale);
    if key.size.iter().any(|&side| side > WIDEST) {
        return Err("a picture larger than 8192 device pixels");
    }
    Ok(Some(Item::Image(Image { key, shape, group })))
}

/// The background of a box and its border.
#[expect(
    clippy::too_many_arguments,
    reason = "each is one fact of the box or of the page"
)]
fn fills(
    rectangle: exact_painted::Frame,
    paint: &Paint,
    patterns: u32,
    decor: Option<&exact_painted::Decor>,
    scheme: Scheme,
    scale: f32,
    group: u32,
    out: &mut Vec<Item>,
) -> Result<(), &'static str> {
    let outer = Shape::border_box(rectangle, paint, scale);
    if outer.is_empty() {
        return Ok(());
    }
    let (background, sides) = match scheme {
        Scheme::Light => (
            paint.background_light,
            [
                paint.top_light,
                paint.right_light,
                paint.bottom_light,
                paint.left_light,
            ],
        ),
        Scheme::Dark => (
            paint.background_dark,
            [
                paint.top_dark,
                paint.right_dark,
                paint.bottom_dark,
                paint.left_dark,
            ],
        ),
    };
    let fill = |hole: Shape, colour: u32| {
        (colour & 0xff != 0).then(|| {
            Item::Quad(Quad {
                outer,
                hole,
                group,
                colour: colour.to_be_bytes(),
            })
        })
    };
    // The first shadow is nearest the reader (CSS Backgrounds 3 §7.1).
    let shadows = |inset: bool, of: Shape| {
        let all = decor.iter().flat_map(|decor| decor.shadows.iter().rev());
        all.filter(move |shadow| shadow.inset == inset)
            .filter_map(move |shadow| cast(shadow, of, scheme, scale, group))
    };
    let inner = padding_box(rectangle, paint, scale);
    out.extend(shadows(false, outer));
    out.extend(fill(Shape::default(), background));
    if let Some(gradient) = decor.and_then(|decor| decor.gradient.as_ref()) {
        let stops = &gradient.stops[scheme as usize];
        let gradient = Gradient::new(outer, gradient.line, stops, group);
        out.push(Item::Gradient(gradient));
    }
    out.extend(shadows(true, inner));
    let widths = [paint.top, paint.right, paint.bottom, paint.left];
    let mut drawn = (0..4)
        .filter(|&side| widths[side] > 0.)
        .map(|side| sides[side]);
    let Some(colour) = drawn.next() else {
        return Ok(());
    };
    if patterns != 0 {
        return Err("a dashed or dotted border");
    }
    if drawn.any(|side| side != colour) {
        return Err("a border whose sides differ in colour");
    }
    out.extend(fill(inner, colour));
    Ok(())
}

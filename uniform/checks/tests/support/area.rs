//! Items drawn on the CPU by the exact area each covers of a pixel, in f64: what the
//! shader approximates. Nothing here is shared with the shader or the atlas.
use exact_uniform::{Corners, Fade, Glyph, Item, Outlined, Page, Picture, Shape};
use exact_uniform_text::rasterize;

/// Rows a pixel is cut into. Across a row the area is exact.
const ROWS: u32 = 256;

/// How far the box's side stands in at height `y`, given the corners above and below it.
fn inset(y: f64, [top, bottom]: [f64; 2], above: [f32; 2], below: [f32; 2]) -> f64 {
    let curve = |reach: f64, [rx, ry]: [f32; 2]| {
        let (rx, ry) = (f64::from(rx), f64::from(ry));
        let part = if reach > 0. && ry > 0. {
            (reach / ry).min(1.)
        } else {
            0.
        };
        rx * (1. - (1. - part * part).sqrt())
    };
    curve(top + f64::from(above[1]) - y, above).max(curve(y - bottom + f64::from(below[1]), below))
}

pub fn covered(shape: &Shape, moved: [f64; 2], x: u32, y: u32) -> f64 {
    let [left, top, right, bottom] =
        std::array::from_fn(|i| f64::from(shape.edges[i]) + moved[i % 2]);
    let (rx, ry) = (shape.corners.x, shape.corners.y);
    let corner = |i: usize| [rx[i], ry[i]];
    let (start, end) = (f64::from(y).max(top), f64::from(y + 1).min(bottom));
    let (from, to) = (f64::from(x), f64::from(x + 1));
    if end <= start || to <= left || from >= right {
        return 0.;
    }
    let most = |radii: [f32; 4]| f64::from(radii.into_iter().fold(0., f32::max));
    let (wide, tall) = (most(rx), most(ry));
    if (from >= left + wide && to <= right - wide) || (start >= top + tall && end <= bottom - tall)
    {
        return (to.min(right) - from.max(left)) * (end - start);
    }
    let ends = |at: f64| {
        let left = left + inset(at, [top, bottom], corner(0), corner(3));
        let right = right - inset(at, [top, bottom], corner(1), corner(2));
        [left, right]
    };
    // A side stands in the most at the top or the bottom of a pixel.
    if [start, end]
        .map(ends)
        .iter()
        .all(|[left, right]| from >= *left && to <= *right)
    {
        return end - start;
    }
    let row = |i: u32| {
        let at = start + (end - start) * (f64::from(i) + 0.5) / f64::from(ROWS);
        let [left, right] = ends(at);
        (to.min(right) - from.max(left)).max(0.)
    };
    (0..ROWS).map(row).sum::<f64>() / f64::from(ROWS) * (end - start)
}

/// How far, in device pixels, each scroller's content has moved right and down.
pub type Scrolled<'a> = &'a dyn Fn(u32) -> [i32; 2];

/// A clip where it is on the screen: a box, or one with rounded corners and how far it has moved.
enum Cut {
    Box([f64; 4]),
    Rounded(Shape, [f64; 2]),
}

/// A page at a scroll position.
pub struct Seen<'a> {
    pub page: &'a Page,
    /// By the number that a raster's key names.
    pub pictures: &'a [Picture],
    pub scrolled: Scrolled<'a>,
}

impl Seen<'_> {
    /// How far a group has moved, and every clip it is inside, where each is on the screen.
    fn placed(&self, group: u32) -> ([f64; 2], Vec<Cut>) {
        let group = self.page.groups[group as usize];
        if group.node == 0 {
            return ([0.; 2], vec![]);
        }
        let ([x, y], mut clips) = self.placed(group.within as u32);
        let clip = group.clip.map(f64::from);
        clips.push(match group.corners == Corners::default() {
            true => Cut::Box([clip[0] + x, clip[1] + y, clip[2] + x, clip[3] + y]),
            false => {
                let (edges, corners) = (group.clip, group.corners);
                Cut::Rounded(Shape { edges, corners }, [x, y])
            }
        });
        let [right, down] = (self.scrolled)(group.node).map(f64::from);
        ([x + right, y + down], clips)
    }

    /// What an item covers of each pixel it reaches, inside its clips.
    fn covers(&self, item: &Item, [width, height]: [u32; 2]) -> Vec<((u32, u32), f64)> {
        let part = |group: u32, edges: [f64; 4], ink: &dyn Fn([f64; 2], u32, u32) -> f64| {
            let (moved, clips) = self.placed(group);
            let [left, top, right, bottom] = std::array::from_fn(|i| edges[i] + moved[i % 2]);
            let across = left.max(0.) as u32..(right.ceil().max(0.) as u32).min(width);
            let down = top.max(0.) as u32..(bottom.ceil().max(0.) as u32).min(height);
            down.flat_map(|y| across.clone().map(move |x| (x, y)))
                .map(|(x, y)| ((x, y), ink(moved, x, y) * inside(&clips, x, y)))
                .collect()
        };
        match item {
            Item::Quad(quad) => part(
                quad.group,
                quad.outer.edges.map(f64::from),
                &|moved, x, y| covered(&quad.outer, moved, x, y) - covered(&quad.hole, moved, x, y),
            ),
            Item::Shadow(shadow) if shadow.inset => {
                let mask = shadow.mask.mask();
                let edges = shadow.of.edges.map(f64::from);
                part(shadow.group, edges, &|moved, column, row| {
                    let [x, y] = shadow.origin.map(f64::from);
                    let [right, down] = [
                        f64::from(column) - moved[0] - x,
                        f64::from(row) - moved[1] - y,
                    ];
                    let [cell, line] = shadow.at(right as i32, down as i32);
                    let held = mask.coverage[(line * mask.width + cell) as usize];
                    (1. - f64::from(held) / 255.) * covered(&shadow.of, moved, column, row)
                })
            }
            Item::Shadow(shadow) => {
                let mask = shadow.mask.mask();
                let [x, y] = shadow.origin;
                let side = |axis: usize| {
                    ((shadow.mask.size[axis] + shadow.again[axis]) * shadow.cell) as i32
                };
                let edges = [x, y, x + side(0), y + side(1)].map(f64::from);
                part(shadow.group, edges, &|moved, column, row| {
                    let from =
                        |at: u32, axis: usize| (f64::from(at) - moved[axis] - edges[axis]) as i32;
                    let [cell, line] = shadow.at(from(column, 0), from(row, 1));
                    let held = mask.coverage[(line * mask.width + cell) as usize];
                    f64::from(held) / 255. * (1. - covered(&shadow.of, moved, column, row))
                })
            }
            Item::Gradient(gradient) => part(
                gradient.group,
                gradient.shape.edges.map(f64::from),
                &|moved, x, y| covered(&gradient.shape, moved, x, y),
            ),
            Item::Image(image) => part(
                image.group,
                image.shape.edges.map(f64::from),
                &|moved, x, y| covered(&image.shape, moved, x, y),
            ),
            Item::Glyph(Glyph { origin, group, .. })
            | Item::Outlined(Outlined { origin, group, .. }) => {
                let mask = match item {
                    Item::Glyph(glyph) => rasterize(&glyph.key),
                    Item::Outlined(outlined) => outlined.outline.rasterize(),
                    _ => None,
                };
                let mask = mask.unwrap_or_default();
                let [left, top] = [origin[0] + mask.left, origin[1] + mask.top];
                let edges = [
                    left,
                    top,
                    left + mask.width as i32,
                    top + mask.height as i32,
                ];
                part(*group, edges.map(f64::from), &|[right, down], x, y| {
                    let x = (f64::from(x) - right) as i32 - left;
                    let y = (f64::from(y) - down) as i32 - top;
                    f64::from(mask.coverage[(y as u32 * mask.width + x as u32) as usize]) / 255.
                })
            }
        }
    }

    /// The colour that an item adds to each pixel it reaches, multiplied by how much it covers.
    fn inks(&self, item: &Item, size: [u32; 2]) -> Vec<((u32, u32), [f64; 4])> {
        let colour = match item {
            Item::Quad(quad) => quad.colour,
            Item::Glyph(glyph) => glyph.colour,
            Item::Outlined(outlined) => outlined.colour,
            Item::Shadow(shadow) => shadow.colour,
            Item::Image(_) | Item::Gradient(_) => [0; 4],
        };
        let alpha = f64::from(colour[3]);
        let [red, green, blue, _] = colour.map(|channel| f64::from(channel) * alpha / 255.);
        let raster = match item {
            Item::Image(image) => image
                .key
                .resample(&self.pictures[image.key.picture as usize]),
            _ => vec![].into(),
        };
        let ramp = match item {
            Item::Gradient(gradient) => gradient.ramp.mask().coverage,
            _ => vec![],
        };
        let start = |group: u32, shape: &Shape| {
            let (moved, _) = self.placed(group);
            [0, 1].map(|axis| (f64::from(shape.edges[axis]) + moved[axis]).floor() as i32)
        };
        let start = match item {
            Item::Image(image) => start(image.group, &image.shape),
            Item::Gradient(gradient) => start(gradient.group, &gradient.shape),
            _ => [0; 2],
        };
        let ink = |x: u32, y: u32| {
            let [x, y] = [x as i32 - start[0], y as i32 - start[1]];
            match item {
                Item::Image(image) => {
                    let at = (y as u32 * image.key.size[0] + x as u32) as usize * 4;
                    std::array::from_fn(|channel| f64::from(raster[at + channel]))
                }
                Item::Gradient(gradient) => {
                    let entry = |row| row * gradient.ramp.length + gradient.entry(x, y);
                    [0, 1, 2, 3].map(|row| f64::from(ramp[entry(row) as usize]))
                }
                _ => [red, green, blue, alpha],
            }
        };
        let covers = self.covers(item, size).into_iter();
        covers
            .map(|((x, y), part)| ((x, y), ink(x, y).map(|channel| channel * part)))
            .collect()
    }

    /// The page, blended an item at a time into 8-bit channels, as a GPU's target holds it.
    pub fn draw(&self, size: [u32; 2], background: [u8; 3]) -> Vec<u8> {
        let [red, green, blue] = background;
        let pixels = (size[0] * size[1]) as usize;
        let mut out = [red, green, blue, 255].repeat(pixels);
        let blend = |pixel: &mut [u8], ink: [f64; 4]| {
            for (channel, colour) in pixel.iter_mut().zip(ink) {
                let under = f64::from(*channel) * (1. - ink[3] / 255.);
                *channel = (under + colour).round() as u8;
            }
        };
        // What is drawn of each fade around the item, the innermost last.
        let mut open: Vec<(&Fade, Vec<u8>)> = vec![];
        let mut fades = self.page.fades.iter().peekable();
        for (nth, item) in self.page.items.iter().enumerate() {
            while let Some(fade) = fades.next_if(|fade| fade.items.start == nth) {
                open.push((fade, vec![0; pixels * 4]));
            }
            let into = open.last_mut().map_or(&mut out, |(_, drawn)| drawn);
            for ((x, y), ink) in self.inks(item, size) {
                blend(&mut into[((y * size[0] + x) * 4) as usize..][..4], ink);
            }
            while let Some((fade, drawn)) = open.pop_if(|(fade, _)| fade.items.end == nth + 1) {
                let into = open.last_mut().map_or(&mut out, |(_, drawn)| drawn);
                for (pixel, ink) in into.chunks_mut(4).zip(drawn.chunks(4)) {
                    let part = |i: usize| f64::from(ink[i]) * f64::from(fade.opacity) / 255.;
                    blend(pixel, std::array::from_fn(part));
                }
            }
        }
        out
    }

    /// The pixels, row by row, through which an edge of an item or of its clip passes.
    pub fn edges(&self, size: [u32; 2]) -> Vec<bool> {
        let mut out = vec![false; (size[0] * size[1]) as usize];
        let items = self.page.items.iter();
        for ((x, y), part) in items.flat_map(|item| self.covers(item, size)) {
            out[(y * size[0] + x) as usize] |= (1e-6..1. - 1e-6).contains(&part);
        }
        out
    }

    /// The pixels, row by row, where a colour is blended with the one under it: on an edge of
    /// an item or of its clip, and in what is translucent.
    pub fn blended(&self, size: [u32; 2]) -> Vec<bool> {
        let mut out = vec![false; (size[0] * size[1]) as usize];
        for (nth, item) in self.page.items.iter().enumerate() {
            let mut fades = self.page.fades.iter();
            let faded = fades.any(|fade| fade.items.contains(&nth));
            for ((x, y), ink) in self.inks(item, size) {
                let through = (1e-6..255. - 1e-6).contains(&ink[3]) || faded && ink[3] > 0.;
                out[(y * size[0] + x) as usize] |= through;
            }
        }
        out
    }
}

/// The part of a pixel inside all of these clips. Each rounded one cuts what the others leave.
fn inside(clips: &[Cut], x: u32, y: u32) -> f64 {
    let rounded = clips.iter().map(|clip| match clip {
        Cut::Box(_) => 1.,
        Cut::Rounded(shape, moved) => covered(shape, *moved, x, y),
    });
    let rounded: f64 = rounded.product();
    let boxes = clips.iter().filter_map(|clip| match clip {
        Cut::Box(edges) => Some(edges),
        Cut::Rounded(..) => None,
    });
    let (x, y) = (f64::from(x), f64::from(y));
    let [left, top, right, bottom] = boxes.fold([x, y, x + 1., y + 1.], |all, clip| {
        std::array::from_fn(|i| {
            if i < 2 {
                all[i].max(clip[i])
            } else {
                all[i].min(clip[i])
            }
        })
    });
    (right - left).max(0.) * (bottom - top).max(0.) * rounded
}

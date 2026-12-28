//! The fills and strokes of an `svg` element (SVG 2 §13).
use crate::{
    Item, Outlined, Scheme, Shape,
    outline::{Matrix, Outline},
};
use base64::{Engine as _, engine::general_purpose::STANDARD};
use exact_painted::VectorPart;
use exact_vector::{
    record::{Align, Dynamic, Paint, Record},
    shapes::{Drawing, Element, ShapeValues},
};
use std::{collections::HashMap, sync::Arc};

/// The drawings that an app's build made of its `svg` elements, each by the element's place in
/// the app.
#[derive(Clone, Debug, Default)]
pub struct Vectors(HashMap<u32, Drawing>);

impl Vectors {
    pub fn insert(&mut self, site: u32, drawing: Drawing) {
        self.0.insert(site, drawing);
    }
}

/// First `inner` and then `outer`.
fn then(inner: Matrix, outer: Matrix) -> Matrix {
    let [a, b, c, d, e, f] = outer;
    let turned = |x: f64, y: f64| [a * x + c * y, b * x + d * y];
    let [x, y, moved] = [0, 2, 4].map(|i| turned(inner[i], inner[i + 1]));
    [x[0], x[1], y[0], y[1], moved[0] + e, moved[1] + f]
}

/// The map from a drawing's units to a box of this size (SVG 2 §8.2), or `None` when its view
/// box is empty and it draws nothing.
fn placed(record: &Record, [width, height]: [f64; 2]) -> Option<Matrix> {
    let Some(view_box) = record.view_box else {
        return Some([1., 0., 0., 1., 0., 0.]);
    };
    let [x, y, w, h] = view_box.map(f64::from);
    if w <= 0. || h <= 0. {
        return None;
    }
    let (across, down) = (width / w, height / h);
    let (scale, spare) = match (record.align, record.slice) {
        (Align::None, _) => ([across, down], [0.; 2]),
        (Align::Fit(ax, ay), slice) => {
            let scale = if slice {
                across.max(down)
            } else {
                across.min(down)
            };
            let spare = [(width - w * scale, ax), (height - h * scale, ay)];
            let before = spare.map(|(spare, part)| spare * f64::from(part) / 2.);
            ([scale; 2], before)
        }
    };
    let moved = [spare[0] - x * scale[0], spare[1] - y * scale[1]];
    Some([scale[0], 0., 0., scale[1], moved[0], moved[1]])
}

/// What a vector draws in its box. The box is drawn from the whole device pixel nearest each of
/// its edges, as browsers do, so that equal vectors in equal boxes have one mask.
pub(crate) fn vector(
    vector: &exact_painted::Vector,
    shape: Shape,
    vectors: &Vectors,
    scheme: Scheme,
    scale: f32,
    group: u32,
    out: &mut Vec<Item>,
) -> Result<(), &'static str> {
    let Some(drawing) = vectors.0.get(&vector.site) else {
        return Err("a vector that its host gave no drawing of");
    };
    // The display list names a part by its place in the app, which the items of a loop share.
    if drawing.has_loops() {
        return Err("a vector that repeats a part");
    }
    let mut parts = HashMap::new();
    let mut shapes = Vec::with_capacity(vector.parts.len());
    for part in &vector.parts {
        if parts.insert(part.site, part).is_some() {
            return Err("a vector that repeats a part");
        }
        shapes.push(values(part)?);
    }
    let elements: Vec<_> = vector
        .parts
        .iter()
        .zip(&shapes)
        .map(|(part, shape)| Element {
            node: part.site,
            parent: None,
            site: part.site,
            shape,
        })
        .collect();
    let record = drawing.now(&elements).record;
    let part = |site: u32| parts.get(&site).copied();
    let whole = shape.edges.map(|edge| (edge + 0.5).floor() as i32);
    let size = [whole[2] - whole[0], whole[3] - whole[1]];
    let exact = [0, 1].map(|i| f64::from((shape.edges[i + 2] - shape.edges[i]) / scale));
    if size.iter().any(|side| *side <= 0) || exact.iter().any(|side| *side <= 0.) {
        return Ok(());
    }
    let Some(placed) = placed(&record, exact) else {
        return Ok(());
    };
    let fitted = [0, 1].map(|i| f64::from(size[i]) / exact[i]);
    let placed = then(placed, [fitted[0], 0., 0., fitted[1], 0., 0.]);
    let within = [0, 0, size[0], size[1]];
    // What each node draws in: its map, and the opacity of the groups around it.
    let mut nodes: Vec<(Matrix, f32)> = Vec::with_capacity(record.nodes.len());
    for (index, node) in record.nodes.iter().enumerate() {
        let (around, opacity) = node
            .parent
            .map_or((placed, 1.), |node| nodes[usize::from(node)]);
        let own = node.transform.map(|matrix| matrix.map(f64::from));
        let matrix = own.map_or(around, |own| then(own, around));
        let opacity = opacity * node.opacity;
        nodes.push((matrix, opacity));
        let Some(shape) = &node.shape else {
            // What is in a group is put together before its opacity applies (SVG 2 §13.6).
            let inside = |node: &&exact_vector::record::Node| node.parent == Some(index as u16);
            if node.opacity < 1. && record.nodes.iter().filter(inside).count() > 1 {
                return Err("a vector's group with an opacity");
            }
            continue;
        };
        let colour = |paint: Paint, own: f32| -> Result<Option<[u8; 4]>, &'static str> {
            let current = part(vector.site).map_or([0; 3], |part| part.current);
            let [set, light, dark] = match paint {
                Paint::None => return Ok(None),
                Paint::Current => current,
                Paint::Color { light, dark } => [1, light, dark],
                Paint::System(_) => [2, 0, 0],
                Paint::Row(row) => {
                    let row = record.rows[usize::from(row)];
                    let part = part(row.site).ok_or("a vector whose part has no colour")?;
                    match row.what {
                        Dynamic::Fill => part.fill,
                        Dynamic::Stroke => part.stroke,
                        _ => part.current,
                    }
                }
            };
            let colour = match (set, scheme) {
                (0, _) => scheme.ink(),
                (1, Scheme::Light) => light,
                (1, Scheme::Dark) => dark,
                _ => return Err("a vector in a platform colour"),
            };
            let [red, green, blue, alpha] = colour.to_be_bytes();
            let alpha = (f32::from(alpha) * own * opacity + 0.5) as u8;
            Ok((alpha > 0).then_some([red, green, blue, alpha]))
        };
        let fill = colour(shape.fill, shape.fill_opacity)?;
        let stroke = match shape.width > 0. {
            true => colour(shape.stroke, shape.stroke_opacity)?,
            false => None,
        };
        if opacity < 1. && fill.is_some() && stroke.is_some() {
            return Err("a vector's filled and stroked shape with an opacity");
        }
        let fill = fill.map(|colour| (colour, Outline::fill(shape, matrix, within)));
        let stroke = stroke.map(|colour| (colour, Outline::stroke(shape, matrix, within)));
        out.extend(
            [fill, stroke]
                .into_iter()
                .flatten()
                .map(|(colour, outline)| {
                    Item::Outlined(Outlined {
                        outline: Arc::new(outline),
                        origin: [whole[0], whole[1]],
                        group,
                        colour,
                    })
                }),
        );
    }
    Ok(())
}

/// What state gives a part's shape.
fn values(part: &VectorPart) -> Result<ShapeValues, &'static str> {
    let (outline, dashes) = match part.shape.split_once(';') {
        Some((outline, dashes)) => (outline, Some(dashes.into())),
        None => (part.shape.as_str(), None),
    };
    Ok(ShapeValues {
        metrics: part.metrics.map(f32::to_bits),
        outline: STANDARD
            .decode(outline)
            .map_err(|_| "a vector whose outline cannot be read")?,
        dashes,
    })
}

#[cfg(test)]
#[path = "vector_tests.rs"]
mod tests;

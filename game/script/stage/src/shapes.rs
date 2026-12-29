//! The shapes a scene names, each about the origin and one unit across.

use exact_game_3d::{MaterialId, Shape, ShapeId, Vertex};
use exact_game_core::math::Vec3;

use crate::scene::Bytes;

pub(crate) fn id(shape: u8) -> ShapeId {
    ShapeId(u32::from(shape))
}

pub(crate) fn material(look: u8) -> MaterialId {
    MaterialId(u32::from(look))
}

/// A shape moved and scaled to fill the unit cube about the origin.
fn unit(mut shape: Shape) -> Shape {
    let (mut low, mut high) = (Vec3::splat(f32::MAX), Vec3::splat(f32::MIN));
    for vertex in &shape.vertices {
        let p = vertex.position;
        low = Vec3::new(low.x.min(p.x), low.y.min(p.y), low.z.min(p.z));
        high = Vec3::new(high.x.max(p.x), high.y.max(p.y), high.z.max(p.z));
    }
    let size = Vec3::new(high.x - low.x, high.y - low.y, high.z - low.z);
    for vertex in &mut shape.vertices {
        let (p, n) = (vertex.position, vertex.normal);
        let position = Vec3::new(
            (p.x - low.x) / size.x - 0.5,
            (p.y - low.y) / size.y - 0.5,
            (p.z - low.z) / size.z - 0.5,
        );
        let normal = Vec3::new(n.x * size.x, n.y * size.y, n.z * size.z).normalize_or_zero();
        *vertex = Vertex::new(position, normal).colour(vertex.colour);
    }
    shape
}

/// Flat faces between a ring of corners at the middle and a point above and below.
fn faceted(corners: &[Vec3], tops: &[Vec3]) -> Shape {
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    for (at, corner) in corners.iter().enumerate() {
        let next = corners[(at + 1) % corners.len()];
        for top in tops {
            let [a, b, c] = if top.y > corner.y {
                [next, *corner, *top]
            } else {
                [*corner, next, *top]
            };
            let normal = (b - a).cross(c - a).normalize_or_zero();
            for position in [a, b, c] {
                indices.push(vertices.len() as u32);
                vertices.push(Vertex::new(position, normal));
            }
        }
    }
    Shape { vertices, indices }
}

/// The shapes by name, in the order their numbers count.
pub fn shapes() -> Vec<(&'static str, Shape)> {
    let square =
        |y| [(0.5, 0.5), (0.5, -0.5), (-0.5, -0.5), (-0.5, 0.5)].map(|(x, z)| Vec3::new(x, y, z));
    let middle =
        [(0.5, 0.0), (0.0, -0.5), (-0.5, 0.0), (0.0, 0.5)].map(|(x, z)| Vec3::new(x, 0.0, z));
    let (above, below) = (Vec3::new(0.0, 0.5, 0.0), Vec3::new(0.0, -0.5, 0.0));
    vec![
        ("box", Shape::cuboid(Vec3::splat(0.5))),
        ("block", Shape::beveled_cuboid(Vec3::splat(0.5), 0.045)),
        ("sphere", Shape::sphere(0.5, 28)),
        ("cylinder", Shape::cylinder(0.5, 0.5, 28)),
        ("cone", Shape::cone(0.5, 0.5, 28)),
        ("capsule", unit(Shape::capsule(0.25, 0.25, 20))),
        ("torus", unit(Shape::torus(0.35, 0.15, 28, 14))),
        ("ring", unit(Shape::torus(0.45, 0.05, 36, 10))),
        ("plane", Shape::plane(0.5, 0.5)),
        ("wedge", Shape::wedge(Vec3::splat(0.5))),
        ("roof", unit(Shape::gable_roof(0.5, 1.0, 0.5, 0.0))),
        ("arch", unit(Shape::arch(0.6, 0.8, 0.2, 1.0, 20))),
        ("pyramid", faceted(&square(-0.5), &[above])),
        ("gem", faceted(&middle, &[above, below])),
        ("tuft", unit(Shape::grass_tuft(9, 0.34, 0.52))),
        // A torus is stretched only along its axis, so each thickness of tube is a shape.
        ("torus 0.2", hoop(0.2)),
        ("torus 0.06", hoop(0.06)),
        ("torus 0.035", hoop(0.035)),
        ("torus 0.02", hoop(0.02)),
    ]
}

/// A torus one across whose tube is `thick`.
fn hoop(thick: f32) -> Shape {
    unit(Shape::torus((1.0 - thick) / 2.0, thick / 2.0, 48, 8))
}

/// The shapes a page sent: how many, then for each its counts, its vertices as
/// position, normal and colour, and its indices.
pub(crate) fn read(bytes: &[u8]) -> Option<Vec<Shape>> {
    let mut bytes = Bytes(bytes);
    let mut shapes = Vec::new();
    for _ in 0..bytes.u32()? {
        let (corners, count) = (bytes.u32()?, bytes.u32()?);
        let mut vertices = Vec::new();
        for _ in 0..corners {
            let (position, normal) = (bytes.vec3()?, bytes.vec3()?);
            vertices.push(Vertex::new(position, normal).colour(bytes.take()?));
        }
        let mut indices = Vec::new();
        for _ in 0..count {
            indices.push(bytes.u32().filter(|&at| at < corners)?);
        }
        shapes.push(Shape { vertices, indices });
    }
    Some(shapes)
}

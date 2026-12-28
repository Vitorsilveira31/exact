//! A face of 5 by 7 dots whose dots spell each character's number, and a surface of one grid.
use exact_gpu_cells::{Grid, PIPELINES};
use exact_gpu_surface::*;

/// Characters from here on are drawn in colour.
pub const EMOJI: u32 = 0x1f300;

pub struct Dots;
/// The side of one dot in pixels.
pub fn dot(size: f32) -> u32 {
    ((size / 8.0) as u32).max(1)
}
/// The number that the 35 dots spell. A cluster has its characters' sum. Bold adds 1 to it
/// and italic 2.
pub fn number(cluster: &str) -> u32 {
    cluster.chars().map(u32::from).sum()
}
impl Glyphs for Dots {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        let dot = dot(font.size) as f32;
        Metrics {
            advance: 6.0 * dot,
            ascent: 8.0 * dot,
            descent: dot,
        }
    }
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        let style = u32::from(font.weight == 700) + 2 * u32::from(font.italic);
        let (dot, number) = (dot(font.size), number(cluster) + style);
        let size = [5 * dot, 7 * dot];
        let inks = (0..size[0] * size[1]).map(|i| {
            let (x, y) = (i % size[0] / dot, i / size[0] / dot);
            number.checked_shr(y * 5 + x).unwrap_or(0) & 1 == 1
        });
        let pixels = if number >= EMOJI {
            Pixels::Color(inks.flat_map(|ink| [u8::from(ink) * 255; 4]).collect())
        } else {
            Pixels::Alpha(inks.map(|ink| u8::from(ink) * 255).collect())
        };
        Some(Bitmap {
            size,
            left: 0,
            top: size[1] as i32,
            pixels,
        })
    }
}

/// A grid that a test changes through `edit`, between the frames that a message asks for.
pub struct Terminal {
    pub grid: std::cell::RefCell<Grid>,
}
impl Surface for Terminal {
    const PIPELINES: &'static [Pipeline] = &PIPELINES;
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        let grid = Grid::new(200, 60).into();
        Ok(Self { grid })
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        let grid = self.grid.get_mut();
        let next = grid.upload(view, gpu, &mut Dots)?;
        gpu.pass([0.0, 0.0, 0.0, 1.0], |pass| grid.paint(pass))?;
        Ok(next)
    }
}

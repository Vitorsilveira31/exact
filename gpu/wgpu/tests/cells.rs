//! The pixels of a grid of text cells (LLP 1009 D11 to D13).
#![cfg(not(target_arch = "wasm32"))]
#[path = "../../cells/tests/support/mod.rs"]
mod support;
use exact_gpu_cells::{Cell, Cursor, Grid, Selection, Shape, cell_flag::*};
use exact_gpu_device::*;
use exact_gpu_surface::{Boxes, Link, Runner};
use exact_gpu_wgpu::WgpuDevice;
use std::time::{Duration, Instant};
use support::*;

const RED: [u8; 4] = [255, 0, 0, 255];
const BLUE: [u8; 4] = [0, 0, 255, 255];
const WHITE: [u8; 4] = [255; 4];
const BLACK: [u8; 4] = [0, 0, 0, 255];

struct Screen {
    device: WgpuDevice,
    runner: Runner<Terminal>,
    size: [u32; 2],
    frames: u64,
}
impl Screen {
    fn new() -> Self {
        let device = pollster::block_on(WgpuDevice::new(Capabilities::default()))
            .unwrap_or_else(|e| panic!("NOT RUN: a grid's pixels need a graphics adapter: {e}"));
        let link = Link::new(std::sync::Arc::new(|| {}));
        let mut runner = Runner::new(|| {}, link, || Box::new(Boxes)).unwrap();
        runner.device(device.generation(), Format::Rgba8Unorm, None);
        Self {
            device,
            runner,
            size: [0; 2],
            frames: 0,
        }
    }
    /// The picture after `edit`, on a canvas of `size` pixels.
    fn draw(&mut self, size: [u32; 2], scale: f32, edit: impl FnOnce(&mut Grid)) -> Vec<[u8; 4]> {
        self.size = size;
        self.runner.resize(size, scale);
        edit(&mut self.runner.surface.grid.borrow_mut());
        self.runner.input(exact_gpu_surface::Input::Message(""));
        let mut frame = Frame {
            commands: vec![],
            bytes: vec![],
        };
        let answer = self.runner.frame(Duration::ZERO, &mut frame).unwrap();
        let texture = answer.picture.unwrap();
        frame
            .commands
            .push(Command::ReadTexture { texture, into: 0 });
        self.frames += 1;
        self.device.submit(SubmissionId(self.frames), &frame);
        let end = Instant::now() + Duration::from_secs(20);
        while Instant::now() < end {
            for reply in self.device.poll() {
                match reply.body {
                    ReplyBody::Readback { bytes, .. } => return bytes.as_chunks::<4>().0.to_vec(),
                    ReplyBody::Refused(_) | ReplyBody::Fault { .. } => panic!("{:?}", reply.body),
                    _ => {}
                }
            }
            std::thread::sleep(Duration::from_millis(1));
        }
        panic!("no picture in 20 s");
    }
}
fn cell(glyph: u32) -> Cell {
    Cell {
        glyph,
        foreground: WHITE,
        ..Cell::default()
    }
}
fn text(text: &str) -> Vec<Cell> {
    text.chars().map(|c| cell(c.into())).collect()
}

/// Whether a walk over dark pixels from the middle of the picture stays off its edge.
fn closed(picture: &[[u8; 4]], [width, height]: [u32; 2]) -> bool {
    let mut seen = vec![false; picture.len()];
    let mut next = vec![(width / 2, height / 2)];
    while let Some((x, y)) = next.pop() {
        let at = (y * width + x) as usize;
        if picture[at][0] > 32 || std::mem::replace(&mut seen[at], true) {
            continue;
        }
        if x == 0 || y == 0 || x == width - 1 || y == height - 1 {
            return false;
        }
        next.extend([(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]);
    }
    true
}

#[test]
fn a_box_has_no_gap_at_any_scale() {
    let mut screen = Screen::new();
    for scale in [1.0, 2.0, 3.0] {
        for [top, side, bottom] in [
            ["┌──┬──┐", "│     │", "└──┴──┘"],
            ["┏━━┯━━┓", "┃     ┃", "┗━━┷━━┛"],
            ["╔══╤══╗", "║     ║", "╚══╧══╝"],
            ["╭─────╮", "│     │", "╰─────╯"],
            ["▛▀▀▀▀▀▜", "▌     ▐", "▙▄▄▄▄▄▟"],
        ] {
            // Eight dots are an em, and a cell is six by nine of them.
            let dot = dot(13.0 * scale);
            let size = [7 * 6 * dot, 5 * 9 * dot];
            let mut show = |bottom: &str| {
                screen.draw(size, scale, |grid| {
                    grid.resize(7, 5);
                    grid.set(0, 0, &text(top));
                    (1..4).for_each(|row| grid.set(row, 0, &text(side)));
                    grid.set(4, 0, &text(bottom));
                })
            };
            let whole = show(bottom);
            assert!(closed(&whole, size), "{top} at {scale}x");
            let broken = show(&bottom.replacen(['─', '━', '═', '▄'], " ", 1));
            assert!(!closed(&broken, size), "{top} with a gap at {scale}x");
        }
    }
}

/// 600 characters make the atlas grow three times in the first frame.
#[test]
fn every_character_keeps_its_glyph_while_the_atlas_grows() {
    let [columns, rows] = [40, 15];
    let mut screen = Screen::new();
    let size = [columns * 30, rows * 45];
    let first = |row: u32| if row % 3 == 2 { EMOJI } else { 0x4e00 } + row * columns;
    let mut show = |lines: isize| {
        screen.draw(size, 2.0, |grid| {
            grid.size = 20.0;
            if lines == 0 {
                grid.resize(columns as usize, rows as usize);
            }
            grid.scroll(lines);
            for row in 0..rows {
                let from = first(row + lines as u32);
                let cells: Vec<_> = (from..from + columns).map(cell).collect();
                grid.set(row as usize, 0, &cells);
            }
        })
    };
    for lines in [0, 1] {
        let picture = show(lines);
        for (row, column) in (0..rows).flat_map(|y| (0..columns).map(move |x| (y, x))) {
            let seen = (0..32).fold(0, |number, bit| {
                let x = column * 30 + bit % 5 * 5 + 2;
                let y = row * 45 + 5 + bit / 5 * 5 + 2;
                number | u32::from(picture[(y * size[0] + x) as usize][0] > 127) << bit
            });
            assert_eq!(
                seen,
                first(row + lines as u32) + column,
                "row {row}, column {column}"
            );
        }
    }
}

#[test]
fn a_cell_has_its_colours_lines_and_cursor() {
    let mut screen = Screen::new();
    // One dot is three pixels, so a cell is 18 by 27. Its baseline is at 24.
    let size = [7 * 18, 2 * 27];
    let full = |flags| Cell {
        glyph: 0x2588,
        foreground: RED,
        background: BLUE,
        flags,
    };
    let blank = |flags| Cell {
        glyph: 0,
        ..full(flags)
    };
    let picture = screen.draw(size, 2.0, |grid| {
        grid.resize(7, 3);
        grid.set(
            0,
            0,
            &[
                full(0),
                blank(0),
                blank(REVERSE),
                full(FAINT),
                blank(UNDERLINE),
                blank(STRIKE),
                blank(0),
            ],
        );
        let wide = Cell {
            flags: WIDE,
            ..blank(0)
        };
        grid.set(
            1,
            0,
            &[
                full(0),
                wide,
                full(0),
                blank(0),
                blank(0),
                blank(0),
                blank(0),
            ],
        );
        let wide = Cell {
            flags: WIDE,
            ..full(0)
        };
        grid.set(2, 0, &[full(0), blank(0), wide, blank(0), blank(0)]);
        grid.cursor = Some(Cursor {
            row: 1,
            column: 1,
            shape: Shape::Block,
            blinks: true,
            color: WHITE,
        });
        grid.selection = Some(Selection {
            start: [0, 6],
            end: [1, 1],
            color: WHITE,
        });
    });
    let at = |picture: &[[u8; 4]], x: u32, y: u32| picture[(y * size[0] + x) as usize];
    let middle =
        |picture: &[[u8; 4]], column: u32, row: u32| at(picture, column * 18 + 9, row * 27 + 9);
    assert_eq!(
        [0, 1, 2, 3].map(|x| middle(&picture, x, 0)),
        [RED, BLUE, RED, [153, 0, 102, 255]]
    );
    // The underline is two pixels below the baseline, and the strike three quarters down to it.
    assert_eq!(
        [24, 25, 26].map(|y| at(&picture, 4 * 18 + 9, y)),
        [BLUE, RED, RED]
    );
    assert_eq!(
        [17, 18, 19, 20].map(|y| at(&picture, 5 * 18 + 9, y)),
        [BLUE, RED, RED, BLUE]
    );
    assert_eq!(middle(&picture, 6, 0), WHITE, "selected");
    assert_eq!(
        [0, 1, 2, 3].map(|x| middle(&picture, x, 1)),
        [RED, WHITE, WHITE, BLUE]
    );

    for (shape, inside, outside) in [
        (Shape::Bar, [18, 40], [36, 40]),
        (Shape::Underline, [40, 53], [40, 40]),
    ] {
        let picture = screen.draw(size, 2.0, |grid| {
            grid.cursor.as_mut().unwrap().shape = shape
        });
        assert_eq!(at(&picture, inside[0], inside[1]), WHITE, "{shape:?}");
        assert_eq!(at(&picture, outside[0], outside[1]), BLUE, "{shape:?}");
    }
    let picture = screen.draw(size, 2.0, |grid| grid.offset = 27.0);
    assert_eq!(
        [0, 1, 2, 3, 4, 5].map(|x| middle(&picture, x, 1)),
        [RED, BLUE, RED, RED, BLUE, BLACK],
        "the third row"
    );
}

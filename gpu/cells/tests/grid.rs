//! What a grid uploads and when it draws, on a stage without a GPU (LLP 1009 D11 to D13).
mod support;
use exact_gpu_cells::{Cell, Cursor, Grid, Selection, Shape, cell_flag::*};
use exact_gpu_surface::device::ByteRange;
use exact_gpu_surface::{Binding, BindingResource, Command, Frame, Input, Stage};
use std::collections::HashMap;
use std::time::Duration;
use support::*;

const SECOND: Duration = Duration::from_secs(1);
const UNIFORM: usize = 128;

fn cell(glyph: u32) -> Cell {
    Cell {
        glyph,
        foreground: [255; 4],
        ..Cell::default()
    }
}
fn row(from: u32, columns: usize) -> Vec<Cell> {
    (from..).take(columns).map(cell).collect()
}
fn edit(stage: &mut Stage<Terminal>, edit: impl FnOnce(&mut Grid)) {
    edit(&mut stage.surface().grid.borrow_mut());
    stage.input(Input::Message(""));
    stage.run(SECOND).unwrap();
}
/// A screen of 60 rows that has drawn every glyph the test shows.
fn stage() -> Stage<Terminal> {
    let mut stage = Stage::<Terminal>::new().unwrap();
    stage.run(SECOND).unwrap();
    for from in [0x4e00, 0x4e01] {
        edit(&mut stage, |grid| {
            (0..60).for_each(|at| grid.set(at, 0, &row(from, 200)));
        });
    }
    stage
}
/// The bytes that a frame writes to buffers and to textures.
fn uploads(frame: &Frame) -> [usize; 2] {
    let mut sum = [0; 2];
    for command in &frame.commands {
        match command {
            Command::WriteBuffer { bytes, .. } => sum[0] += bytes.length as usize,
            Command::WriteTexture(_, _, bytes, ..) => sum[1] += bytes.length as usize,
            _ => {}
        }
    }
    sum
}
fn last(stage: &Stage<Terminal>) -> [usize; 2] {
    uploads(stage.frames().last().unwrap())
}

#[test]
fn only_changed_rows_are_uploaded() {
    let mut stage = stage();
    edit(&mut stage, |grid| {
        (0..60).for_each(|at| grid.set(at, 0, &row(0x4e00, 200)));
        grid.offset = 1.0;
    });
    assert_eq!(last(&stage), [192_000 + UNIFORM, 0], "a full screen");
    edit(&mut stage, |grid| grid.set(7, 9, &row(0x4e00, 1)));
    assert_eq!(last(&stage), [3_200, 0], "one row");
    edit(&mut stage, |grid| grid.offset = 5.0);
    assert_eq!(last(&stage), [UNIFORM, 0], "a scroll by pixels");
    edit(&mut stage, |grid| {
        grid.scroll(1);
        grid.set(59, 0, &row(0x4e00, 200));
    });
    assert_eq!(last(&stage), [3_200 + UNIFORM, 0], "a new line");
    edit(&mut stage, |grid| {
        grid.set(59, 0, &row(0x4e00, 200));
        grid.offset = 5.2;
    });
    assert_eq!(last(&stage), [0, 0], "the same row and the same pixel");
}

#[test]
fn a_cursor_draws_only_to_blink() {
    let cursor = |blinks| Cursor {
        row: 1,
        column: 2,
        shape: Shape::Bar,
        blinks,
        color: [255; 4],
    };
    let mut stage = stage();
    edit(&mut stage, |grid| grid.cursor = Some(cursor(false)));
    let before = stage.frames().len();
    stage.run(60 * SECOND).unwrap();
    assert_eq!(stage.frames().len(), before, "a steady cursor");

    edit(&mut stage, |grid| grid.cursor = Some(cursor(true)));
    let before = stage.frames().len();
    stage.run(10 * SECOND).unwrap();
    let blinks = &stage.frames()[before..];
    assert_eq!(blinks.len(), 20, "a blinking cursor");
    assert!(blinks.iter().all(|frame| uploads(frame) == [UNIFORM, 0]));

    let outside = Cursor {
        row: 60,
        ..cursor(true)
    };
    edit(&mut stage, |grid| grid.cursor = Some(outside));
    let before = stage.frames().len();
    stage.run(10 * SECOND).unwrap();
    assert_eq!(stage.frames().len(), before, "a cursor outside the grid");

    edit(&mut stage, |grid| grid.cursor = Some(cursor(true)));
    stage.input(Input::Focus(false));
    stage.run(SECOND).unwrap();
    let before = stage.frames().len();
    stage.run(10 * SECOND).unwrap();
    assert_eq!(stage.frames().len(), before, "without focus");
}

#[test]
fn a_selection_past_the_grid_ends_with_it() {
    let mut stage = stage();
    edit(&mut stage, |grid| {
        grid.selection = Some(Selection {
            start: [1, 3],
            end: [usize::MAX, 0],
            color: [255; 4],
        });
    });
    let frame = stage.frames().last().unwrap();
    assert_eq!(uploads(frame), [UNIFORM, 0]);
    let cell = |at: usize| u32::from_le_bytes(frame.bytes[at..at + 4].try_into().unwrap());
    assert_eq!([cell(64), cell(68)], [203, 12_000]);
}

/// Three screens of 1,000 characters pass over an atlas with room for 2,070.
#[test]
fn a_full_atlas_gives_up_what_left_the_screen_first() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    stage.surface().grid.borrow_mut().size = 20.0;
    stage.surface().grid.borrow_mut().resize(200, 5);
    let mut show = |screen: u32| {
        edit(&mut stage, |grid| {
            for line in 0..5 {
                let from = 0x4e00 + screen * 1000 + line * 200;
                grid.set(line as usize, 0, &row(from, 200));
            }
        });
        last(&stage)[1]
    };
    let screen = show(0);
    assert_eq!([show(1), show(2)], [screen; 2]);
    assert_eq!(show(1), 0, "the screen that left last");
    assert!(show(0) > 0, "the screen that left first");
}

/// The GPU's memory after a list of frames, as far as a glyph needs it.
#[derive(Default)]
struct Memory {
    /// Side, bytes for each pixel, pixels.
    textures: HashMap<u32, (usize, usize, Vec<u8>)>,
    views: HashMap<u32, u32>,
    atlases: [u32; 2],
    cells: Vec<u8>,
    uniform: Vec<u8>,
}
impl Memory {
    fn run(&mut self, frame: &Frame) {
        let bytes = |r: &ByteRange| &frame.bytes[r.offset as usize..][..r.length as usize];
        for command in &frame.commands {
            match command {
                Command::CreateTexture(texture, desc) => {
                    let side = desc.size.width as usize;
                    let depth = desc.format.bytes_per_pixel() as usize;
                    // A picture is not square, and no glyph is read from it.
                    let length = if desc.size.height as usize == side {
                        side * side * depth
                    } else {
                        0
                    };
                    self.textures
                        .insert(texture.index, (side, depth, vec![0; length]));
                }
                Command::CreateTextureView(view, texture) => {
                    self.views.insert(view.index, texture.index);
                }
                Command::CreateBindGroup(_, _, entries) if entries.len() == 3 => {
                    self.atlases = [1, 2].map(|at| match &entries[at] {
                        Binding {
                            resource: BindingResource::Texture(view),
                            ..
                        } => self.views[&view.index],
                        other => panic!("{other:?}"),
                    });
                }
                Command::WriteTexture(texture, at, range, ..) => {
                    let (side, depth, pixels) = self.textures.get_mut(&texture.index).unwrap();
                    let width = at.width as usize * *depth;
                    for (y, line) in bytes(range).chunks(width).enumerate() {
                        let start = ((at.y as usize + y) * *side + at.x as usize) * *depth;
                        pixels[start..start + width].copy_from_slice(line);
                    }
                }
                Command::CopyTexture {
                    source,
                    region,
                    target,
                    ..
                } => {
                    let (from, depth, old) = self.textures[&source.index].clone();
                    assert_eq!(region.width as usize, from);
                    let (side, _, pixels) = self.textures.get_mut(&target.index).unwrap();
                    for (y, line) in old.chunks(from * depth).enumerate() {
                        pixels[y * *side * depth..][..line.len()].copy_from_slice(line);
                    }
                }
                Command::CreateBuffer(..) => {}
                Command::WriteBuffer {
                    offset,
                    bytes: range,
                    ..
                } if range.length as usize == UNIFORM => {
                    assert_eq!(*offset, 0);
                    self.uniform = bytes(range).to_vec();
                }
                Command::WriteBuffer {
                    offset,
                    bytes: range,
                    ..
                } => {
                    let end = *offset as usize + range.length as usize;
                    self.cells.resize(self.cells.len().max(end), 0);
                    self.cells[*offset as usize..end].copy_from_slice(bytes(range));
                }
                _ => {}
            }
        }
    }
    fn number(&self, at: usize) -> u32 {
        f32::from_le_bytes(self.uniform[at..at + 4].try_into().unwrap()) as u32
    }
    /// What each cell of the screen shows, read from its place in an atlas. None is a blank.
    fn screen(&self, columns: usize, rows: usize) -> Vec<Option<u32>> {
        let [cell, slot, high, margin] = [8, 16, 20, 24].map(|at| self.number(at) as usize);
        let top = u32::from_le_bytes(self.uniform[40..44].try_into().unwrap()) as usize;
        let dot = cell / 6;
        let read = |at: usize| {
            let row = (at / columns + top) % rows;
            let word = &self.cells[(row * columns + at % columns) * 16..][..4];
            let word = u32::from_le_bytes(word.try_into().unwrap()) as usize;
            let atlas = (word >> 24).checked_sub(1)?;
            let (side, depth, pixels) = &self.textures[&self.atlases[atlas]];
            let (x, y) = (
                (word & 0xfff) * slot + margin,
                (word >> 12 & 0xfff) * high + dot,
            );
            Some((0..32).fold(0, |number, bit| {
                let (x, y) = (x + bit % 5 * dot + dot / 2, y + bit / 5 * dot + dot / 2);
                number | u32::from(pixels[(y * side + x) * depth] > 127) << bit
            }))
        };
        (0..columns * rows).map(read).collect()
    }
}

/// How many cells of `expected` are blank, or the first that shows another character.
fn wrong(memory: &Memory, expected: &[u32], columns: usize) -> Result<usize, String> {
    let screen = memory.screen(columns, expected.len() / columns);
    let mut blanks = 0;
    for (at, (seen, expected)) in screen.iter().zip(expected).enumerate() {
        match seen {
            Some(seen) if seen == expected => {}
            None => blanks += 1,
            Some(seen) => return Err(format!("cell {at} shows {seen:x}, not {expected:x}")),
        }
    }
    Ok(blanks)
}

/// 5,000 characters pass over a screen of 1,000, in an atlas with room for 2,070.
#[test]
fn no_cell_shows_the_glyph_of_another() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    let mut memory = Memory::default();
    stage.surface().grid.borrow_mut().size = 20.0;
    stage.surface().grid.borrow_mut().resize(200, 5);
    let mut shown: Vec<u32> = Vec::new();
    let mut frames = 0;
    for line in 0..27 {
        // Every fifth line is in colour, and some characters stay from line to line.
        let base = if line % 5 == 4 { EMOJI } else { 0x4e00 };
        let numbers: Vec<u32> = (0..200)
            .map(|x| {
                if x < 10 {
                    0x41 + x
                } else {
                    base + line * 200 + x
                }
            })
            .collect();
        shown.extend(&numbers);
        shown.drain(..shown.len().saturating_sub(1000));
        let at = (line as usize).min(4);
        edit(&mut stage, |grid| {
            grid.scroll(isize::from(line > 4));
            grid.set(
                at,
                0,
                &numbers.iter().copied().map(cell).collect::<Vec<_>>(),
            );
        });
        stage.frames()[frames..]
            .iter()
            .for_each(|frame| memory.run(frame));
        frames = stage.frames().len();
        if line >= 4 {
            assert_eq!(wrong(&memory, &shown, 200), Ok(0), "line {line}");
        }
    }
    // The check sees a glyph that is written over one on the screen.
    let mut frame = stage.frames()[frames - 1].clone();
    let taken = u32::from_le_bytes(memory.cells[80..84].try_into().unwrap());
    let written = frame.commands.iter_mut().find_map(|command| match command {
        Command::WriteTexture(texture, at, ..) if texture.index == memory.atlases[0] => Some(at),
        _ => None,
    });
    let written = written.unwrap();
    (written.x, written.y) = (
        (taken & 0xfff) * written.width,
        (taken >> 12 & 0xfff) * written.height,
    );
    memory.run(&frame);
    assert!(wrong(&memory, &shown, 200).is_err());
}

#[test]
fn a_glyph_without_a_place_is_blank_until_one_is_free() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    let mut memory = Memory::default();
    let numbers = |rows: std::ops::Range<u32>| -> Vec<u32> {
        (rows.start * 200..rows.end * 200)
            .map(|n| 0x4e00 + n)
            .collect()
    };
    edit(&mut stage, |grid| {
        grid.size = 20.0;
        grid.resize(200, 12);
        (0..12).for_each(|at| grid.set(at, 0, &row(0x4e00 + at as u32 * 200, 200)));
    });
    stage.frames().iter().for_each(|frame| memory.run(frame));
    assert_eq!(wrong(&memory, &numbers(0..12), 200), Ok(2400 - 2070));
    let before = stage.frames().len();
    edit(&mut stage, |grid| grid.scroll(2));
    stage.frames()[before..]
        .iter()
        .for_each(|frame| memory.run(frame));
    assert_eq!(
        wrong(&memory, &[numbers(2..12), vec![0; 400]].concat(), 200),
        Ok(400)
    );
}

#[test]
fn a_new_device_shows_the_same_screen() {
    let mut stage = stage();
    let expected: Vec<u32> = (0..60).flat_map(|_| 0x4e01..0x4e01 + 200).collect();
    for _ in 0..2 {
        let mut memory = Memory::default();
        stage.frames().iter().for_each(|frame| memory.run(frame));
        assert_eq!(wrong(&memory, &expected, 200), Ok(0));
        stage.lose();
        stage.run(SECOND).unwrap();
    }
    assert_eq!(stage.frames().len(), 1);
}

#[test]
fn a_cluster_a_style_and_a_wide_character_have_glyphs_of_their_own() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    let mut memory = Memory::default();
    let mut accented = 0;
    edit(&mut stage, |grid| {
        grid.resize(7, 1);
        accented = grid.cluster("e\u{301}");
        assert_eq!(accented, grid.cluster("e\u{301}"));
        assert_eq!(grid.cluster("e"), 0x65);
        let wide = Cell {
            flags: WIDE,
            ..cell(0x4e2d)
        };
        let styled = |flags| Cell {
            flags,
            ..cell(0x65)
        };
        let [bold, italic] = [BOLD, BOLD | ITALIC].map(styled);
        let cells = [
            cell(accented),
            cell(0x65),
            wide,
            cell(0x65),
            bold,
            italic,
            cell(0x65),
        ];
        grid.set(0, 0, &cells);
    });
    stage.frames().iter().for_each(|frame| memory.run(frame));
    let screen = memory.screen(7, 1);
    assert_eq!(
        screen[..3],
        [Some(number("e\u{301}")), Some(0x65), Some(0x4e2d)]
    );
    // The face draws nothing in the second half, and what the cell holds does not show.
    assert_eq!(screen[3], Some(0));
    assert_eq!(screen[4..], [Some(0x66), Some(0x68), Some(0x65)]);
}

#[test]
fn rows_that_scroll_in_are_blank() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    let mut memory = Memory::default();
    let mut frames = 0;
    let mut screen = |change: &dyn Fn(&mut Grid)| {
        edit(&mut stage, change);
        stage.frames()[frames..]
            .iter()
            .for_each(|frame| memory.run(frame));
        frames = stage.frames().len();
        memory.screen(1, 3)
    };
    let [a, b, c] = [0x61, 0x62, 0x63].map(Some);
    let filled = screen(&|grid| {
        grid.resize(1, 3);
        (0..3).for_each(|at| grid.set(at, 0, &row(0x61 + at as u32, 1)));
    });
    assert_eq!(filled, [a, b, c]);
    assert_eq!(screen(&|grid| grid.scroll(-1)), [None, a, b]);
    assert_eq!(screen(&|grid| grid.scroll(2)), [b, None, None]);
    assert_eq!(screen(&|grid| grid.scroll(-9)), [None; 3]);
}

#[test]
fn a_reader_gets_the_visible_rows_at_rest_and_after_a_scroll() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    stage.resize([96, 540], 1.0);
    edit(&mut stage, |grid| {
        grid.resize(16, 62);
        for row in 0..62 {
            let cells: Vec<_> = format!("line {row}")
                .chars()
                .map(|ch| cell(ch.into()))
                .collect();
            grid.set(row, 0, &cells);
        }
    });
    // A stream of changes without a reader produces no description or extra frames.
    for n in 0..5 {
        edit(&mut stage, |g| g.set(61, 8, &[cell(65 + n)]));
        assert_eq!(stage.rows(), None);
    }
    stage.read(true);
    stage.run(Duration::ZERO).unwrap();
    let lines = |start: usize| {
        (start..start + 60)
            .map(|n| format!("line {n}"))
            .collect::<Vec<_>>()
            .join("\n")
    };
    let first = stage.rows().unwrap();
    assert_eq!(first.text, lines(0));
    assert_eq!((first.top, first.height, first.selected), (0.0, 9.0, None));

    stage.surface().grid.borrow_mut().scroll(1);
    stage.input(Input::Message(""));
    stage.run(SECOND / 2).unwrap();
    assert_eq!(stage.rows(), None);
    // No more input follows. The final change must still arrive.
    stage.run(SECOND / 2).unwrap();
    let second = stage.rows().unwrap();
    assert_eq!(second.text, lines(1));
    let count = stage.frames().len();
    stage.run(60 * SECOND).unwrap();
    assert_eq!(stage.frames().len(), count);
    assert_eq!(stage.rows(), None);

    edit(&mut stage, |g| g.scroll(1));
    stage.read(false);
    assert_eq!(stage.rows(), None, "discard the text still in flight");
    edit(&mut stage, |g| g.scroll(1));
    assert_eq!(stage.rows(), None);
}

#[test]
fn the_cursor_and_selection_follow_visible_text() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    stage.resize([96, 18], 1.0);
    stage.read(true);
    edit(&mut stage, |g| {
        g.offset = 10.0;
        let cluster = g.cluster("e\u{301}");
        let wide = Cell {
            flags: WIDE,
            ..cell('🦀'.into())
        };
        g.set(1, 0, &[wide, cell(65), cell(cluster)]);
        g.set(2, 0, &[cell(66)]);
        g.cursor = Some(Cursor {
            row: 2,
            column: 3,
            shape: Shape::Bar,
            blinks: false,
            color: [255; 4],
        });
    });
    let rows = stage.rows().unwrap();
    assert_eq!(rows.top, -1.0);
    assert_eq!(rows.text, "🦀e\u{301}\nB  \n");
    assert_eq!(rows.selected, Some(11..11));
    edit(&mut stage, |g| {
        g.selection = Some(Selection {
            start: [1, 2],
            end: [2, 1],
            color: [0; 4],
        })
    });
    let rows = stage.rows().unwrap();
    assert_eq!(&rows.text[rows.selected.unwrap()], "e\u{301}\nB");
    edit(&mut stage, |g| {
        g.selection = None;
        g.offset = 27.0;
    });
    assert_eq!(
        stage.rows().unwrap().selected,
        None,
        "the cursor scrolled out"
    );
}

#[test]
fn a_reader_that_starts_again_hears_the_rows_at_once() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    stage.resize([96, 18], 1.0);
    stage.read(true);
    edit(&mut stage, |grid| grid.set(0, 0, &[cell(65)]));
    let rows = stage.rows().unwrap();

    // The canvas draws while no reader runs.
    stage.read(false);
    stage.run(SECOND / 10).unwrap();
    stage.read(true);
    stage.run(SECOND / 10).unwrap();
    assert_eq!(stage.rows().as_ref(), Some(&rows));

    // A hidden canvas draws nothing, so the grid never learns that the reader stopped.
    stage.hide(true);
    stage.read(false);
    stage.run(SECOND / 10).unwrap();
    stage.read(true);
    stage.hide(false);
    stage.run(SECOND / 10).unwrap();
    assert_eq!(stage.rows(), Some(rows));
}

#[test]
fn a_selection_that_starts_past_the_last_column_starts_on_the_next_row() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    // Four of the grid's columns fit.
    stage.resize([24, 18], 1.0);
    stage.read(true);
    let mut select = |start, end| {
        edit(&mut stage, |grid| {
            grid.resize(8, 2);
            grid.set(0, 0, &[cell(65)]);
            grid.set(1, 0, &[cell(66)]);
            let color = [0; 4];
            grid.selection = Some(Selection { start, end, color });
        });
        stage.rows().unwrap()
    };
    let rows = select([0, 6], [1, 1]);
    assert_eq!(&rows.text[rows.selected.unwrap()], "B");
    assert_eq!(
        select([0, 5], [0, 7]).selected,
        None,
        "all of it is clipped"
    );
}

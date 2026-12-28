//! The visible rows in reading order (LLP 1009 D15).
use crate::cell_flag::WIDE;
use crate::{CLUSTERS, Cell, Grid};
use exact_gpu_surface::{Gpu, MAX_DESCRIPTION_BYTES, Next, Rows, View};
use std::time::Duration;

#[derive(Default)]
pub(crate) struct Told {
    last: Option<Duration>,
    stale: bool,
    seen: Option<Visible>,
}

/// A blink changes the picture without moving the cursor.
#[derive(PartialEq)]
struct Visible {
    marks: Option<[[usize; 2]; 2]>,
    size: [u32; 2],
    scale: f32,
    offset: f32,
}

impl Grid {
    pub(crate) fn tell(&mut self, view: &View, changed: bool, gpu: &mut Gpu<'_>) -> Next {
        if !view.read {
            self.told = Told::default();
            return Next::Rest;
        }
        let selection = self
            .selection
            .filter(|s| s.start < s.end)
            .map(|s| [s.start, s.end]);
        let cursor = self.placed_cursor().map(|c| [[c.row, c.column]; 2]);
        let visible = Visible {
            marks: selection.or(cursor),
            size: view.size,
            scale: view.scale,
            offset: self.offset.round(),
        };
        let told = &mut self.told;
        told.stale |= changed || told.seen.as_ref() != Some(&visible);
        if !told.stale {
            return Next::Rest;
        }
        // A second upload in this draw replaces the first after measuring the font.
        if let Some(last) = told.last {
            let due = last + Duration::from_secs(1);
            if view.time > last && view.time < due {
                return Next::At(due);
            }
        }
        told.last = Some(view.time);
        told.stale = false;
        gpu.describe(self.shown(&visible));
        self.told.seen = Some(visible);
        Next::Rest
    }

    fn shown(&self, visible: &Visible) -> Rows {
        let [width, height] = self.cell().expect("upload measured the font");
        let height = height as f32;
        let offset = visible.offset;
        let first = (offset / height).max(0.0) as usize;
        let last = ((offset + visible.size[1] as f32) / height).ceil() as usize;
        let last = last.min(self.rows);
        let columns = self.columns.min(visible.size[0].div_ceil(width) as usize);
        let mut rows = Rows {
            top: (first as f32 * height - offset) / visible.scale,
            height: height / visible.scale,
            ..Rows::default()
        };
        let marks = visible.marks.map(|[start, end]| {
            // A selection that starts in the clipped part shows from the next row on.
            let next = start != end && start[1] >= columns;
            [if next { [start[0] + 1, 0] } else { start }, end]
        });
        let marks = marks.filter(|[start, end]| {
            if start == end {
                (first..last).contains(&start[0]) && start[1] < columns
            } else {
                start < end && *start < [last, 0] && *end > [first, 0]
            }
        });
        // A mark in the clipped part of a line falls at the end of its visible text.
        let marks = marks.map(|m| m.map(|[row, column]| [row, column.min(columns)]));
        let mut positions = [None; 2];
        'lines: for row in first..last {
            if row > first {
                rows.text.push('\n');
            }
            let begin = (self.top + row) % self.rows * self.columns;
            // Only keep blanks up to the last character or mark.
            let mut end = rows.text.len();
            let mut covered = false;
            for column in 0..=columns {
                if let Some(marks) = marks {
                    for (mark, position) in marks.iter().zip(&mut positions) {
                        if position.is_none() && *mark <= [row, column] {
                            end = rows.text.len();
                            *position = Some(end);
                        }
                    }
                }
                if column == columns {
                    break;
                }
                if covered {
                    covered = false;
                    continue;
                }
                let cell = self.cells[begin + column];
                covered = cell.flags & WIDE != 0;
                self.write(cell, &mut rows.text);
                if !rows.text.ends_with(' ') {
                    end = rows.text.len();
                }
                if end > MAX_DESCRIPTION_BYTES {
                    break 'lines;
                }
            }
            rows.text.truncate(end);
        }
        if let [Some(start), end] = positions {
            rows.selected = Some(start..end.unwrap_or(rows.text.len()));
        }
        rows
    }

    fn write(&self, cell: Cell, text: &mut String) {
        if let Some(cluster) = cell
            .glyph
            .checked_sub(CLUSTERS)
            .and_then(|i| self.clusters.get(i as usize))
        {
            text.extend(cluster.chars().map(printable));
        } else {
            text.push(char::from_u32(cell.glyph).map_or(' ', printable));
        }
    }
}

fn printable(c: char) -> char {
    if c.is_control() { ' ' } else { c }
}

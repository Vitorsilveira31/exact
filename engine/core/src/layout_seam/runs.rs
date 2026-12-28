//! Multi-run inline paragraph run collection (`LLP 1186.005` D1, `LLP 1186.003`).
//!
//! When a `Text` / `AbsentText` paragraph mounts child `Text` runs (`text`, `strong`,
//! `em`, `time` authored in Contract), collects those runs in tree order with their
//! authoritative `ComputedStyle` (including paint-only `color` and `text-decoration`)
//! and forwards them to `LayoutDriver::set_text_runs`.
use super::*;
#[cfg(any(exact_host_appkit, exact_run_room))]
use alloc::string::String;

#[cfg(all(test, exact_run_room))]
mod tests;

#[inline]
fn is_text_slot(kind: LayoutKind) -> bool {
    matches!(kind, LayoutKind::Text | LayoutKind::AbsentText)
}

/// Whether a box is an image that a paragraph can keep room for.
#[inline]
fn is_run_image(kind: LayoutKind) -> bool {
    cfg!(exact_run_room) && kind == LayoutKind::Image
}

pub fn run_decorations(style: &ComputedStyle) -> u8 {
    #[cfg(exact_typography)]
    {
        style.effective_decoration()
    }
    #[cfg(not(exact_typography))]
    {
        style.text_decoration_line()
    }
}

#[cfg(exact_markdown_runs)]
impl crate::Turn<'_> {
    pub(super) fn set_markdown_runs(&mut self, id: SlotId, enabled: bool) -> Result<(), CoreFault> {
        self.stage(|s| {
            let Some(row) = s.layout.rows.get(id) else {
                return Ok(());
            };
            if !is_text_slot(row.kind) || row.markdown == enabled {
                return Ok(());
            }
            s.layout.edit(id, &mut s.scratch.journal)?.markdown = enabled;
            if let Some(driver) = s.layout_links.driver.as_mut() {
                driver.set_markdown(id, enabled)?;
            }
            if enabled || s.layout.paragraph_root(id) != Some(id) {
                s.layout.sync_paragraph_runs(
                    id,
                    None,
                    &mut s.scratch.journal,
                    &mut s.layout_links.driver,
                )?;
            } else if let Some(driver) = s.layout_links.driver.as_mut() {
                driver.set_text_runs(id, None)?;
                s.layout.needs_flush = true;
            }
            Ok(())
        })
    }

    /// Set a text's declared atoms, or the faces its app supplies. A label or an icon can
    /// change what the paragraph measures, so its runs are read again.
    #[cfg(exact_inline_atoms)]
    pub fn set_atoms(
        &mut self,
        id: SlotId,
        faces: bool,
        text: Option<&str>,
    ) -> Result<(), CoreFault> {
        self.stage(|s| {
            let Some(row) = s.layout.rows.get(id) else {
                return Ok(());
            };
            if !is_text_slot(row.kind) {
                return Ok(());
            }
            let mut atoms = row.atoms.as_deref().cloned().unwrap_or_default();
            let held = if faces {
                &mut atoms.faces
            } else {
                &mut atoms.kinds
            };
            let text = text.unwrap_or_default();
            if held == text {
                return Ok(());
            }
            *held = text.into();
            let markdown = row.markdown;
            s.layout.edit(id, &mut s.scratch.journal)?.atoms = Some(alloc::rc::Rc::new(atoms));
            if markdown {
                s.layout.sync_paragraph_runs(
                    id,
                    None,
                    &mut s.scratch.journal,
                    &mut s.layout_links.driver,
                )?;
            }
            Ok(())
        })
    }
}

/// The runs of a paragraph, and the text and the room beside it that each belongs to.
#[derive(Default)]
struct Runs {
    list: Vec<OwnedTextRun>,
    #[cfg(exact_run_room)]
    rooms: Vec<(SlotId, [i32; 2])>,
}

#[cfg(exact_run_room)]
impl Runs {
    /// Puts the horizontal border and padding of `element` before the first and after the last of
    /// its texts, which are the runs from `start` (CSS 2.2 §8.6). An image is one text with its
    /// own width before it.
    fn pad(&mut self, element: SlotId, start: usize, style: &ComputedStyle, kind: LayoutKind) {
        use crate::style_ir::{Direction, StyleValue};
        self.rooms.resize(self.list.len(), (element, [0; 2]));
        let own = start..self.list.len();
        let shown = |i: &usize| !self.list[*i].text.is_empty();
        // White space at the edge of a line can collapse, so a run with a word takes the room first.
        let stays = |i: &usize| {
            let run = &self.list[*i];
            let kept = matches!(run.whitespace, WHITE_SPACE_PRE | WHITE_SPACE_PRE_WRAP);
            shown(i) && (kept || !run.text.trim_ascii().is_empty())
        };
        let ends =
            |run: &dyn Fn(&usize) -> bool| Some((own.clone().find(run)?, own.clone().rfind(run)?));
        let (Some((first, last)), true) = (ends(&stays).or_else(|| ends(&shown)), PLACES_ROOM)
        else {
            return;
        };
        // The box that a percentage reads is not known yet, so it counts as nothing.
        let units = |length: StyleValue| length.length(0).ok().flatten().unwrap_or(0).max(0);
        let border = style.layout_border();
        let [left, right] =
            [3, 1].map(|side| units(style.padding[side]) + (border[side] * 64.) as i32);
        let rtl = style.direction == Direction::Rtl;
        let (before, after) = match kind {
            LayoutKind::Image => {
                // Pango shapes the joiner as a rectangle. Its em is the image height, which an
                // image has only after its styles.
                #[cfg(target_os = "linux")]
                if units(style.height) > 0 {
                    self.list[first].size = points(units(style.height));
                }
                (units(style.width), 0)
            }
            _ if rtl => (right, left),
            _ => (left, right),
        };
        for (i, side, units) in [(first, 0, before), (last, 1, after)] {
            self.rooms[i].1[side] += units;
            self.list[i].room[side] += points(units);
        }
    }
}

/// Hosts that measure the room with the text and place it on the same line.
#[cfg(exact_run_room)]
const PLACES_ROOM: bool = cfg!(any(
    test,
    target_os = "linux",
    exact_host_appkit,
    all(
        target_os = "ios",
        not(any(exact_apple_canvas, exact_android_canvas))
    )
));

/// The text that a host measures for a run with room beside it, in points. Unicode reserves this
/// character for a program's own use.
#[cfg(exact_run_room)]
pub(super) fn with_room([before, after]: [f32; 2], text: &str) -> String {
    alloc::format!("\u{FDD0}{before} {after}\u{FDD0}{text}")
}

impl LayoutSeam {
    fn paragraph_root(&self, mut slot: SlotId) -> Option<SlotId> {
        let row = self.rows.get(slot)?;
        let mut root = is_text_slot(row.kind).then_some(slot);
        if root.is_none() && !is_run_image(row.kind) {
            return None;
        }
        while let Some(parent) = self.rows.get(slot).and_then(|r| r.parent) {
            let Some(prow) = self.rows.get(parent) else {
                break;
            };
            if !is_text_slot(prow.kind) {
                break;
            }
            root = Some(parent);
            slot = parent;
        }
        root
    }

    /// The output of a row. A run shrinks by as much as its paragraph.
    pub(super) fn row_output(&self, row: &LayoutRow, style: &ComputedStyle) -> LayoutOutput {
        #[cfg_attr(not(exact_text_fit), allow(unused_mut))]
        let mut output = row.output_with_style(style);
        #[cfg(exact_text_fit)]
        if let Some(root) = (row.parent)
            .filter(|_| is_text_slot(row.kind))
            .and_then(|parent| self.rows.get(self.paragraph_root(parent)?))
            .filter(|root| root.shrunk != 0)
        {
            let from = font_size(root.kind, &root.style.get()).units;
            let own = font_size(row.kind, style).units;
            output.text = output.text.resized();
            output.font_size = points::shrunk_size(own, root.shrunk, from);
        }
        output
    }

    /// Mark the runs of a paragraph that shrinks to another size.
    #[cfg(exact_text_fit)]
    pub(super) fn touch_runs(
        rows: &mut PagedColumn<LayoutRow>,
        j: &mut TxnJournal,
        paragraph: SlotId,
    ) -> Result<(), CoreFault> {
        let mut next = rows.get(paragraph).and_then(|row| row.first.get());
        while let Some(id) = next {
            j.before_layout(id, rows)?;
            Self::touch_runs(rows, j, id)?;
            next = rows.get(id).and_then(|row| row.next.get());
        }
        Ok(())
    }

    #[cfg(exact_markdown_runs)]
    fn read_markdown(&self, row: &LayoutRow) -> Result<Vec<OwnedTextRun>, CoreFault> {
        let style = row.style.get();
        #[cfg(not(exact_inline_atoms))]
        let read = self.markdown_runs.ok_or(CoreFault::InvalidPlan)?;
        #[cfg(exact_inline_atoms)]
        let none = AtomSource::default();
        #[cfg(exact_inline_atoms)]
        let read = {
            let read = self.markdown_runs.as_ref().ok_or(CoreFault::InvalidPlan)?;
            let atoms = row.atoms.as_deref().unwrap_or(&none);
            move |text: &str, style: &ComputedStyle| read(text, style, atoms)
        };
        // The reader transforms the words it shows, never the source.
        Ok(row.text.with_str(|text| read(text, &style)))
    }

    fn collect_descendant_runs(
        &self,
        slot: SlotId,
        para_color: u32,
        out: &mut Runs,
    ) -> Result<(), CoreFault> {
        let mut cur = self.rows.get(slot).and_then(|r| r.first.get());
        while let Some(child) = cur {
            let Some(row) = self.rows.get(child) else {
                break;
            };
            let next = row.next.get();
            // A `display: none` run makes no run and no width (CSS Display 3 §2.5).
            if (is_text_slot(row.kind) || is_run_image(row.kind))
                && row.style.get().display != crate::style_ir::Display::None
            {
                #[cfg(exact_run_room)]
                let start = out.list.len();
                if row.first.is_some() && !row.formatted_time {
                    self.collect_descendant_runs(child, para_color, out)?;
                } else if row.kind != LayoutKind::AbsentText {
                    let style = row.style.get();
                    let color_rgba = if style.color != para_color {
                        style.color
                    } else {
                        0
                    };
                    #[cfg(exact_markdown_runs)]
                    if row.markdown {
                        let mut runs = self.read_markdown(row)?;
                        for run in &mut runs {
                            run.color_rgba = color_rgba;
                        }
                        out.list.append(&mut runs);
                        #[cfg(exact_run_room)]
                        out.pad(child, start, &style, row.kind);
                        cur = next;
                        continue;
                    }
                    let font = font_size(row.kind, &style);
                    let transform = style.text_transform();
                    let text = row.text.with_str(|text| {
                        // An image is a word joiner with room for it.
                        let text = if is_run_image(row.kind) {
                            "\u{2060}"
                        } else {
                            text
                        };
                        crate::style_ir::apply_text_transform(text, transform).into_owned()
                    });
                    let typography = style.typography();
                    out.list.try_reserve(1)?;
                    out.list.push(OwnedTextRun {
                        whitespace: typography.whitespace,
                        overflow_wrap: typography.overflow_wrap,
                        text,
                        size: font.points(),
                        weight: font.weight,
                        face: font.face,
                        leading: font.leading(),
                        letter_spacing: f32::from_bits(typography.spacing),
                        color_rgba,
                        decorations: run_decorations(&style),
                        language: typography.language,
                        #[cfg(exact_text_fit)]
                        own: (font.units, style.text.start),
                        ..Default::default()
                    });
                }
                #[cfg(exact_run_room)]
                out.pad(child, start, &row.style.get(), row.kind);
            }
            cur = next;
        }
        Ok(())
    }

    /// Rebuilds the outermost enclosing text paragraph's `OwnedTextRun` list when
    /// `slot` participates in a nested multi-run paragraph. O(1) no-op on ordinary
    /// single-run text nodes and non-text containers.
    pub(super) fn sync_paragraph_runs(
        &mut self,
        slot: SlotId,
        was_child_of: Option<SlotId>,
        _j: &mut TxnJournal,
        driver: &mut Option<Box<dyn LayoutDriver>>,
    ) -> Result<(), CoreFault> {
        if cfg!(exact_text_root) {
            return Ok(());
        }
        let Some(para) = was_child_of
            .and_then(|p| self.paragraph_root(p))
            .or_else(|| self.paragraph_root(slot))
        else {
            return Ok(());
        };
        let Some(prow) = self.rows.get(para) else {
            return Ok(());
        };
        #[cfg(exact_markdown_runs)]
        if prow.markdown && prow.first.is_none() {
            if let Some(d) = driver.as_mut() {
                let runs = self.read_markdown(prow)?;
                d.set_text_runs(para, Some(runs.into_boxed_slice()))?;
                self.needs_flush = true;
            }
            return Ok(());
        }
        // Fast path: plain single-run text with no children and not recovering from child unmount.
        if prow.first.is_none() && was_child_of.is_none() {
            return Ok(());
        }
        let para_color = prow.style.get().color;
        let mut runs = Runs::default();
        if prow.first.is_some() && !prow.formatted_time {
            self.collect_descendant_runs(para, para_color, &mut runs)?;
        }
        #[cfg(exact_run_room)]
        {
            // An element can become a paragraph of its own.
            runs.rooms.push((para, [0; 2]));
            for leaf in runs.rooms.chunk_by(|a, b| a.0 == b.0) {
                let (id, sum) = (leaf[0].0, |side| leaf.iter().map(|r| r.1[side]).sum());
                let room = [sum(0), sum(1)];
                if self.row(id)?.room != room {
                    self.edit(id, _j)?.room = room;
                }
            }
        }
        let runs = runs.list;
        let payload = (!runs.is_empty()).then(|| runs.into_boxed_slice());
        if let Some(d) = driver.as_mut() {
            d.set_text_runs(para, payload)?;
        }
        self.needs_flush = true;
        Ok(())
    }
}

// The native measure callback takes one whitespace mode per paragraph. Resolve
// its runs here on Tier 1, leaving source strings and Tier 2 offsets intact.
#[cfg(exact_host_appkit)]
pub(super) fn mac_measure_text(
    runs: &[OwnedTextRun],
    mut paragraph: crate::style_ir::TypographyRows,
) -> (crate::style_ir::TypographyRows, Vec<String>) {
    const PRE_LINE: u8 = 3;
    if !runs
        .iter()
        .any(|r| r.text.bytes().any(|b| b.is_ascii_whitespace()))
    {
        return (paragraph, Vec::new());
    }
    let mut result: Vec<String> = Vec::with_capacity(runs.len());
    let mut pending: Option<usize> = None;
    let mut after_cr = false;
    let mut at_start = true;
    for (i, run) in runs.iter().enumerate() {
        let preserve = matches!(run.whitespace, WHITE_SPACE_PRE | WHITE_SPACE_PRE_WRAP);
        let lines = preserve || run.whitespace == PRE_LINE;
        result.push(String::with_capacity(run.text.len()));
        for ch in run.text.chars() {
            let pair = after_cr && ch == '\n';
            after_cr = ch == '\r';
            if pair {
                continue;
            }
            if lines && matches!(ch, '\r' | '\n') {
                pending = None;
                result[i].push('\n');
                at_start = true;
            } else if !preserve && ch.is_ascii_whitespace() {
                if !at_start {
                    pending.get_or_insert(i);
                }
            } else {
                if let Some(previous) = pending.take() {
                    result[previous].push(' ');
                }
                result[i].push(ch);
                at_start = false;
            }
        }
    }
    // Keep the paragraph's wrapping and clamp, but never trim a run again.
    if paragraph.whitespace == WHITE_SPACE_NOWRAP {
        paragraph.clamp = 1;
    }
    paragraph.whitespace = match paragraph.whitespace {
        WHITE_SPACE_NOWRAP | WHITE_SPACE_PRE => WHITE_SPACE_PRE,
        _ => WHITE_SPACE_PRE_WRAP,
    };
    (paragraph, result)
}

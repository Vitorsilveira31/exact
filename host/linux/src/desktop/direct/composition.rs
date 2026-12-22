//! One text input per seat. Each editor owns a distinct range of commit
//! serials. Only committed text crosses to the application worker.
use super::*;
use wayland_protocols::wp::text_input::zv3::client::zwp_text_input_v3::{
    ChangeCause, ContentHint, ContentPurpose, Event, ZwpTextInputV3,
};

fn surrounding(value: &str, cursor: usize, anchor: usize) -> (&str, i32, i32) {
    const LIMIT: usize = 4000;
    let span = cursor.abs_diff(anchor);
    if span > LIMIT {
        return ("", 0, 0);
    }
    let start = cursor.min(anchor).saturating_sub((LIMIT - span) / 2);
    let start = value.ceil_char_boundary(start.min(value.len().saturating_sub(LIMIT)));
    let end = value.floor_char_boundary((start + LIMIT).min(value.len()));
    let text = &value[start..end];
    if text.contains('\0') {
        return ("", 0, 0);
    }
    (text, (cursor - start) as i32, (anchor - start) as i32)
}

// The two byte counts exclude the selection. Validate both sides before
// changing anything, including a commit in the same batch.
fn replace(
    value: &mut String,
    cursor: &mut usize,
    anchor: &mut usize,
    delete: (u32, u32),
    commit: Option<&str>,
) -> bool {
    let (before, after) = (delete.0 as usize, delete.1 as usize);
    let left = (*cursor).min(*anchor);
    let right = (*cursor).max(*anchor);
    if delete != (0, 0) {
        let (window, a, b) = surrounding(value, left, right);
        if before > a as usize || after > window.len() - b as usize {
            return false;
        }
    }
    let start = left - before;
    let end = right + after;
    if !value.is_char_boundary(start) || !value.is_char_boundary(end) {
        return false;
    }
    if let Some(text) = commit {
        let text = text.split(['\r', '\n']).next().unwrap_or_default();
        value.replace_range(start..end, text);
        *cursor = start + text.len();
        *anchor = *cursor;
    } else if delete != (0, 0) {
        value.replace_range(right..end, "");
        value.replace_range(start..left, "");
        *cursor -= before;
        *anchor -= before;
    } else {
        return false;
    }
    true
}

#[derive(Default)]
struct Batch {
    commit: Option<String>,
    delete: (u32, u32),
    mark: Option<Mark>,
}

pub(super) struct Mark {
    pub(super) text: String,
    begin: i32,
    end: i32,
}

pub(super) struct Method {
    object: ZwpTextInputV3,
    entered: bool,
    serial: u32,
    waiting: bool,
    from_method: bool,
    sent: Option<(String, i32, i32, Rect)>,
    batch: Batch,
    active: Option<u64>,
    since: u32,
}

impl Method {
    pub fn new(object: ZwpTextInputV3) -> Self {
        Self {
            object,
            entered: false,
            serial: 0,
            waiting: false,
            from_method: false,
            sent: None,
            batch: Batch::default(),
            active: None,
            since: 0,
        }
    }

    fn commit(&mut self) {
        self.object.commit();
        self.serial = self.serial.wrapping_add(1);
    }

    fn clear(&mut self) {
        self.batch = Batch::default();
        self.active = None;
        self.sent = None;
        self.waiting = false;
        self.from_method = false;
    }

    pub fn sync(&mut self, mut editor: Option<&mut Editor>) {
        if !self.entered {
            return;
        }
        let session = editor.as_ref().map(|e| e.session);
        let reset = editor
            .as_mut()
            .is_some_and(|e| std::mem::take(&mut e.reset));
        if self.active.is_some() && (self.active != session || reset) {
            self.object.disable();
            self.commit();
            self.clear();
        }
        let Some(e) = editor.filter(|_| !self.waiting) else {
            return;
        };
        let caret = e.caret.get();
        let (text, cursor, anchor) = surrounding(&e.value, e.cursor, e.anchor);
        if let Some((old, prev, other, rect)) = &self.sent {
            if (old.as_str(), *prev, *other, *rect) == (text, cursor, anchor, caret) {
                self.from_method = false;
                return;
            }
        } else {
            self.active = session;
            self.since = self.serial.wrapping_add(1);
            self.object.enable();
            self.object
                .set_content_type(ContentHint::empty(), ContentPurpose::Normal);
        }
        if !std::mem::take(&mut self.from_method) {
            self.object.set_text_change_cause(ChangeCause::Other);
        }
        self.object
            .set_surrounding_text(text.to_owned(), cursor, anchor);
        self.object
            .set_cursor_rectangle(caret.x, caret.y, caret.w, caret.h);
        self.commit();
        self.sent = Some((text.to_owned(), cursor, anchor, caret));
    }
}

impl Editor {
    pub fn cancel_mark(&mut self) -> bool {
        self.compose.cancel();
        if self.mark.take().is_some() {
            self.reset = true;
            true
        } else {
            false
        }
    }

    // The layout is a temporary projection. Keep selection and stored text
    // intact until the input method commits or cancels the composition.
    pub fn layout_text(&self, label: &pango::Layout) -> (usize, usize, bool) {
        let Some(mark) = self.mark.as_ref() else {
            label.set_text(&self.value);
            return (self.cursor, self.anchor, true);
        };
        let left = self.cursor.min(self.anchor);
        let mut text = self.value.clone();
        text.replace_range(left..self.cursor.max(self.anchor), &mark.text);
        label.set_text(&text);
        let attrs = label
            .attributes()
            .and_then(|a| a.copy())
            .unwrap_or_default();
        let mut line: pango::Attribute =
            pango::AttrInt::new_underline(pango::Underline::Single).into();
        line.set_start_index(left as u32);
        line.set_end_index((left + mark.text.len()) as u32);
        attrs.insert(line);
        label.set_attributes(Some(&attrs));
        if mark.begin == -1 && mark.end == -1 {
            return (left, left, false);
        }
        let offset = |i: i32| {
            let i = i as usize;
            left + if mark.text.is_char_boundary(i) {
                i
            } else {
                mark.text.len()
            }
        };
        (offset(mark.begin), offset(mark.end), true)
    }
}

fn in_session(first: u32, last: u32, event: u32) -> bool {
    last.wrapping_sub(event) <= last.wrapping_sub(first)
}

impl Model {
    pub(super) fn commit_text(&mut self, delete: (u32, u32), text: Option<&str>) {
        let Some(e) = &mut self.editor else {
            return;
        };
        e.compose.cancel();
        if replace(&mut e.value, &mut e.cursor, &mut e.anchor, delete, text) {
            self.dirty = true;
            self.send_edit();
        }
    }
}

impl Method {
    pub fn receive(&mut self, host: &mut Model, event: Event) {
        if matches!(event, Event::Enter { .. } | Event::Leave { .. }) {
            self.entered = matches!(event, Event::Enter { .. });
            self.clear();
            if let Some(e) = &mut host.editor {
                e.compose.cancel();
                host.dirty |= e.mark.take().is_some();
            }
            return;
        }
        let Some(e) = host
            .editor
            .as_mut()
            .filter(|e| self.active == Some(e.session) && !e.reset)
        else {
            return;
        };
        match event {
            Event::CommitString { text } => self.batch.commit = text,
            Event::DeleteSurroundingText {
                before_length,
                after_length,
            } => self.batch.delete = (before_length, after_length),
            Event::PreeditString {
                text,
                cursor_begin,
                cursor_end,
            } => {
                self.batch.mark = text.filter(|s| !s.is_empty()).map(|text| Mark {
                    text,
                    begin: cursor_begin,
                    end: cursor_end,
                });
            }
            Event::Done { serial } => {
                // Apply an older batch in order, but wait for a matching
                // serial before sending the next surrounding text.
                let batch = std::mem::take(&mut self.batch);
                if !in_session(self.since, self.serial, serial) {
                    return;
                }
                self.waiting = serial != self.serial;
                host.dirty |= e.mark.is_some() || batch.mark.is_some();
                e.mark = batch.mark;
                self.from_method = true;
                host.commit_text(batch.delete, batch.commit.as_deref());
            }
            _ => {}
        }
    }
}

#[cfg(test)]
#[path = "composition_tests.rs"]
mod tests;

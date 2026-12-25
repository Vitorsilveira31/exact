//! What each `iframe` of the page shows, and where (LLP 1271.009).
//!
//! This is the engine thread's half. The window's half is `win32/frames.rs`.
use crate::{Host, Sources};
use display::{frame::Grid, host::pages::Page, Rect};
use std::{collections::HashMap, path::PathBuf, sync::Arc};

/// What an app's own program gives its frames.
#[derive(Default)]
pub struct Web {
    /// The HTML of each bundled document, by the number of its declaration.
    pub documents: HashMap<u32, Arc<str>>,
    /// Where WebView2 keeps its files.
    pub folder: PathBuf,
    /// A person who develops the app can inspect a document.
    pub inspect: bool,
}

/// One `iframe` for the frame just shown, in client pixels.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Shown {
    pub node: u32,
    /// Another number for each document that this window opens.
    pub document: u64,
    /// None when the source names nothing that this app can show.
    pub html: Option<Arc<str>>,
    /// Its box inside the border. It is empty while a dialog or the page hides it.
    pub area: Rect,
    /// The part that scroll ports and the window leave visible.
    pub clip: Rect,
    /// What the frame draws over it.
    pub covers: Vec<Rect>,
    /// The width of its box in layout units.
    pub width: f32,
}

/// The height that a loaded document needs at a width of its frame.
pub struct Measured {
    pub document: u64,
    /// The [`Shown::width`] of that frame.
    pub width: f32,
    /// The width that the document has inside the border and its height, in pixels.
    pub inside: (f32, f32),
}

struct Open {
    page: Page,
    document: u64,
    html: Option<Arc<str>>,
    loaded: bool,
}

#[derive(Default)]
pub(crate) struct Frames {
    web: Option<Arc<Web>>,
    open: Vec<(u32, Open)>,
    turn: Option<(u64, u64, u64)>,
    documents: u64,
}

impl Frames {
    pub fn new(web: Option<Arc<Web>>) -> Self {
        Self {
            web,
            ..Self::default()
        }
    }

    fn read<C: Sources>(&mut self, host: &Host<C>) {
        let turn = Some(host.pages_turn());
        if self.web.is_none() || self.turn == turn {
            return;
        }
        let mut last = std::mem::take(&mut self.open);
        let mut whole = true;
        for (node, page) in host.mounted_pages() {
            let at = last.iter().position(|(old, _)| *old == node);
            let old = at.map(|at| last.swap_remove(at).1);
            // The engine has not projected this one yet. Ask again for the next frame.
            whole &= page.is_some();
            let Some(page) = page else {
                self.open.extend(old.map(|old| (node, old)));
                continue;
            };
            let open = match old.filter(|old| old.page.same(&page)) {
                Some(old) => Open { page, ..old },
                None => {
                    self.documents += 1;
                    let bundled = &self.web.as_ref().unwrap().documents;
                    // WebView2 takes at most 2 MiB, with two bytes for each letter and the end.
                    let html = page.html(bundled).filter(|html| html.len() < 1 << 20);
                    Open {
                        html: html.map(Into::into),
                        page,
                        document: self.documents,
                        loaded: false,
                    }
                }
            };
            self.open.push((node, open));
        }
        self.turn = turn.filter(|_| whole);
    }

    /// Describe the web views for the frame that `host` has just presented.
    pub fn publish<C: Sources>(&mut self, host: &Host<C>, shown: (u32, u32)) -> Arc<[Shown]> {
        self.read(host);
        let grid = Grid::new(host.size(), shown);
        let boxes = host.presented().map_or(&[][..], |painted| &painted.pages);
        let each = self.open.iter().map(|(node, open)| {
            let mut shown = Shown {
                node: *node,
                document: open.document,
                html: open.html.clone(),
                area: Rect::default(),
                clip: Rect::default(),
                covers: Vec::new(),
                width: host.snapshot().item(*node).map_or(0., |i| i.node.width),
            };
            if let Some(page) = boxes.iter().find(|page| page.node == *node) {
                shown.area = grid.rect(page.rect);
                shown.clip = grid.rect(page.clip).intersect(shown.area);
                shown.covers = page.above.iter().map(|&r| grid.rect(r)).collect();
            }
            shown
        });
        each.collect()
    }

    /// Apply a height that the window measured, unless the page has moved on.
    pub fn deliver<C: Sources>(
        &mut self,
        host: &mut Host<C>,
        measured: Measured,
        shown: (u32, u32),
    ) -> Result<(), String> {
        self.read(host);
        let mut open = self.open.iter_mut();
        let Some((_, open)) = open.find(|(_, open)| open.document == measured.document) else {
            return Ok(());
        };
        let (_, scale) = Grid::new(host.size(), shown).scale();
        let (width, height) = measured.inside;
        // A whole unit more is better than a scroll bar. The engine keeps the proportions of a
        // size, and the border takes a part of the width.
        let height = (height / scale).ceil() * scale;
        let size = (measured.width, height * measured.width / width.max(1.));
        let first = !open.loaded;
        open.loaded |= host.measure_page(&open.page, size, first)?;
        Ok(())
    }
}

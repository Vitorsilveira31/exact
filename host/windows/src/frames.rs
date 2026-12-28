//! What each `iframe` of the page shows, and where (LLP 1271.009).
//!
//! This is the engine thread's half. The window's half is `win32/frames.rs`.
use crate::{Host, Sources};
use display::{
    frame::Grid,
    host::pages::{Ask, Entry, Page, Told},
    Rect,
};
use exact_plan::EventKind;
use std::{
    collections::{hash_map::RandomState, HashMap},
    hash::BuildHasher,
    path::PathBuf,
    sync::{Arc, Mutex},
};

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

/// The first script of a document that may run scripts. It passes on what the document posts to
/// its own window, with the document's number, and says that number once it can hear the app.
/// WebView2 has no world of scripts apart from the document's, so the window checks what it gets.
const LISTENER: &str = r#"<script>(() => {
  const app = chrome.webview, send = app.postMessage.bind(app);
  addEventListener("message", ({ isTrusted, source, data }) => {
    if (isTrusted && source === window && typeof data === "string" && data.length <= 4096)
      send([DOCUMENT, data.toWellFormed()]);
  });
  app.addEventListener("message", ({ data }) => dispatchEvent(new MessageEvent("message", { data })));
  send(DOCUMENT);
  document.currentScript.remove();
})()</script>"#;

/// What an `iframe` shows.
#[derive(Clone, Debug, Default, PartialEq)]
pub enum Content {
    /// Its source names nothing that this app can show.
    #[default]
    Nothing,
    /// A document of the app.
    Html(Arc<str>),
    /// The address of a page on the web.
    Web(Arc<str>),
}

/// One `iframe` for the frame just shown, in client pixels.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Shown {
    pub node: u32,
    /// Another number for each document that this window opens.
    pub document: u64,
    pub content: Content,
    pub scripts: bool,
    /// The app listens to what this page of the web does.
    pub listens: bool,
    /// How the keyboard came to it, while it has the focus of the page.
    pub entry: Option<Entry>,
    /// Its box inside the border. It is empty while a dialog or the page hides it.
    pub area: Rect,
    /// The part that scroll ports and the window leave visible.
    pub clip: Rect,
    /// What the frame draws over it.
    pub covers: Vec<Rect>,
    /// The width of its box in layout units.
    pub width: f32,
}

/// What the window learned of a document, by its number.
pub enum Heard {
    Measured(Measured),
    /// A page of the web has loaded.
    Loaded(u64),
    /// It has the keyboard.
    Entered(u64),
    /// Tab went past its end, or with `back` past its start.
    Left {
        document: u64,
        back: bool,
    },
    /// A text for the app.
    Said(u64, String),
    /// It says and hears nothing more.
    Closed(u64),
}

/// What the web pages did since the engine's thread last looked, by the number of the document. A
/// page can change its title and its address faster than the app follows, so the last of such
/// changes in a row counts.
#[derive(Clone, Default)]
pub(crate) struct Reports(Arc<Mutex<Vec<(u64, Told)>>>);

impl Reports {
    /// Whether this is the first one that waits.
    pub fn add(&self, document: u64, told: Told) -> bool {
        let mut waiting = self.0.lock().unwrap();
        let first = waiting.is_empty();
        let changes = |told: &Told| told.event == EventKind::Currententrychange;
        let last = waiting.iter_mut().rfind(|(of, _)| *of == document);
        match last {
            Some((_, last)) if changes(last) && changes(&told) => *last = told,
            _ => waiting.push((document, told)),
        }
        first
    }
}

/// The height that a loaded document needs at a width of its frame.
pub struct Measured {
    pub document: u64,
    /// The [`Shown::width`] of that frame.
    pub width: f32,
    /// The height of the document inside the border, in pixels.
    pub height: f32,
}

struct Open {
    page: Page,
    document: u64,
    content: Content,
    loaded: bool,
}

impl Open {
    fn scripts(&self) -> bool {
        self.page.scripts && self.content != Content::Nothing
    }
}

#[derive(Default)]
pub(crate) struct Frames {
    web: Option<Arc<Web>>,
    open: Vec<(u32, Open)>,
    turn: Option<(u64, u64, u64)>,
    documents: u64,
    numbers: RandomState,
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
                    let web = host.web_page(&page);
                    self.open(page, web)
                }
            };
            self.open.push((node, open));
        }
        self.turn = turn.filter(|_| whole);
    }

    /// Open the document of a page, also when it is open already.
    fn open(&mut self, page: Page, web: bool) -> Open {
        self.documents += 1;
        // The scripts of a document cannot guess the number of the next one.
        let document = self.numbers.hash_one(self.documents) >> 33;
        let content = if web {
            Content::Web(page.source.clone())
        } else {
            let bundled = &self.web.as_ref().unwrap().documents;
            let first = page.scripts.then(|| {
                let number = document.to_string();
                LISTENER.replace("DOCUMENT", &number)
            });
            let html = page.html(bundled, &first.unwrap_or_default());
            // WebView2 takes at most 2 MiB, with two bytes for each letter and the end.
            let html = html.filter(|html| html.len() < 1 << 20);
            html.map_or(Content::Nothing, |html| Content::Html(html.into()))
        };
        Open {
            page,
            document,
            content,
            loaded: false,
        }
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
                content: open.content.clone(),
                scripts: open.scripts(),
                listens: open.page.listens && matches!(open.content, Content::Web(_)),
                entry: host.page_entry(*node),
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

    /// What actions asked of the web views, by the number of the document. To load a document of
    /// the app again is to open another one.
    pub fn asks<C: Sources>(&mut self, host: &mut Host<C>) -> Vec<(u64, Ask)> {
        self.read(host);
        // Until the engine has projected each `iframe`, an ask can be for a document to come.
        if self.turn.is_none() {
            return Vec::new();
        }
        let mut sent = Vec::new();
        for (node, ask) in host.take_asks() {
            let Some(at) = self.open.iter().position(|(at, _)| *at == node) else {
                continue;
            };
            let open = &self.open[at].1;
            let web = matches!(open.content, Content::Web(_));
            match ask {
                Ask::Post(_) if web || !open.scripts() => (),
                Ask::Navigate(_) | Ask::Traverse(_) | Ask::Stop | Ask::Refused if !web => (),
                Ask::Reload { .. } if !web => {
                    let page = open.page.clone();
                    self.open[at].1 = self.open(page, false);
                }
                ask => sent.push((open.document, ask)),
            }
        }
        sent
    }

    /// Run what the web pages did, unless the app has moved on. Say whether there was anything.
    pub fn told<C: Sources>(
        &mut self,
        host: &mut Host<C>,
        reports: &Reports,
    ) -> Result<bool, String> {
        let reports = std::mem::take(&mut *reports.0.lock().unwrap());
        if reports.is_empty() {
            return Ok(false);
        }
        self.read(host);
        for (document, told) in &reports {
            if let Some((_, open)) = self.open.iter().find(|(_, o)| o.document == *document) {
                host.page_told(&open.page, told)?;
            }
        }
        Ok(true)
    }

    /// Apply what the window heard of a document, unless the page has moved on.
    pub fn deliver<C: Sources>(
        &mut self,
        host: &mut Host<C>,
        heard: Heard,
        shown: (u32, u32),
    ) -> Result<(), String> {
        self.read(host);
        let (Heard::Measured(Measured { document, .. })
        | Heard::Loaded(document)
        | Heard::Entered(document)
        | Heard::Left { document, .. }
        | Heard::Said(document, _)
        | Heard::Closed(document)) = heard;
        let mut open = self.open.iter_mut();
        let Some((node, open)) = open.find(|(_, open)| open.document == document) else {
            return Ok(());
        };
        let measured = match heard {
            Heard::Measured(measured) => measured,
            Heard::Loaded(_) => return host.page_loaded(&open.page),
            Heard::Entered(_) => {
                host.enter_page(*node);
                return Ok(());
            }
            Heard::Left { back, .. } => return host.leave_page(*node, back),
            Heard::Said(_, text) => return host.page_said(&open.page, Some(&text)),
            Heard::Closed(_) => return host.page_said(&open.page, None),
        };
        let (_, scale) = Grid::new(host.size(), shown).scale();
        // A whole unit more is better than a scroll bar.
        let height = (measured.height / scale).ceil() * scale;
        let size = (measured.width, height);
        let first = !open.loaded;
        open.loaded |= host.measure_page(&open.page, size, first)?;
        Ok(())
    }
}

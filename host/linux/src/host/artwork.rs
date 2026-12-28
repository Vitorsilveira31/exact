//! Pictures' sizes and results, and drawings, for a window that paints itself (LLP 1271.003).
use super::*;
use exact_core_engine::{CaptionAxis, ImageNodeRow, VectorNodeRow};
use exact_image_api::ImageSize;
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::Arc;

/// What a drawing shows.
#[derive(Clone, Copy, Debug)]
pub enum Subject<'a> {
    /// An image's `symbol:` source.
    Symbol(&'a str),
    /// The `svg` at this place in the plan, with what its parts have now.
    Vector { site: u32, parts: &'a [Part<'a>] },
}

/// One part of a drawing. Its colours are `0xRRGGBBAA`.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Part<'a> {
    pub node: u32,
    pub parent: Option<u32>,
    pub site: u32,
    pub current: u32,
    pub fill: u32,
    pub stroke: u32,
    pub shape: &'a exact_vector::shapes::ShapeValues,
}

pub struct Art<'a> {
    pub subject: Subject<'a>,
    /// `currentColor` at the drawing.
    pub ink: u32,
    pub dark: bool,
    /// The box to fill, in the frame's pixels.
    pub size: (u32, u32),
}

/// Draws symbols and vectors, and knows what became of each picture.
pub trait Artist {
    fn draw(&mut self, art: &Art<'_>) -> Option<Rc<Picture>>;

    /// A picture's box in the frame's pixels, each time the page draws it.
    fn drawn(&mut self, source: &str, size: (u32, u32));

    /// Whether a source has more pixels to give than the page holds for its box.
    fn wants(&self, source: &str) -> bool;

    /// A source's natural size, or the reason of its failure. `None` while it loads.
    fn outcome(&mut self, source: &str) -> Option<Result<(f32, f32), Arc<str>>>;
}

type Size = (f32, f32);

/// How a symbol image looks now.
pub(crate) struct Symbol {
    /// Its natural side, which `font` sets.
    pub side: f32,
    pub tint: Option<[u32; 2]>,
    pub role: Option<u8>,
    /// A native button measures and draws its symbol with its caption.
    pub caption: Option<CaptionAxis>,
}

/// The native button that draws `node` with its caption.
fn button_over(scene: &Snapshot, node: u32) -> Option<u32> {
    let is_button = |id: &u32| {
        let item = scene.item(*id);
        item.is_some_and(|i| Kind::of(i.node.kind) == Some(Kind::Button))
    };
    std::iter::successors(scene.parent(node), |&id| scene.parent(id)).find(is_button)
}

pub struct Artwork {
    pub(crate) artist: RefCell<Box<dyn Artist>>,
    /// The rows last read, and the engine's turn then.
    images: Vec<ImageNodeRow>,
    rows: Vec<VectorNodeRow>,
    turn: u64,
    pub(crate) symbols: HashMap<u32, Symbol>,
    /// The colour rows of each `svg` and its parts, with their parents, in document order.
    pub(crate) vectors: HashMap<u32, Vec<(VectorNodeRow, Option<u32>)>>,
    /// What the engine has been told of each image and generation.
    told: HashMap<(u32, u32), (String, Option<Size>)>,
}

impl Artwork {
    fn new(artist: Box<dyn Artist>) -> Self {
        Self {
            artist: RefCell::new(artist),
            images: Vec::new(),
            rows: Vec::new(),
            turn: 0,
            symbols: HashMap::new(),
            vectors: HashMap::new(),
            told: HashMap::new(),
        }
    }

    fn follow(
        &mut self,
        scene: &Snapshot,
        images: Vec<ImageNodeRow>,
        rows: Vec<VectorNodeRow>,
        side: impl Fn(u32) -> f32,
        axis: impl Fn(u32) -> CaptionAxis,
    ) {
        let symbol = |row: &ImageNodeRow| Symbol {
            side: side(row.node),
            tint: row.tint,
            role: row.tint_role,
            caption: button_over(scene, row.node).map(&axis),
        };
        self.symbols = images
            .iter()
            .filter(|row| row.kind == 2)
            .map(|row| (row.node, symbol(row)))
            .collect();
        self.images = images;
        self.vectors.clear();
        for row in &rows {
            let root = std::iter::successors(Some(row.node), |&id| scene.parent(id)).find(|&id| {
                scene
                    .item(id)
                    .is_some_and(|i| Kind::of(i.node.kind) == Some(Kind::Svg))
            });
            if let Some(root) = root {
                let part = (row.clone(), scene.parent(row.node));
                self.vectors.entry(root).or_default().push(part);
            }
        }
        for (&root, rows) in &mut self.vectors {
            rows.sort_by_key(|(row, _)| row.node != root);
        }
        self.rows = rows;
        let live = |&(node, generation): &(u32, u32), _: &mut _| {
            scene
                .item(node)
                .is_some_and(|i| i.node.generation == generation)
        };
        self.told.retain(live);
    }
}

impl<
        C: Calls,
        H: Http,
        const DATA: bool,
        const EDITS: bool,
        const ROUTES: bool,
        const SELECT: u32,
    > Host<C, H, DATA, EDITS, ROUTES, SELECT>
{
    /// Draw this app's symbols and vectors with `artist`, and tell its images what loaded.
    pub fn artwork_with(&mut self, artist: Box<dyn Artist>) -> Result<(), String> {
        self.artwork = Some(Box::new(Artwork::new(artist)));
        self.follow_artwork()?;
        self.stale = true;
        self.settle()
    }

    /// Read the applied revision's images and drawings.
    pub(super) fn follow_artwork(&mut self) -> Result<(), String> {
        if let Some(artwork) = self.artwork.as_deref_mut() {
            artwork.turn = self.engine.next_turn_index();
            let (images, rows) = self.engine.image_and_vector_rows()?;
            let side = |node| self.engine.font_size(node).unwrap_or(16.);
            let axis = |button| self.engine.caption_axis(button).unwrap_or_default();
            artwork.follow(&self.snapshot, images, rows, side, axis);
        }
        Ok(())
    }

    /// A change of a drawing's paint, a symbol's size or a button's `gap` alone can
    /// publish no revision of the scene. Read them again after a turn that published none.
    pub(super) fn repaint_artwork(&mut self) -> Result<(), String> {
        let turn = self.engine.next_turn_index();
        let Some(artwork) = self.artwork.as_deref_mut() else {
            return Ok(());
        };
        let empty = artwork.rows.is_empty() && artwork.symbols.is_empty();
        if std::mem::replace(&mut artwork.turn, turn) == turn || empty {
            return Ok(());
        }
        let (images, rows) = self.engine.image_and_vector_rows()?;
        let same = |(&id, symbol): (&u32, &Symbol)| {
            let axis = |button| self.engine.caption_axis(button);
            let axis = button_over(&self.snapshot, id).and_then(axis);
            let side = self.engine.font_size(id);
            side.is_none_or(|side| side == symbol.side)
                && axis.is_none_or(|axis| Some(axis) == symbol.caption)
        };
        if images != artwork.images || rows != artwork.rows || !artwork.symbols.iter().all(same) {
            self.follow_artwork()?;
            self.stale = true;
        }
        Ok(())
    }

    /// Give the engine each natural size it does not have, and each image's `load` or
    /// `error` once for a source. Returns whether the engine has something to run.
    pub(super) fn report_artwork(&mut self) -> Result<bool, String> {
        // A size or a result names the revision on screen.
        if self.unshown.is_some() || self.awaiting_display {
            return Ok(false);
        }
        let Some(artwork) = self.artwork.as_deref_mut() else {
            return Ok(false);
        };
        let header = self.snapshot.header;
        let mut sizes = Vec::new();
        let mut results = Vec::new();
        for row in &artwork.images {
            let Some(item) = self.snapshot.item(row.node) else {
                continue;
            };
            let generation = item.node.generation;
            let outcome = match artwork.symbols.get(&row.node) {
                Some(symbol) if symbol.caption.is_some() => None,
                Some(symbol) => Some(Ok((symbol.side, symbol.side))),
                None => artwork.artist.get_mut().outcome(&row.source),
            };
            let Some(outcome) = outcome else {
                continue;
            };
            let size = outcome.as_ref().ok().copied();
            let told = artwork.told.get(&(row.node, generation));
            let same = told.is_some_and(|(source, _)| *source == row.source);
            if same && told.is_some_and(|(_, told)| *told == size) {
                continue;
            }
            if let Some((width, height)) = size {
                sizes.push(ImageSize {
                    node: row.node,
                    generation,
                    session: header.session,
                    revision: header.revision,
                    source: row.source.clone(),
                    width,
                    height,
                });
            }
            results.push((row.clone(), generation, outcome, same));
        }
        if results.is_empty() {
            return Ok(false);
        }
        match self.engine.image_sizes(&sizes) {
            Verdict::Accepted | Verdict::Idle => (),
            // The scene moved on. The next frame asks again.
            Verdict::Dropped => return Ok(false),
            verdict => return Err(format!("could not measure images: {verdict:?}")),
        }
        for (row, generation, outcome, same) in results {
            let size = outcome.as_ref().ok().copied();
            if !same {
                let result = outcome
                    .as_ref()
                    .map(|size| *size)
                    .map_err(|reason| &**reason);
                self.engine
                    .terminal_image_result(&row, generation, result)?;
            }
            let artwork = self.artwork.as_deref_mut().unwrap();
            artwork
                .told
                .insert((row.node, generation), (row.source, size));
        }
        Ok(true)
    }
}

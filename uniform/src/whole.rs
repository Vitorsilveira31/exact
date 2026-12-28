//! One frame that shows a page and the boxes in it that have pages of their own, each in its place
//! among what the page draws (LLP 1172.023.007 D17).
use crate::{
    RasterKey,
    again::Again,
    copy::{Copier, Pull},
    lower::{Placed, base, placed_in},
    quick::QuickSet,
    render::{Chunk, Renderer, Shown},
    tiles::{Place, Port, SPARE, Tiles},
};
use exact_gpu_device::*;
use std::ops::Range;

/// What a pass draws, and the textures that it reads.
#[derive(Default)]
struct Drawn {
    commands: Vec<Command>,
    reads: Vec<u32>,
}

/// A frame while pages are added to it, in the order they are painted.
pub struct Whole {
    size: Size,
    frame: Frame,
    clear: [u8; 3],
    drawn: Drawn,
    /// The scroller that is stretched, what is drawn of it, and how much of `drawn` is under it.
    pull: Option<Pull>,
    /// What the frame before has, and the texture that has it.
    again: Option<(Again, u32)>,
    held: Drawn,
    under: usize,
    /// Whether what is drawn now is in that scroller.
    holds: bool,
}

impl Whole {
    /// A frame of a size over `background`, in the memory that `page` has for one.
    pub fn new(size: Size, background: [u8; 3], page: &mut Tiles) -> Self {
        Self {
            size,
            frame: page.renderer.memory(),
            clear: background,
            drawn: Drawn::default(),
            pull: None,
            again: None,
            held: Drawn::default(),
            under: 0,
            holds: false,
        }
    }

    /// Stretches the content of a scroller that is pulled past its end.
    pub fn stretch(&mut self, pull: Pull) {
        self.pull = Some(pull);
    }

    /// Copies what the frame before has, whose texture and view are `from` and which [`Copier::bind`] was
    /// given.
    pub fn copy(&mut self, again: Again, from: u32) {
        self.again = Some((again, from));
    }

    /// Says whether what is drawn next is a part that [`Spans::holds`].
    pub fn hold(&mut self, holds: bool) {
        self.holds = holds;
    }

    fn into(&mut self, held: bool) -> &mut Drawn {
        if !held && !self.holds {
            return &mut self.drawn;
        }
        if self.held.commands.is_empty() {
            self.under = self.drawn.commands.len();
        }
        &mut self.held
    }

    /// The frame that draws it all into `target`.
    pub fn finish(self, target: Handle<TextureView>, copier: &mut Copier) -> Frame {
        let (mut frame, mut drawn) = (self.frame, self.drawn);
        match self.pull.filter(|_| !self.held.commands.is_empty()) {
            Some(pull) => {
                let (texture, draw) = copier.stretch(&mut frame, self.size, &pull);
                if !pull.again {
                    pass(&mut frame, Handle::new(texture, 1), [0.; 4], self.held);
                }
                drawn.commands.splice(self.under..self.under, draw);
                drawn.reads.push(texture);
            }
            None => copier.rest(&mut frame),
        }
        if let Some((again, from)) = self.again {
            let around = around(again.clip, self.size);
            let commands = std::mem::take(&mut drawn.commands);
            for part in around {
                drawn.commands.push(Command::SetScissor(part));
                drawn.commands.extend_from_slice(&commands);
            }
            let [width, height] = [self.size.width, self.size.height];
            let all = rect([0, 0, width as i32, height as i32]);
            drawn.commands.push(Command::SetScissor(all));
            let copy = copier.again(&mut frame, self.size, &again, from);
            drawn.commands.extend(copy);
            drawn.reads.push(from);
        }
        let [red, green, blue] = self.clear.map(|part| f32::from(part) / 255.);
        pass(&mut frame, target, [red, green, blue, 1.], drawn);
        frame
    }
}

fn rect([left, top, right, bottom]: [i32; 4]) -> Rect {
    Rect {
        x: left as u32,
        y: top as u32,
        width: (right - left) as u32,
        height: (bottom - top) as u32,
    }
}

/// What of a frame is around a box in it: above, below, left and right.
fn around([left, top, right, bottom]: [i32; 4], size: Size) -> impl Iterator<Item = Rect> {
    let [width, height] = [size.width as i32, size.height as i32];
    let parts = [
        [0, 0, width, top],
        [0, bottom, width, height],
        [0, top, left, bottom],
        [right, top, width, bottom],
    ];
    let parts = parts
        .into_iter()
        .filter(|part| part[0] < part[2] && part[1] < part[3]);
    parts.map(rect)
}

fn pass(frame: &mut Frame, target: Handle<TextureView>, clear: [f32; 4], mut drawn: Drawn) {
    drawn.reads.sort_unstable();
    drawn.reads.dedup();
    let begin = Command::BeginRenderPass(PassDesc {
        colors: vec![ColorAttachment {
            view: target,
            resolve: None,
            load: ColorLoad::Clear(clear.map(Scalar::new)),
            store: Store::Store,
        }],
        depth: None,
        reads: drawn.reads.iter().map(|at| Handle::new(*at, 1)).collect(),
        pass: 0,
    });
    frame.commands.push(begin);
    frame.commands.append(&mut drawn.commands);
    frame.commands.push(Command::EndRenderPass);
}

/// What a page draws of a frame.
pub struct Spans {
    draws: Vec<Shown>,
    /// A box that covers the screen: how many of the page's parts it is over, and its colour.
    cover: Option<(usize, [u8; 3])>,
    /// Those of the page's parts that are in the scroller that is stretched, or between two things in
    /// it: the first, and the one after the last.
    held: Range<usize>,
}

impl Spans {
    pub fn holds(&self, part: usize) -> bool {
        self.held.contains(&part)
    }
}

impl Tiles {
    /// Where the page's parts are when it is moved by `at` and shows only in `clip`, both on the
    /// screen. `scrolled` is as for [`Self::plan`].
    pub fn places(
        &self,
        at: [i32; 2],
        clip: [i32; 4],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Vec<Place> {
        match self.apart.is_empty() {
            true => vec![],
            false => {
                let window = placed_in(&self.renderer.groups, base(at, clip), scrolled);
                self.parts(&window, clip)
            }
        }
    }

    /// Where a scroller of the page is then, if it is in it.
    pub fn port(
        &self,
        node: u32,
        at: [i32; 2],
        clip: [i32; 4],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Option<Port> {
        let group = self.scroller(node)?;
        let window = placed_in(&self.renderer.groups, base(at, clip), scrolled);
        Some(self.port_of(group, &window, clip))
    }

    /// The group of what scrolls in a node.
    fn scroller(&self, node: u32) -> Option<usize> {
        let mut groups = self.renderer.groups.iter();
        groups.position(|group| group.scrolls && group.node == node)
    }

    /// Adds to a frame what drawing the page needs, and gives the draws, which are to be added in their
    /// order with [`Self::draw`]. Also the pictures that it wants. No tile changes.
    pub fn whole(
        &mut self,
        whole: &mut Whole,
        at: [i32; 2],
        clip: [i32; 4],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> (Spans, Vec<RasterKey>) {
        let placed = placed_in(&self.renderer.groups, base(at, clip), scrolled);
        let screen = [whole.size.width as f32, whole.size.height as f32];
        let spare = SPARE * i64::from(whole.size.width) * i64::from(whole.size.height);
        let wanted = match self.renderer.has_all(spare) {
            true => vec![],
            false => {
                let near = self.renderer.near(screen, &placed);
                let near: QuickSet<RasterKey> = near.filter_map(Chunk::picture).collect();
                self.renderer.forget(&mut whole.frame, &near, spare);
                self.renderer.wanted_in(screen, &placed)
            }
        };
        self.renderer.prepare(&mut whole.frame);
        self.renderer.upload(&mut whole.frame);
        let pulled = whole.pull.and_then(|pull| self.scroller(pull.node));
        let (held, parts) = match pulled {
            Some(group) => self.held(group),
            None => (0..0, 0..0),
        };
        let covers = !whole.holds;
        let copied = whole.again.map(|(again, _)| again.clip);
        let frame = &mut whole.frame;
        let (draws, cover) = self
            .renderer
            .spans(frame, screen, &placed, &held, covers, copied);
        let spans = Spans {
            draws,
            cover,
            held: parts,
        };
        (spans, wanted)
    }

    /// The instances, and the page's parts, from the first that is in a scroller to the last.
    fn held(&self, scroller: usize) -> (Range<u32>, Range<usize>) {
        let groups = &self.renderer.groups;
        let within = |group: usize| {
            let around = |group: &usize| (*group != 0).then(|| groups[*group].within);
            std::iter::successors(Some(group), around).any(|group| group == scroller)
        };
        // Everything in the order it is drawn: its group, and its instances unless it is a part.
        let mut order = vec![];
        let mut parts = self.apart.iter().map(|part| (part.group, None));
        let mut over = 0;
        for chunk in &self.renderer.chunks {
            order.extend(parts.by_ref().take(chunk.over - over));
            over = chunk.over;
            order.push((chunk.group, Some(chunk.instances.clone())));
        }
        order.extend(parts);
        let first = order.iter().position(|(group, _)| within(*group));
        let last = order.iter().rposition(|(group, _)| within(*group));
        let (Some(first), Some(last)) = (first, last) else {
            return (0..0, 0..0);
        };
        let count = |order: &[(usize, Option<Range<u32>>)]| {
            order
                .iter()
                .filter(|(_, instances)| instances.is_none())
                .count()
        };
        let (before, held) = (count(&order[..first]), &order[first..=last]);
        let mut instances = held.iter().filter_map(|(_, instances)| instances.as_ref());
        let start = instances
            .clone()
            .next()
            .map_or(0, |instances| instances.start);
        let end = instances.next_back().map_or(0, |instances| instances.end);
        (start..end, before..before + count(held))
    }

    /// Adds the draws that are over `over` of the page's parts and under the others.
    pub fn draw(&self, whole: &mut Whole, spans: &mut Spans, over: usize) {
        if let Some((_, colour)) = spans.cover.take_if(|(at, _)| *at == over) {
            (whole.drawn, whole.held) = Default::default();
            whole.clear = colour;
        }
        for shown in spans.draws.extract_if(.., |shown| shown.over == over) {
            let into = whole.into(shown.held);
            let Drawn { commands, reads } = into;
            self.renderer.add(shown.draws, commands, reads);
        }
    }
}

impl Renderer {
    /// Everything on the screen, but for what a box that covers it hides.
    fn spans(
        &mut self,
        frame: &mut Frame,
        screen: [f32; 2],
        placed: &[Placed],
        held: &Range<u32>,
        covers: bool,
        copied: Option<[i32; 4]>,
    ) -> (Vec<Shown>, Option<(usize, [u8; 3])>) {
        let last = if held.is_empty() {
            u32::MAX
        } else {
            held.start
        };
        let cover = covers
            .then(|| self.cover(screen, placed, &(0..last)))
            .flatten();
        let cover = cover.map(|cover| (cover.end, cover.colour));
        let from = cover.map_or(0, |(end, _)| end);
        let (draws, sheets) = self.visible(screen, placed, from..u32::MAX, held, copied);
        self.place(frame, screen, placed);
        self.draw_sheets(frame, screen, sheets);
        let over = |end: u32| {
            let at = self
                .chunks
                .partition_point(|chunk| chunk.instances.end < end);
            self.chunks[at].over
        };
        (draws, cover.map(|(end, colour)| (over(end), colour)))
    }
}

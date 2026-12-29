//! Tells the app when a motion that `motion("id", then=action)` awaits has ended (LLP 1172.012
//! E13).
use super::*;

/// Something that a box plays and that ends by itself.
#[derive(Clone, PartialEq)]
pub(super) enum Track {
    Value(Slot, Value),
    List(TransformList),
    Animation(String),
}

/// What `moved` plays now, without paused, endless and dragged animations.
pub(super) fn tracks(engine: &Engine, key: u64, moved: Option<&Moved>) -> Vec<Track> {
    let Some(moved) = moved else {
        return Vec::new();
    };
    let values = SLOTS
        .into_iter()
        .filter(|&slot| engine.is_active(key, slot))
        .filter_map(|slot| Some(Track::Value(slot, engine.target(key, slot)?)));
    let list = moved.list.as_ref().and_then(|track| track.underway());
    let animations = plays(engine, key).map(|(name, _)| Track::Animation(name.to_owned()));
    let list = list.cloned().map(Track::List);
    values.chain(list).chain(animations).collect()
}

/// The names of the animations that a box still plays, each with its end.
fn plays(engine: &Engine, key: u64) -> impl Iterator<Item = (&str, f64)> {
    let now = engine.sample_time();
    let plays = engine.animation_plays(key).iter();
    let ends = plays
        .filter(|play| play.hold.is_none())
        .map(move |play| (play.animation.name.as_str(), play.end_at(now)));
    ends.filter(move |(_, end)| end.is_finite() && *end > now)
}

/// What one frame started on one box.
struct Started {
    key: u64,
    /// The revision of that frame, once all of it is in.
    revision: Option<u64>,
    /// The actions that wait. The worker names them once the frame is on the screen, and one
    /// that no action awaits goes with the next frame.
    tickets: Vec<u32>,
    left: Vec<Track>,
    /// A later change took one of the tracks over, or removed the box.
    cut: bool,
}

pub(super) struct Ends {
    input: Sender<Action>,
    /// The revision of the last frame.
    revision: u64,
    started: Vec<Started>,
}

impl Ends {
    pub fn new(input: Sender<Action>) -> Self {
        Self {
            input,
            revision: 0,
            started: Vec::new(),
        }
    }

    /// A change of the box ended or started tracks.
    pub fn change(&mut self, key: u64, before: Vec<Track>, after: Vec<Track>) {
        for started in self.started.iter_mut().filter(|s| s.key == key) {
            started.cut |= started.left.iter().any(|track| !after.contains(track));
        }
        let mut left = after;
        for track in before {
            if let Some(at) = left.iter().position(|t| *t == track) {
                left.remove(at);
            }
        }
        if !left.is_empty() {
            self.started.push(Started {
                key,
                revision: None,
                tickets: Vec::new(),
                left,
                cut: false,
            });
        }
    }

    /// The box is gone.
    pub fn cut(&mut self, key: u64) {
        let gone = self.started.iter_mut().filter(|s| s.key == key);
        gone.for_each(|started| started.cut = true);
    }

    /// Every change of the frame is in.
    pub fn commit(&mut self, revision: u64) {
        self.revision = revision;
        self.started.retain_mut(|s| {
            let new = s.revision.is_none();
            s.revision.get_or_insert(revision);
            new || !s.tickets.is_empty()
        });
    }

    /// Wait for what the last frame started on these elements.
    pub fn follow(&mut self, motions: Vec<(u32, u32)>) {
        let last = Some(self.revision);
        for (ticket, node) in motions {
            let mut started = self.started.iter_mut();
            match started.find(|s| s.key as u32 == node && s.revision == last) {
                Some(started) => started.tickets.push(ticket),
                None => self.answer(ticket, true),
            }
        }
    }

    fn answer(&self, ticket: u32, finished: bool) {
        let _ = self.input.send(Action::Moved(worker::Ended {
            ticket,
            finished,
            revision: self.revision,
        }));
    }

    /// Answer for each motion that is over.
    pub fn report(&mut self, engine: &Engine, boxes: &HashMap<u64, Moved>) {
        let mut started = std::mem::take(&mut self.started);
        started.retain_mut(|s| {
            if !s.cut && !s.left.is_empty() {
                let playing = tracks(engine, s.key, boxes.get(&s.key));
                s.left.retain(|track| playing.contains(track));
            }
            let over = s.cut || s.left.is_empty();
            if !over || s.tickets.is_empty() {
                // The worker can still name an action for a short motion that is over.
                return true;
            }
            for ticket in s.tickets.drain(..) {
                self.answer(ticket, !s.cut);
            }
            false
        });
        self.started = started;
    }

    pub fn waits(&self) -> bool {
        self.started.iter().any(|s| !s.left.is_empty())
    }

    /// When an animation ends. It can end after its last visible change.
    pub fn next(&self, engine: &Engine) -> Option<f64> {
        let waits = self.started.iter().filter(|s| !s.left.is_empty());
        let ends = waits.flat_map(|s| plays(engine, s.key)).map(|(_, end)| end);
        ends.reduce(f64::min)
    }
}

//! The batched walk of one step on several threads (LLP 1188 D3).
//!
//! The first worker, the caller, gives out a wide batch at a time in pieces that any
//! worker claims, and goes on once each is done. No two rows of a batch write one
//! body, and none writes a static or kinematic one, so within a batch no worker reads
//! what another writes: every body is read and written in the order one thread does
//! it, and the bits do not depend on the workers. The caller claims pieces too, so it
//! waits only for one a worker has begun, never for a worker that is not running.
use super::lanes::{Pack, PackAux};
use super::*;
use std::ops::Range;
use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering::*};
use std::sync::{Mutex, RwLock};

/// The fewest packs worth another worker's claim.
const GRAIN: usize = 4;
/// Pieces a wide batch is cut into for each worker, so that one that is late to a
/// batch leaves little of it to the rest.
const PIECES: usize = 2;
/// Turns a worker waits awake before it offers its processor to another thread.
const SPINS: u32 = 2_000;

/// A wait for another worker, awake at first.
#[derive(Default)]
struct Wait(u32);
impl Wait {
    #[inline]
    fn turn(&mut self) {
        self.0 += 1;
        if self.0 < SPINS {
            core::hint::spin_loop();
        } else {
            std::thread::yield_now();
        }
    }
}

/// Held by each worker, so that one that panics leaves no other waiting.
pub(super) struct Present<'a>(pub &'a AtomicBool);
impl Drop for Present<'_> {
    fn drop(&mut self) {
        if std::thread::panicking() {
            self.0.store(true, Relaxed);
        }
    }
}

/// Packs that one worker takes at a time.
pub(super) struct Piece<'a> {
    first: usize,
    packs: &'a mut [Pack],
    aux: &'a mut [PackAux],
}
pub(super) struct Slot<'a> {
    /// The worker that looks here first, whose cache may hold the packs.
    home: usize,
    /// The last job for which a worker claimed the piece.
    claimed: AtomicU32,
    piece: Mutex<Piece<'a>>,
}
/// A wide batch in pieces, or a run of narrow batches in one.
pub(super) struct Stretch {
    slots: Range<usize>,
    wide: bool,
    /// Where each batch ends in the stretch's packs, and its number.
    ends: Vec<(usize, usize)>,
}

/// Cuts the packs, in batch order, into stretches and their pieces.
pub(super) fn cut<'a>(
    batches: &[Range<usize>],
    groups: &[Group],
    mut packs: &'a mut [Pack],
    mut aux: &'a mut [PackAux],
    workers: usize,
) -> (Vec<Stretch>, Vec<Slot<'a>>) {
    let count = |k: usize| {
        let held = groups[batches[k].clone()].iter();
        held.filter(|g| g.lanes).count()
    };
    let (mut stretches, mut slots) = (vec![], vec![]);
    let (mut first, mut at) = (0, 0);
    while at < batches.len() {
        let mut n = count(at);
        let mut end = at + 1;
        let mut ends = vec![(n, at)];
        let wide = n >= 2 * GRAIN;
        while !wide && end < batches.len() && count(end) < 2 * GRAIN {
            n += count(end);
            ends.push((n, end));
            end += 1;
        }
        let pieces = match wide {
            true => (n / GRAIN).min(PIECES * workers),
            false => 1,
        };
        let from = slots.len();
        for i in 0..pieces {
            let len = n * (i + 1) / pieces - n * i / pieces;
            let (p, rest) = std::mem::take(&mut packs).split_at_mut(len);
            packs = rest;
            let (x, rest) = std::mem::take(&mut aux).split_at_mut(len);
            aux = rest;
            slots.push(Slot {
                home: i * workers / pieces,
                claimed: AtomicU32::new(0),
                piece: Mutex::new(Piece {
                    first,
                    packs: p,
                    aux: x,
                }),
            });
            first += len;
        }
        stretches.push(Stretch {
            slots: from..slots.len(),
            wide,
            ends,
        });
        at = end;
    }
    (stretches, slots)
}

/// What the workers do to each pack.
#[derive(Clone, Copy, PartialEq)]
#[repr(u32)]
pub(super) enum Phase {
    Done,
    Prepare,
    Capture,
    Warm,
    Velocity,
    Refresh,
    Relax,
    Bounce,
}
const PHASES: [Phase; 8] = [
    Phase::Done,
    Phase::Prepare,
    Phase::Capture,
    Phase::Warm,
    Phase::Velocity,
    Phase::Refresh,
    Phase::Relax,
    Phase::Bounce,
];

/// A wrong rule the tests seed: pieces, the second worker's, whose gaps stay as they
/// were before the drift, or a patch that is lost.
#[cfg(test)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub(crate) enum Fault {
    StaleGaps,
    LostPatch,
    /// Whoever claims such a piece panics.
    Panic,
}
#[cfg(test)]
thread_local! {
    pub(crate) static FAULT: std::cell::Cell<Option<Fault>> = const { std::cell::Cell::new(None) };
    /// The phases this thread has led, a bit each.
    pub(crate) static LED: std::cell::Cell<u32> = const { std::cell::Cell::new(0) };
}

/// What every worker reads.
pub(super) struct Shared<'a> {
    pub slots: Vec<Slot<'a>>,
    pub stretches: Vec<Stretch>,
    /// The job given out: its number, its phase and its stretch, or `ALL` of them.
    pub job: AtomicU64,
    /// The pieces of the job that are done.
    pub done: AtomicU32,
    /// A worker panicked, so a piece may never be done.
    pub broken: AtomicBool,
    pub visits: AtomicU64,
    pub bounces: AtomicU32,
    pub vels: &'a [BodyVel],
    pub poses: RwLock<&'a mut Vec<BodyPose>>,
    pub speed_l1: RwLock<&'a mut Vec<(f32, f32)>>,
    pub rows: RwLock<&'a mut Vec<Row>>,
    pub bodies: RwLock<&'a mut Vec<Body>>,
    /// The bodies as a bounce reads them.
    pub still: RwLock<Vec<Body>>,
    pub lanes: &'a [Group],
    pub c: PhysicsConfig,
    pub h: f32,
    #[cfg(test)]
    pub fault: Option<Fault>,
}
/// Every stretch, for a phase whose packs need no order.
const ALL: usize = (1 << 24) - 1;

impl Shared<'_> {
    /// Runs `phase` over the packs `range` of a piece.
    fn packs(&self, phase: Phase, piece: &mut Piece, range: Range<usize>) {
        let (c, h, vels) = (&self.c, self.h, self.vels);
        let first = piece.first + range.start;
        let packs = piece.packs[range.clone()].iter_mut();
        let each = packs.zip(&mut piece.aux[range]);
        match phase {
            Phase::Done => {}
            Phase::Prepare => {
                let (rows, b) = (self.rows.read().unwrap(), self.bodies.read().unwrap());
                let mut pts = [RowPoints::default(); lanes::L];
                for (i, (p, x)) in each.enumerate() {
                    let g = &self.lanes[first + i];
                    for (k, &i) in g.rows().iter().enumerate() {
                        rows[i].prepare(&mut pts[k]);
                    }
                    if !p.prepare_four(x, &rows, g.rows(), &pts, &b, c.slop) {
                        for (k, &i) in g.rows().iter().enumerate() {
                            rows[i].clone().refresh(&mut pts[k], &b, c.slop);
                        }
                        p.fill(x, &rows, g.rows(), &pts[..g.len as usize], &b);
                    }
                }
            }
            Phase::Capture => {
                let speed = self.speed_l1.read().unwrap();
                let mut any = false;
                for (p, x) in each {
                    any |= p.capture(x, vels, &speed, h, c.restitution_threshold);
                }
                self.bounces.fetch_or(u32::from(any), Relaxed);
            }
            Phase::Refresh => {
                let poses = self.poses.read().unwrap();
                each.for_each(|(p, x)| p.refresh(x, &poses));
            }
            Phase::Warm => each.for_each(|(p, _)| p.warm(vels)),
            Phase::Velocity | Phase::Relax => {
                let relax = phase == Phase::Relax;
                let visits = each.map(|(p, _)| lanes::solve(p, vels, c, h, relax)).sum();
                self.visits.fetch_add(visits, Relaxed);
            }
            Phase::Bounce => {
                let still = self.still.read().unwrap();
                for (p, x) in each.filter(|(_, x)| x.may_bounce) {
                    p.bounce(x, vels, &still, *c);
                }
            }
        }
    }

    /// Claims and does pieces of `job` until none is left, its own first. A piece of
    /// an earlier job was claimed before that job ended, so a worker that comes to a
    /// job late takes nothing.
    fn help(&self, worker: usize, job: u64) {
        let (number, phase, slots) = self.read(job);
        for own in [true, false] {
            for slot in &self.slots[slots.clone()] {
                if own && slot.home != worker
                    || slot.claimed.load(Relaxed) >= number
                    || slot.claimed.fetch_max(number, Relaxed) >= number
                {
                    continue;
                }
                #[cfg(test)]
                let phase = match self.fault {
                    Some(fault) if phase == Phase::Refresh && slot.home == 1 => {
                        assert!(fault != Fault::Panic, "the panic this test seeds");
                        if fault == Fault::StaleGaps {
                            Phase::Done
                        } else {
                            phase
                        }
                    }
                    _ => phase,
                };
                let mut piece = slot.piece.lock().unwrap();
                let all = 0..piece.packs.len();
                self.packs(phase, &mut piece, all);
                drop(piece);
                self.done.fetch_add(1, Release);
            }
        }
    }

    fn read(&self, job: u64) -> (u32, Phase, Range<usize>) {
        let slots = match job as usize & ALL {
            ALL => 0..self.slots.len(),
            at => self.stretches[at].slots.clone(),
        };
        ((job >> 32) as u32, PHASES[(job >> 24 & 7) as usize], slots)
    }

    /// Gives a job out to the workers that wait for one.
    fn give(&self, phase: Phase, stretch: usize) -> u64 {
        #[cfg(test)]
        LED.set(LED.get() | 1 << phase as u32);
        let number = (self.job.load(Relaxed) >> 32) + 1;
        let job = number << 32 | (phase as u64) << 24 | stretch as u64;
        self.done.store(0, Relaxed);
        self.job.store(job, Release);
        job
    }

    /// Does what is left of `job` and waits for the pieces others have begun.
    fn finish(&self, job: u64) {
        self.help(0, job);
        let pieces = self.read(job).2.len() as u32;
        let mut wait = Wait::default();
        while self.done.load(Acquire) != pieces {
            assert!(!self.broken.load(Relaxed), "a physics worker panicked");
            wait.turn();
        }
    }

    /// Runs `phase` over every pack, in any order, then `alone` over each batch's
    /// rows that no pack holds.
    fn every(&self, phase: Phase, alone: impl FnMut(usize)) {
        self.finish(self.give(phase, ALL));
        let ends = self.stretches.iter().flat_map(|s| &s.ends);
        ends.map(|e| e.1).for_each(alone);
    }

    /// Runs `phase` batch by batch, with `alone` for its rows that no pack holds.
    fn ordered(&self, phase: Phase, mut alone: impl FnMut(usize)) {
        for (at, stretch) in self.stretches.iter().enumerate() {
            if stretch.wide {
                let job = self.give(phase, at);
                alone(stretch.ends[0].1);
                self.finish(job);
                continue;
            }
            let mut piece = self.slots[stretch.slots.start].piece.lock().unwrap();
            let mut from = 0;
            for &(to, batch) in &stretch.ends {
                self.packs(phase, &mut piece, from..to);
                alone(batch);
                from = to;
            }
        }
    }

    /// A worker other than the first: helps with each job it sees.
    fn follow(&self, worker: usize) {
        let _present = Present(&self.broken);
        let (mut last, mut wait) = (0, Wait::default());
        while !self.broken.load(Relaxed) {
            let job = self.job.load(Acquire);
            if job == last {
                wait.turn();
                continue;
            }
            if self.read(job).1 == Phase::Done {
                return;
            }
            self.help(worker, job);
            (last, wait) = (job, Wait::default());
        }
    }
}

/// Sends the other workers home when the first leaves, by a return or an error.
struct Leave<'a, 'b>(&'a Shared<'b>);
impl Drop for Leave<'_, '_> {
    fn drop(&mut self) {
        self.0.give(Phase::Done, ALL);
    }
}

/// A batch's rows that no pack holds.
fn alone(groups: &[Group], batch: Range<usize>) -> impl Iterator<Item = &Group> {
    groups[batch].iter().filter(|g| !g.lanes)
}

type Packs<'a> = (&'a mut [Pack], &'a mut [PackAux], &'a mut [RowPoints]);
type Tables<'a> = (
    &'a mut Vec<Row>,
    &'a mut Vec<Body>,
    &'a [BodyVel],
    &'a mut Vec<BodyPose>,
    &'a mut Vec<(f32, f32)>,
);

/// Every substep of the batched walk, by `workers` threads: this one and others that
/// live for the call.
pub(super) fn walk(
    (batches, groups, workers): (&Batches, &[Group], usize),
    (packs, aux, points): Packs,
    (rows, bodies, vels, poses, speed): Tables,
    (c, h, g): (PhysicsConfig, f32, V),
    visits: &mut u64,
    mut drift: impl FnMut(&mut [Body], u32) -> Result<(), StepError>,
) -> Result<(), StepError> {
    let mut at = 0;
    let ranges: Vec<_> = (0..batches.len())
        .map(|k| {
            let (first, mut left) = (at, batches.batch(k).len());
            while left > 0 {
                left -= groups[at].rows().len();
                at += 1;
            }
            first..at
        })
        .collect();
    let lanes: Vec<Group> = groups.iter().filter(|g| g.lanes).copied().collect();
    let (stretches, slots) = cut(&ranges, groups, packs, aux, workers);
    let shared = Shared {
        slots,
        stretches,
        job: AtomicU64::new(0),
        done: AtomicU32::new(0),
        broken: AtomicBool::new(false),
        visits: AtomicU64::new(0),
        bounces: AtomicU32::new(0),
        vels,
        poses: RwLock::new(poses),
        speed_l1: RwLock::new(speed),
        rows: RwLock::new(rows),
        bodies: RwLock::new(bodies),
        still: RwLock::new(vec![]),
        lanes: &lanes,
        c,
        h,
        #[cfg(test)]
        fault: FAULT.get(),
    };
    let threshold = c.restitution_threshold;
    let done = std::thread::scope(|s| {
        for worker in 1..workers {
            let shared = &shared;
            s.spawn(move || shared.follow(worker));
        }
        let _present = Present(&shared.broken);
        let _leave = Leave(&shared);
        shared.every(Phase::Prepare, |k| {
            let (mut rows, b) = (shared.rows.write().unwrap(), shared.bodies.read().unwrap());
            for g in alone(groups, ranges[k].clone()) {
                let (r, rp) = (&mut rows[g.rows[0]], &mut points[g.pack as usize]);
                r.prepare(rp);
                r.refresh(rp, &b, c.slop);
            }
        });
        let (mut episodes, mut any_bounce) = (false, false);
        for sub in 0..c.substeps {
            let mut rows = shared.rows.write().unwrap();
            let mut b = shared.bodies.write().unwrap();
            {
                let mut speed = shared.speed_l1.write().unwrap();
                for (i, body) in b.iter_mut().enumerate() {
                    Vel {
                        v: body.v,
                        spin: body.spin,
                    } = vels[i].get();
                    body.accelerate(g, h);
                    let va = body.v.x.abs() + body.v.y.abs() + body.v.z.abs();
                    vels[i].set(Vel {
                        v: body.v,
                        spin: body.spin,
                    });
                    let wa = body.spin.x.abs() + body.spin.y.abs() + body.spin.z.abs();
                    speed[i] = (va, wa);
                    episodes |= 4. * (va + body.spin.length() * body.radius) >= threshold;
                }
            }
            if episodes {
                shared.bounces.store(0, Relaxed);
                any_bounce = false;
                shared.every(Phase::Capture, |k| {
                    for g in alone(groups, ranges[k].clone()) {
                        let (r, rp) = (&mut rows[g.rows[0]], &mut points[g.pack as usize]);
                        load_ends(r.ids, vels, &mut b);
                        r.capture(rp, &b, h, threshold);
                        any_bounce |= rp.points[..r.count].iter().any(|p| p.approach < -threshold);
                    }
                });
                any_bounce |= shared.bounces.load(Relaxed) != 0;
            }
            shared.ordered(Phase::Warm, |k| {
                for g in alone(groups, ranges[k].clone()) {
                    let r = &mut rows[g.rows[0]];
                    load_ends(r.ids, vels, &mut b);
                    r.warm(&points[g.pack as usize], &mut b);
                    store_ends(r.ids, vels, &b);
                }
            });
            let mut solve = |phase, rows: &mut [Row], b: &mut [Body], points: &mut [RowPoints]| {
                shared.ordered(phase, |k| {
                    for g in alone(groups, ranges[k].clone()) {
                        let r = &mut rows[g.rows[0]];
                        load_ends(r.ids, vels, b);
                        let rp = &mut points[g.pack as usize];
                        *visits += r.solve_inner(rp, b, c, h, phase == Phase::Relax);
                        store_ends(r.ids, vels, b);
                    }
                });
            };
            for _ in 0..c.velocity_iterations {
                solve(Phase::Velocity, &mut rows, &mut b, points);
            }
            pull(&mut b, vels);
            drift(&mut b, sub)?;
            push_vels(&b, vels);
            for (body, pose) in b.iter().zip(shared.poses.write().unwrap().iter_mut()) {
                pose.p = body.p;
                pose.rot = body.rot;
            }
            shared.every(Phase::Refresh, |k| {
                for g in alone(groups, ranges[k].clone()) {
                    rows[g.rows[0]].relax_refresh(&mut points[g.pack as usize], &b);
                }
            });
            let mut solve = |phase, rows: &mut [Row], b: &mut [Body], points: &mut [RowPoints]| {
                shared.ordered(phase, |k| {
                    for g in alone(groups, ranges[k].clone()) {
                        let r = &mut rows[g.rows[0]];
                        load_ends(r.ids, vels, b);
                        let rp = &mut points[g.pack as usize];
                        *visits += r.solve_inner(rp, b, c, h, phase == Phase::Relax);
                        store_ends(r.ids, vels, b);
                    }
                });
            };
            for _ in 0..c.relaxation_iterations {
                solve(Phase::Relax, &mut rows, &mut b, points);
            }
            if episodes && any_bounce {
                shared.still.write().unwrap().clone_from(&b);
                shared.ordered(Phase::Bounce, |k| {
                    for g in alone(groups, ranges[k].clone()) {
                        let r = &mut rows[g.rows[0]];
                        load_ends(r.ids, vels, &mut b);
                        r.bounce(&mut points[g.pack as usize], &mut b, c);
                        store_ends(r.ids, vels, &b);
                    }
                });
            }
        }
        Ok(())
    });
    *visits += shared.visits.load(Relaxed);
    done
}

// The lanes check solves every step on one thread.
#[cfg(all(test, not(physics_lanes_check)))]
#[path = "../../tests/unit/team.rs"]
mod team_tests;

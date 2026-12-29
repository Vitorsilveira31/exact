//! The timers of an actor. The host asks when the next one is due and gives each its own turn.
use super::{sockets::Sockets, ActorInstance, IbexActorRuntime, Input};
use crate::turn_host::ActorCalls;
use ibex_value::Value;
use ibex_vm::{HostRoot, Vm};
use std::{
    cell::{OnceCell, RefCell},
    collections::BTreeMap,
    rc::Rc,
    time::Instant,
};

/// The timers that can wait in one actor.
const LIMIT: usize = 256;

/// HTML gives a repeated timer, and one that a timer sets, at least this delay.
/// https://html.spec.whatwg.org/multipage/timers-and-user-prompts.html#timers
const REPEATED_MS: f64 = 4.;

struct Timer {
    due_ms: f64,
    every_ms: Option<f64>,
}

pub(super) struct Timers {
    since: Instant,
    /// The time of a host that moves the clock itself.
    driven_ms: Option<f64>,
    waiting: BTreeMap<u64, Timer>,
    last: u64,
    /// Whether the turn that runs is a timer's.
    running: bool,
}

impl Default for Timers {
    fn default() -> Self {
        Self {
            since: Instant::now(),
            driven_ms: None,
            waiting: BTreeMap::new(),
            last: 0,
            running: false,
        }
    }
}

impl Timers {
    fn now_ms(&self) -> f64 {
        self.driven_ms
            .unwrap_or_else(|| self.since.elapsed().as_secs_f64() * 1000.)
    }

    fn set(&mut self, delay_ms: f64, repeats: bool) -> Result<u64, String> {
        if self.waiting.len() == LIMIT {
            return Err(format!(
                "dataActor has {LIMIT} timers waiting. Clear one before setting another"
            ));
        }
        Ok(self.add(delay_ms, repeats))
    }

    fn add(&mut self, delay_ms: f64, repeats: bool) -> u64 {
        let least = if repeats || self.running {
            REPEATED_MS
        } else {
            0.
        };
        let delay = delay_ms.max(least);
        self.last += 1;
        let timer = Timer {
            due_ms: self.now_ms() + delay,
            every_ms: repeats.then_some(delay),
        };
        self.waiting.insert(self.last, timer);
        self.last
    }

    fn next(&self) -> Option<(f64, u64)> {
        let due = self.waiting.iter().map(|(&id, timer)| (timer.due_ms, id));
        due.min_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)))
    }

    /// The first timer that is due. A repeated one starts again from now, so those missed while
    /// the app was suspended run once.
    fn take_due(&mut self) -> Option<u64> {
        let now = self.now_ms();
        let (_, id) = self.next().filter(|(due, _)| *due <= now)?;
        let timer = self.waiting.get_mut(&id).expect("a waiting timer");
        match timer.every_ms {
            Some(every) => timer.due_ms = now + every,
            None => drop(self.waiting.remove(&id)),
        }
        Some(id)
    }

    pub(super) fn waiting(&self) -> bool {
        !self.waiting.is_empty()
    }

    pub(super) fn clear(&mut self) {
        self.waiting.clear();
    }
}

/// What the names that `exact-actor.mjs` defines ask of their actor.
pub(super) struct Calls {
    timers: Rc<RefCell<Timers>>,
    sockets: Rc<RefCell<Sockets>>,
    /// The guest function that runs a timer by its number, or takes an event of a socket.
    pub(super) run: Rc<OnceCell<HostRoot>>,
}

impl Calls {
    pub(super) fn new(timers: Rc<RefCell<Timers>>, sockets: Rc<RefCell<Sockets>>) -> Self {
        Self {
            timers,
            sockets,
            run: Rc::default(),
        }
    }
}

impl ActorCalls for Calls {
    fn call(&mut self, vm: &mut Vm, name: &str, args: &[Value]) -> Result<Value, Value> {
        let number = |at: usize| args.get(at).and_then(|v| v.as_f64()).unwrap_or(0.);
        if matches!(name, "@actor.set" | "@actor.open") {
            let run = args.get(2).copied().unwrap_or(Value::UNDEFINED);
            self.run.get_or_init(|| vm.pin_host_root(run, 0));
        }
        let mut timers = self.timers.borrow_mut();
        match name {
            "@actor.set" => {
                let id = timers
                    .set(number(0), args.get(1) == Some(&Value::TRUE))
                    .map_err(|why| vm.make_range_error(&why))?;
                Ok(Value::from_f64(id as f64))
            }
            // The turn of a socket without a grant, which fails also when no timer is left.
            "@actor.fail" => Ok(Value::from_f64(timers.add(0., false) as f64)),
            "@actor.clear" => {
                timers.waiting.remove(&(number(0) as u64));
                Ok(Value::NULL)
            }
            _ => self.sockets.borrow_mut().call(vm, name, args),
        }
    }
}

impl IbexActorRuntime {
    /// Take the time from the host, which then says when it moves.
    pub fn drive_timers(&mut self, now_ms: f64) {
        self.timers.borrow_mut().driven_ms = Some(now_ms);
    }

    /// The milliseconds until the next timer is due.
    pub fn next_timer_ms(&self) -> Option<f64> {
        let timers = self.timers.borrow();
        let (due, _) = timers.next()?;
        Some((due - timers.now_ms()).max(0.))
    }

    /// Run the first timer that is due, as one turn. Returns the instance it ran in.
    pub fn run_timer(&mut self) -> Option<ActorInstance> {
        let id = self.timers.borrow_mut().take_due()?;
        let instance = self.instance();
        self.timers.borrow_mut().running = true;
        self.run_local(Input::Timer(id));
        self.timers.borrow_mut().running = false;
        Some(instance)
    }
}

//! A root task's timer row: its schedule and, for a gated task, its gate
//! and key as plan code (LLP 1092 D9), compiled the way a slot's
//! initializer is and evaluated by the runner at each commit.

use crate::{err_one, LowerError, Lowerer};
use contract_syntax::{Expr, Sequence, Task, TaskKind};
use contract_types::Scope;
use exact_plan::{SequencesRow, Value};

/// Private mount slot that identifies a screen task in a saved plan.
pub const VISIT_TIMER_SLOT: &str = "#timer";

/// Apply the same interval rule to literals and to delays resolved at build time.
pub fn timer_interval(t: &Task, ms: f64) -> Result<u32, Vec<LowerError>> {
    if ms.is_finite() && ms.fract() == 0.0 && ms >= 1.0 && ms <= u32::MAX as f64 {
        return Ok(ms as u32);
    }
    let word = if t.kind == TaskKind::Every {
        "every"
    } else {
        "after"
    };
    let hint = match t.kind {
        TaskKind::After if ms < 1.0 => ": write `after(1, …)`, the soonest, which runs a commit after the one that armed it, as the web's `setTimeout(f, 0)` runs after the current task",
        TaskKind::Every if ms < 1.0 => ": a tick each display frame is `every(frame, …)`",
        _ if ms > u32::MAX as f64 => ". Use at most 4,294,967,295 ms",
        _ => "",
    };
    Err(err_one(
        "lower-timer-interval",
        format!("`{word}` needs a whole number of milliseconds, at least 1; given {ms}{hint}"),
        t.timer.2,
    ))
}

impl Lowerer<'_> {
    /// Root tasks in declaration order, followed by one row per child use.
    pub(crate) fn timers(&mut self, scope: &Scope) -> Result<(), Vec<LowerError>> {
        for t in &self.root.tasks {
            self.task(t, scope)?;
        }
        Ok(())
    }

    /// Keep the screen's elements and slots in the visit arm. A private component
    /// frame gives the timers a mount address and inherits that arm's scope.
    pub(crate) fn visit_timers(
        &mut self,
        ex: &contract_syntax::Expanded,
    ) -> Result<(), Vec<LowerError>> {
        use exact_plan::{ComponentUsesRow, RegionKind};
        for (owner, instance, tasks) in &ex.visit_tasks {
            let contract_syntax::Owner::Arm { tag, arm } = *owner else {
                unreachable!()
            };
            let (visit, mut scope) = self.arm_scopes[&(tag, arm)].clone();
            scope.push_none();
            let call = &ex.instances[*instance as usize];
            let unit = self.b.constant(&Value::Unit);
            let body = self
                .b
                .region(RegionKind::When, None, None, 0, unit, unit, 2)
                .1[0];
            let def = self
                .b
                .component_def(&call.component, body, Default::default());
            // Action pruning shifts even an empty range past removed screen actions.
            let actions = exact_plan::ActionsRange {
                start: self.b.plan().actions.len() as u32,
                len: 0,
            };
            // Only a frame with local state survives rendering. Give the timer
            // a mount of its own without moving any authored state out of the visit.
            let ty = self.b.primitive(exact_plan::TypeKind::Unit);
            let mount = self.b.slot(VISIT_TIMER_SLOT, ty, unit);
            self.b.set_slot_owner(mount, body);
            self.b.component_def_frame(
                def,
                exact_plan::SlotsRange {
                    start: mount.0,
                    len: 1,
                },
                actions,
            );
            let site = self.b.component_use(
                ComponentUsesRow {
                    def,
                    parent: None,
                    arm: Some(visit),
                    order: 0,
                    args: Default::default(),
                },
                &[],
            );
            if let Some(sites) = &mut self.sites {
                sites.region(0, call.call, Some(*instance));
                if sites.capture_uses {
                    sites.component_uses.push((call.call, site));
                }
            }
            self.sharing.arm = Some(visit);
            self.sharing.instance = *instance;
            self.def_timers(def, &ex.framed_tasks[tasks.clone()], &scope)?;
            self.sharing.arm = None;
        }
        Ok(())
    }

    /// A framed def's own tasks, under its name tables: one row each, run once per
    /// mounted instance in its frame (`component_def_timers`).
    pub(crate) fn def_timers(
        &mut self,
        def: exact_plan::ComponentDefsId,
        tasks: &[Task],
        scope: &Scope,
    ) -> Result<(), Vec<LowerError>> {
        let start = self.b.plan().timers.len() as u32;
        for t in tasks {
            self.task(t, scope)?;
        }
        let len = self.b.plan().timers.len() as u32 - start;
        self.b
            .component_def_timers(def, exact_plan::TimersRange { start, len });
        Ok(())
    }

    /// One task's timer row, its action named in the current name tables.
    fn task(&mut self, t: &Task, scope: &Scope) -> Result<(), Vec<LowerError>> {
        {
            let action = self.actions[self.action_names[t.timer.1.as_str()]];
            let mut computed = false;
            let id = if t.kind == TaskKind::Change {
                if t.key.is_none() || !t.options.is_empty() {
                    return Err(err_one(
                        "lower-change-task",
                        "`change(action)` requires `task NAME [when COND] key=EXPR` and takes no scheduling options",
                        t.span,
                    ));
                }
                self.b.change_task(action)
            } else if t.kind == TaskKind::Frame {
                self.b.frame_timer(action)
            } else if let Expr::Number(ms, _) = &t.timer.0 {
                let ms = timer_interval(t, *ms)?;
                self.b.timer(ms, action, t.kind == TaskKind::After)
            } else {
                let delay = self.expr_code(&t.timer.0, scope, 0).map_err(|e| vec![e])?;
                self.cx.delays.push(t.clone());
                computed = true;
                self.b
                    .computed_timer(delay, action, t.kind == TaskKind::After)
            };
            let mut wait = 0;
            let mut maximum = 0;
            let mut tolerance = 0;
            let mut seen = std::collections::HashSet::new();
            for (name, value, span) in &t.options {
                let invalid = || {
                    err_one("lower-timer-wait", "Use one `wait=frame|update|scrollend|idle` with optional `max=1..4294967295` for scrollend or idle, or `tolerance=0..4294967295`. Values must be literal whole milliseconds; specify each option once", *span)
                };
                if !seen.insert(name) {
                    return Err(invalid());
                }
                match (name.as_str(), value) {
                    ("wait", Expr::Ident(word, _)) => {
                        wait = match word.as_str() {
                            "frame" => 1,
                            "update" => 2,
                            "scrollend" => 3,
                            "idle" => 4,
                            _ => return Err(invalid()),
                        };
                    }
                    ("max", Expr::Number(ms, _))
                        if ms.is_finite()
                            && ms.fract() == 0.0
                            && *ms >= 1.0
                            && *ms <= u32::MAX as f64 =>
                    {
                        maximum = *ms as u32
                    }
                    ("tolerance", Expr::Number(ms, _))
                        if ms.is_finite()
                            && ms.fract() == 0.0
                            && *ms >= 0.0
                            && *ms <= u32::MAX as f64 =>
                    {
                        tolerance = *ms as u32
                    }
                    _ => return Err(invalid()),
                }
            }
            if (tolerance != 0 && (wait != 0 || t.kind == TaskKind::Frame))
                || (wait != 0 && t.kind == TaskKind::Frame)
                || (maximum != 0 && wait < 3)
            {
                return Err(err_one(
                    "lower-timer-wait",
                    "Use `wait=` on a millisecond timer and `max=` only with scrollend or idle. Positive `tolerance=` is an alternative to `wait=`, and cannot be used on a frame task",
                    t.timer.2,
                ));
            }
            self.b.set_timer_wait(id, wait, maximum);
            self.b.set_timer_tolerance(id, tolerance);
            self.b.set_timer_name(id, &t.name);
            let code = |l: &mut Self, e: &Option<Expr>| {
                e.as_ref()
                    .map(|e| l.expr_code(e, scope, 0))
                    .transpose()
                    .map_err(|e| vec![e])
            };
            let gate = code(self, &t.gate)?;
            // `key=` alone is `when true key=…` (D7). A mount task whose delay is computed is
            // `when true`, which arms once, so every computed delay is read at one place.
            let gate = gate.or_else(|| {
                (t.key.is_some() || computed)
                    .then(|| self.b.constant(&exact_plan::Value::Bool(true)))
            });
            let key = code(self, &t.key)?;
            self.b.set_timer_gate(id, gate, key);
        }
        Ok(())
    }

    /// Every sequence of the root (LLP 1125 D2), in declaration order: its
    /// gate and key as a task's, and each `play` argument as plan code, an
    /// omitted one a constant: `bpm=` 120, the prior that clock in (`clock=`,
    /// D9) plays at until it has heard enough ticks.
    pub(crate) fn sequences(
        &mut self,
        sequences: &[Sequence],
        scope: &Scope,
    ) -> Result<(), Vec<LowerError>> {
        for q in sequences {
            let code = |l: &mut Self, e: Option<&Expr>, default: Value| match e {
                Some(e) => l.expr_code(e, scope, 0).map_err(|e| vec![e]),
                None => Ok(l.b.constant(&default)),
            };
            let always = Value::Bool(true);
            let gated = q.gate.is_some() || q.key.is_some();
            let gate = code(self, q.gate.as_ref(), always.clone())?;
            let key = code(self, q.key.as_ref(), always)?;
            let tracks = code(self, Some(&q.tracks), Value::Number(0.0))?;
            let bpm = code(self, q.option("bpm"), Value::Number(120.0))?;
            let from = code(self, q.option("from"), Value::Number(0.0))?;
            let count_in = code(self, q.option("countIn"), Value::list(Vec::new()))?;
            let clock = code(self, q.option("clock"), Value::str(""))?;
            let clock_out = code(self, q.option("clockOut"), Value::str(""))?;
            let ended = q.ended.as_ref().map(|(name, _)| {
                self.actions[self
                    .root
                    .actions
                    .iter()
                    .position(|a| &a.name == name)
                    .unwrap()]
            });
            let name = self.b.str(&q.name);
            self.b.sequence(SequencesRow {
                name,
                gated,
                gate,
                keyed: q.key.is_some(),
                key,
                tracks,
                bpm,
                from,
                count_in,
                clock,
                clock_out,
                ended,
            });
        }
        Ok(())
    }
}

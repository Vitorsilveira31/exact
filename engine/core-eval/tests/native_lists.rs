//! A linked list callback answers as its steps do, for values of the kinds it expects and
//! for any others. `native_lists/linked` holds the functions that the build writes.
use exact_core_eval::{lower, native, run, write_linked_body, Scope, Step, Trap};
use exact_plan::{Plan, SlotsId, Value};
use std::{collections::BTreeMap, rc::Rc};

include!("native_lists/linked");

type Handler = fn(&mut native::Frame<'_>, &Step) -> Result<(), Trap>;
const LINKED: [Handler; 6] = [native_0, native_1, native_2, native_3, native_4, native_5];

struct Held<'a> {
    plan: &'a Plan,
    slots: &'a [Value],
    reads: Vec<SlotsId>,
}

impl Scope for Held<'_> {
    fn executable(&self, derive: u32) -> Option<Rc<[Step]>> {
        let body = self.plan.code_at(self.plan.derives[derive as usize].body);
        Some(lower(&body).unwrap().into())
    }
    fn cut(&self, region: Option<u32>) -> Option<u16> {
        region.is_none().then_some(0)
    }
    fn slot(&mut self, slot: SlotsId, _: usize) -> Result<Value, Trap> {
        self.reads.push(slot);
        Ok(self.slots[slot.0 as usize].clone())
    }
    fn derive(&mut self, derive: u32, pc: usize) -> Result<Value, Trap> {
        let body = self.executable(derive).ok_or(Trap::Malformed { pc })?;
        run(&body, self.plan, self)
    }
    fn store(&mut self, _: SlotsId, _: Value, pc: usize) -> Result<(), Trap> {
        Err(Trap::Malformed { pc })
    }
}

/// Each derive's body with its callbacks as steps and as linked functions.
fn bodies(plan: &Plan) -> (Vec<(String, Vec<Step>, Vec<Step>)>, String) {
    let mut natives = native::link::Functions::default();
    let mut bodies = Vec::new();
    for derive in plan.derives.iter() {
        let code = plan.code_at(derive.body);
        let mut source = String::new();
        write_linked_body(&code, Some(plan), false, &mut natives, &mut source).unwrap();
        let steps = lower(&code).unwrap();
        let mut linked = steps.clone();
        for (step, line) in linked.iter_mut().zip(source.lines().skip(1)) {
            if let Some((_, after)) = line.split_once("run: native_") {
                let index: usize = after.split(',').next().unwrap().parse().unwrap();
                step.run = LINKED[index];
            }
        }
        bodies.push((plan.str(derive.name).to_owned(), steps, linked));
    }
    let mut source = String::new();
    natives.write(&mut source);
    (bodies, source)
}

fn plan() -> Plan {
    contract::compile(include_str!("native_lists/app.contract")).unwrap()
}

#[test]
fn the_build_writes_the_functions_under_test() {
    let (bodies, source) = bodies(&plan());
    let written = std::path::Path::new(env!("CARGO_TARGET_TMPDIR")).join("native_lists.linked");
    std::fs::write(&written, &source).unwrap();
    assert!(
        source == include_str!("native_lists/linked"),
        "if the new functions are right, copy {} to tests/native_lists/linked",
        written.display()
    );
    for (name, steps, linked) in &bodies {
        let native = |(a, b): (&Step, &Step)| !core::ptr::fn_addr_eq(a.run, b.run);
        let count = steps
            .iter()
            .zip(linked)
            .filter(|&pair| native(pair))
            .count();
        // A constant has no callback, `short` is not worth a function, and the last two use
        // operations that stay steps.
        let steps_only = ["@data_EDGE", "@data_CELL", "short", "lone", "even"];
        let steps_only = steps_only.contains(&name.as_str());
        assert_eq!(count, usize::from(!steps_only), "{name}");
    }
}

/// A small deterministic generator. A failing case is reported with its values.
struct Random(u64);
impl Random {
    fn next(&mut self, below: u64) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0 % below
    }
    fn number(&mut self) -> f64 {
        match self.next(24) {
            0 => f64::NAN,
            1 => f64::INFINITY,
            2 => -0.0,
            3 => f64::from_bits(self.next(u64::MAX)),
            4..=9 => self.next(14) as f64 - 2.0,
            _ => (self.next(1_300_000) as f64 - 150_000.0) / 1e4,
        }
    }
    fn dot(&mut self, odd: bool) -> Value {
        let mut fields: Vec<Value> = (0..5).map(|_| Value::Number(self.number())).collect();
        if odd {
            let at = self.next(5) as usize;
            fields[at] =
                [Value::str("2"), Value::Bool(true), Value::Unit][self.next(3) as usize].clone();
        }
        Value::Record(fields.into())
    }
    fn list(&mut self, most: u64, mut item: impl FnMut(&mut Self) -> Value) -> Value {
        let len = self.next(most + 1);
        Value::list((0..len).map(|_| item(self)).collect())
    }
    /// Values for the app's slots, by declaration. `odd` puts one of another kind in some.
    fn slots(&mut self, odd: bool) -> Vec<Value> {
        let rare = |r: &mut Self| odd && r.next(6) == 0;
        let dots = self.list(9, |r| {
            let odd = rare(r);
            r.dot(odd)
        });
        let tags = self.list(4, |r| {
            let (odd, name) = (rare(r), "a long enough name to share");
            let on = if rare(r) {
                Value::Number(1.0)
            } else {
                Value::Bool(r.next(2) == 0)
            };
            Value::Record(vec![r.dot(odd), Value::str(name), on].into())
        });
        let lit = self.list(8, |r| {
            if rare(r) {
                Value::Number(0.0)
            } else {
                Value::Bool(r.next(2) == 0)
            }
        });
        let hits = self.list(9, |r| Value::Number(r.next(3) as f64 - 1.0));
        let width = if rare(self) {
            Value::NONE
        } else {
            Value::Number(self.number())
        };
        vec![dots, tags, lit, hits, width, Value::Number(self.number())]
    }
}

/// Whether a body traps, its result, and the slots it reads. A result's debug text shows
/// both zeros and every NaN as they are.
fn answer(plan: &Plan, slots: &[Value], body: &[Step]) -> (bool, String, Vec<SlotsId>) {
    let reads = Vec::new();
    let mut scope = Held { plan, slots, reads };
    let answer = run(body, plan, &mut scope);
    scope.reads.sort_by_key(|slot| slot.0);
    scope.reads.dedup();
    (answer.is_err(), format!("{answer:?}"), scope.reads)
}

#[test]
fn seeded_wrong_callback_is_refused() {
    let plan = plan();
    let (bodies, _) = bodies(&plan);
    let named = |name: &str| bodies.iter().find(|body| body.0 == name).unwrap();
    let ((_, steps, linked), other) = (named("moved"), &named("turned").2);
    let mut wrong = linked.clone();
    let native = |(a, b): (&Step, &Step)| !core::ptr::fn_addr_eq(a.run, b.run);
    let at = steps.iter().zip(linked).position(native).unwrap();
    let from = named("turned")
        .1
        .iter()
        .zip(other)
        .position(native)
        .unwrap();
    wrong[at].run = other[from].run;
    let slots = [
        Value::list(vec![Random(7).dot(false)]),
        Value::list(Vec::new()),
        Value::list(Vec::new()),
        Value::list(Vec::new()),
        Value::Number(100.0),
        Value::Number(1.0),
    ];
    let of = |body| answer(&plan, &slots, body);
    assert_eq!(of(steps), of(linked));
    assert_ne!(of(steps), of(&wrong));
}

#[test]
fn a_linked_callback_answers_as_its_steps_do() {
    let plan = plan();
    let (bodies, _) = bodies(&plan);
    let mut random = Random(0x9E37_79B9_7F4A_7C15);
    let mut seen: BTreeMap<(&str, bool), usize> = BTreeMap::new();
    for case in 0..6_000 {
        let slots = random.slots(case % 3 == 0);
        for (name, steps, linked) in &bodies {
            let (want, got) = (answer(&plan, &slots, steps), answer(&plan, &slots, linked));
            assert_eq!(want, got, "{name} of {slots:?}");
            *seen.entry((name, want.0)).or_default() += 1;
        }
    }
    // Every list both answered and trapped, so neither side was compared alone.
    let trapped = seen.keys().filter(|(_, trapped)| *trapped).count();
    assert_eq!((seen.len() - trapped, trapped), (11, 9), "{seen:?}");
}

#[test]
fn a_linked_callback_shares_the_evaluations_list_steps() {
    let plan = plan();
    let (bodies, _) = bodies(&plan);
    let (_, steps, linked) = bodies.iter().find(|(name, ..)| name == "struck").unwrap();
    for (len, fits) in [(65_536, true), (65_537, false)] {
        let dots = Value::list(vec![Random(7).dot(false); len]);
        let empty = || Value::list(Vec::new());
        let slots = [
            dots,
            empty(),
            empty(),
            empty(),
            Value::Number(9.0),
            Value::Number(1.0),
        ];
        for body in [steps, linked] {
            let (plan, slots) = (&plan, &slots);
            let mut scope = Held {
                plan,
                slots,
                reads: Vec::new(),
            };
            assert_eq!(run(body, plan, &mut scope).is_ok(), fits, "{len}");
        }
    }
}

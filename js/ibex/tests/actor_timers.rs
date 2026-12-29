//! The timers of an actor's module, through the names that a build binds for it.
use exact_engine_api::Reply;
use exact_js_api::{EngineConfig, ExecutionMode};
use exact_js_ibex::{IbexActorRuntime as Actor, IbexAppCarrier as Carrier};
use exact_js_ibex_compile::compile_module;
use exact_plan::{builder::PlanBuilder, TypeKind, Value};
use std::time::Duration;

const NAMES: &str = include_str!("../../ts-build/src/exact-actor.mjs");

const APP: &str = r#"
let log = "", ticks;
const note = (text) => { log += text; };
export function read() { return log; }
export function order() {
  setTimeout(note, 20, "c");
  setTimeout(note, 10, "a");
  setTimeout(note, 10, "b");
  clearTimeout(setTimeout(note, 5, "x"));
  clearTimeout(undefined);
  return log;
}
export function every() {
  ticks = setInterval(() => { note("t"); if (log === "ttt") clearInterval(ticks); }, 10);
  return log;
}
export function again() {
  const loop = () => { note("l"); setTimeout(loop, 0); };
  setTimeout(loop, 0);
  return log;
}
export async function later() {
  await new Promise(resolve => setTimeout(resolve, 50));
  return "later";
}
export function broken() {
  setTimeout(() => { throw Error("in a timer"); }, 1);
  setTimeout(note, 2, "after");
  return log;
}
export function spin() { setTimeout(() => { for (;;) {} }, 1); return log; }
export function many() {
  for (let i = 0; i < 256; i++) setTimeout(note, 1000, "");
  try { setTimeout(note, 0, "no"); } catch (error) { return error.name + ": " + error.message; }
}
export function text() { setTimeout("note()", 1); return ""; }
export function __exactLocalPump() { return false; }
"#;

fn app() -> Carrier {
    let mut plan = PlanBuilder::new(0, 0);
    let text = plan.primitive(TypeKind::String);
    for name in [
        "read", "order", "every", "again", "later", "broken", "spin", "many", "text",
    ] {
        plan.source(name, &[], text);
    }
    let (names, _) = NAMES.rsplit_once("export {").unwrap();
    let bound = "const setTimeout = startTimeout, setInterval = startInterval, clearTimeout = stop, clearInterval = stop;";
    let code = compile_module("app.ts", &format!("{names}{bound}{APP}")).unwrap();
    let config = EngineConfig {
        runaway_timeout_ms: 250,
        ..Default::default()
    };
    Carrier::from_plan(plan.finish().unwrap(), code.bytes, config).unwrap()
}

fn actor() -> Actor {
    let mode = ExecutionMode::StatefulActor;
    let mut actor = Actor::new(EngineConfig::default(), 1, mode, []).unwrap();
    actor.drive_timers(0.);
    actor
}

fn start(a: &mut Actor, app: &Carrier, name: &str) {
    let args = Value::list(vec![]).to_bytes();
    a.start_local_call(&a.instance(), app, name, &args).unwrap();
}

fn call(a: &mut Actor, app: &Carrier, name: &str) -> String {
    start(a, app, name);
    answer(a).unwrap()
}

fn answer(a: &mut Actor) -> Result<String, String> {
    let Some((_, Reply::Called(reply))) = a.take_replies().pop() else {
        panic!("no reply")
    };
    match reply {
        Ok(bytes) => Ok(Value::from_bytes(&bytes).unwrap().as_str().unwrap().into()),
        Err(failure) => Err(failure.message),
    }
}

/// Run what is due at `now`, and count the turns.
fn run(a: &mut Actor, now: f64) -> usize {
    a.drive_timers(now);
    std::iter::from_fn(|| a.run_timer()).count()
}

#[test]
fn a_due_timer_is_one_turn_in_order() {
    let (mut a, app) = (actor(), app());
    call(&mut a, &app, "order");
    assert_eq!(a.next_timer_ms(), Some(10.));
    assert_eq!(run(&mut a, 9.), 0);
    assert_eq!(run(&mut a, 10.), 2);
    assert_eq!(call(&mut a, &app, "read"), "ab");
    assert_eq!(run(&mut a, 60.), 1);
    assert_eq!(call(&mut a, &app, "read"), "abc");
    assert_eq!(a.next_timer_ms(), None);
}

#[test]
fn a_missed_interval_runs_once_late() {
    let (mut a, app) = (actor(), app());
    call(&mut a, &app, "every");
    assert_eq!(run(&mut a, 10.), 1);
    assert_eq!(run(&mut a, 60_000.), 1);
    assert_eq!(a.next_timer_ms(), Some(10.));
    assert_eq!(run(&mut a, 60_010.), 1);
    assert_eq!(run(&mut a, 90_000.), 0);
    assert_eq!(call(&mut a, &app, "read"), "ttt");
}

#[test]
fn a_timer_that_sets_itself_lets_the_clock_move() {
    let (mut a, app) = (actor(), app());
    call(&mut a, &app, "again");
    assert_eq!(run(&mut a, 0.), 1);
    assert_eq!(run(&mut a, 3.), 0);
    assert_eq!(run(&mut a, 4.), 1);
}

#[test]
fn a_call_waits_for_a_timer() {
    let (mut a, app) = (actor(), app());
    start(&mut a, &app, "later");
    assert_eq!(a.take_replies(), []);
    assert_eq!(run(&mut a, 50.), 1);
    assert_eq!(answer(&mut a).unwrap(), "later");
}

#[test]
fn an_error_in_a_timer_belongs_to_no_call() {
    let (mut a, app) = (actor(), app());
    call(&mut a, &app, "broken");
    assert_eq!(run(&mut a, 5.), 2);
    let [(_, fault)] = a.take_diagnostics().try_into().unwrap();
    assert!(fault.to_string().contains("in a timer"), "{fault}");
    assert_eq!(call(&mut a, &app, "read"), "after");
}

#[test]
fn the_timers_end_with_the_actor() {
    let (mut a, app) = (actor(), app());
    call(&mut a, &app, "order");
    let old = a.instance();
    a.retire();
    assert_eq!((a.next_timer_ms(), run(&mut a, 100.)), (None, 0));
    assert_eq!(call(&mut a, &app, "read"), "");
    call(&mut a, &app, "spin");
    call(&mut a, &app, "order");
    assert_eq!(run(&mut a, 101.), 1);
    assert_ne!(a.instance(), old);
    assert_eq!((a.live_vm_count(), a.next_timer_ms()), (0, None));
}

#[test]
fn an_actor_keeps_at_most_256_timers() {
    let (mut a, app) = (actor(), app());
    let why = "RangeError: dataActor has 256 timers waiting. Clear one before setting another";
    assert_eq!(call(&mut a, &app, "many"), why);
    assert_eq!(run(&mut a, 1000.), 256);
}

#[test]
fn the_host_clock_moves_by_itself() {
    let app = app();
    let mut a = Actor::new(EngineConfig::default(), 1, ExecutionMode::StatefulActor, []).unwrap();
    call(&mut a, &app, "order");
    for _ in 0..3 {
        while a.run_timer().is_none() {
            std::thread::sleep(Duration::from_secs_f64(a.next_timer_ms().unwrap() / 1000.));
        }
    }
    assert_eq!(call(&mut a, &app, "read"), "abc");
}

#[test]
fn a_function_outside_the_actor_has_no_timers() {
    let (mut a, app) = (actor(), app());
    let mut plain = app.start_local_call("order", &Value::list(vec![]).to_bytes());
    let Some(Reply::Called(Err(failure))) = plain.take_reply() else {
        panic!("the function ran")
    };
    let why = "setTimeout is available only inside a source that app.json lists in dataActor";
    assert!(failure.message.contains(why), "{}", failure.message);
    start(&mut a, &app, "text");
    let why = answer(&mut a).unwrap_err();
    assert!(why.contains("setTimeout requires a function"), "{why}");
}

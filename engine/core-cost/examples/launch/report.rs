//! A launch example's reading: `main` to the first acknowledged frame in retired
//! instructions and nanoseconds, through `engine/cost`'s counter, with the engine alive at
//! the reading; printed as one JSON line. The process then ends without destroying the
//! engine, so the platform's whole-process reading holds no teardown either. With the
//! argument `baseline` the process returns at once, for the cost of starting and ending it.
#[path = "../../../cost/src/counter.rs"]
mod counter;

pub fn launch<T>(open: fn() -> T) {
    if std::env::args().nth(1).as_deref() == Some("baseline") {
        return;
    }
    let (engine, cost) = counter::measured(open);
    println!(
        "{{\"engine_instructions\":{},\"main_to_frame_ns\":{}}}",
        cost.instructions, cost.ns
    );
    std::mem::forget(engine);
}

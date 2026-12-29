//! Local resource queries on the watch driver actor (LLP 1126.002 D9).
use crate::Session;
use exact_engine_api::{Engine, Reply};
use std::ffi::c_void;

// The driver serializes turns but can resume on a different executor thread.
pub type Queries = Box<dyn FnMut(&str, &[u8], &dyn Fn() -> bool) -> Reply + Send>;

#[cfg(all(exact_live_queries, target_os = "watchos"))]
#[no_mangle]
pub extern "C" fn exact_watch_queries_open() -> *mut c_void {
    // The driver runs queries only inside a turn, and nothing outside one can ask for a turn.
    Box::into_raw(Box::new(crate::mac_calls::open_queries(Box::new(|| {})))).cast()
}

/// # Safety
/// Transfer the watch driver's query handle once.
#[no_mangle]
pub unsafe extern "C" fn exact_watch_queries_close(raw: *mut c_void) {
    if raw.is_null() {
        return;
    }
    drop(Box::from_raw(raw.cast::<Queries>()));
}

/// # Safety
/// The driver owns both handles exclusively for this turn. The optional callback
/// drains module requests synchronously and retains neither pointer.
#[no_mangle]
pub unsafe extern "C" fn exact_watch_queries_run(
    raw: *mut c_void,
    session: *mut c_void,
    context: *mut c_void,
    pump: Option<unsafe extern "C" fn(*mut c_void, *mut c_void)>,
) -> bool {
    let (Some(session), Some(runtime)) = (
        session.cast::<Session>().as_mut(),
        raw.cast::<Queries>().as_mut(),
    ) else {
        return false;
    };
    let result = answer(
        session,
        |session| {
            if let Some(pump) = pump {
                pump(context, std::ptr::from_mut(session).cast());
            }
        },
        |name, args| runtime(name, args, &|| true),
    );
    session.record(result)
}

fn answer(
    session: &mut Session,
    mut pump: impl FnMut(&mut Session),
    mut query: impl FnMut(&str, &[u8]) -> Reply,
) -> Result<(), String> {
    // Delivering one resource can issue a dependent query. Bound a cyclic plan.
    settle(session.engine()?.engine.plan().resources.len(), || {
        let calls = session.ordinary_calls()?;
        if calls.is_empty() {
            return Ok(false);
        }
        for call in calls {
            let reply = query(&call.source, &call.args);
            let settle = session.settler();
            let loaded = session.engine()?;
            let before = loaded.engine.next_turn_index();
            let _ = loaded.engine.deliver(&call.capability, reply);
            if before != loaded.engine.next_turn_index() {
                settle(loaded);
            }
        }
        // Each answer can issue both kinds of calls. Separate them before
        // taking the next batch of Rust queries.
        pump(session);
        Ok(true)
    })
}

fn settle(resources: usize, mut turn: impl FnMut() -> Result<bool, String>) -> Result<(), String> {
    for _ in 0..=resources {
        if !turn()? {
            return Ok(());
        }
    }
    Err("Watch queries did not settle. Check resource dependencies.".into())
}

#[test]
fn watch_dependent_queries() {
    use exact_plan::Value;
    let plan = contract::compile(
        r#"component App:
  resource first = start() as shape number
  resource second = next(first) as shape number
  view:
    text `${second}`
"#,
    )
    .unwrap();
    let mut session = Session::boot::<true>(
        &plan.encode(),
        1,
        180.,
        200.,
        17.,
        Box::new(crate::tests::Measured),
    )
    .unwrap();
    let mut batches = 0;
    answer(
        &mut session,
        |_| batches += 1,
        |name, args| {
            let Value::List(values) = Value::from_bytes(args).unwrap() else {
                panic!()
            };
            let result = match (name, values.as_ref()) {
                ("start", []) => 7.,
                ("next", [Value::Number(n)]) => n + 1.,
                _ => panic!("unexpected query {name}({values:?})"),
            };
            Reply::Called(Ok(Value::Number(result).to_bytes()))
        },
    )
    .unwrap();
    assert_eq!(batches, 2);
    assert_eq!(
        session.engine().unwrap().engine.resource_by_name("second"),
        Some(&Value::Number(8.))
    );
}

#[test]
fn watch_cycle() {
    let mut count = 0;
    let error = settle(2, || {
        count += 1;
        Ok(count <= 3)
    })
    .unwrap_err();
    assert_eq!(count, 3);
    assert!(error.contains("did not settle"));
}

#[test]
fn watch_null_handles() {
    let null = std::ptr::null_mut();
    unsafe {
        assert!(!exact_watch_queries_run(null, null, null, None));
        exact_watch_queries_close(null);
    }
}

//! Start a worker session from a plan, with the text measurer that the host gives it.
use super::*;

/// # Safety
/// Transient bytes are copied before spawning the worker thread. `create_ctx`/`measure`/`drop_ctx`
/// execute exclusively on the worker thread (zero global state, `P12`).
#[no_mangle]
pub unsafe extern "C" fn exact_worker_create_styled_ctx_inputs(
    bytes: *const u8,
    len: usize,
    id: u64,
    width: f32,
    height: f32,
    font: f32,
    create_ctx: WorkerCtxCreate,
    drop_ctx: WorkerCtxDrop,
    measure: WorkerStyledMeasure,
    links: *mut c_void,
) -> *mut c_void {
    start_styled(
        bytes,
        len,
        id,
        host_viewport(width, height, font),
        links,
        move || {
            Box::new(ContextStyledMeasure {
                ctx: create_ctx(),
                measure,
                drop_fn: drop_ctx,
            })
        },
    )
}

// SAFETY: Measure is a function pointer passed from Swift that uses pure
// thread-safe CoreText off-main (LLP 1250.001 D1).
struct SendMeasure(Measure);
unsafe impl Send for SendMeasure {}

/// # Safety
/// Transient plans are copied before the worker starts. `measure` must be thread-safe.
#[no_mangle]
pub unsafe extern "C" fn exact_worker_create_inputs(
    bytes: *const u8,
    len: usize,
    id: u64,
    width: f32,
    height: f32,
    font: f32,
    measure: Option<Measure>,
    links: *mut c_void,
) -> *mut c_void {
    if bytes.is_null() || len == 0 {
        return failed_worker("empty plan; embed a compiled plan");
    }
    let Some(measure) = measure else {
        return failed_worker("missing text measurer; supply the platform callback");
    };
    let plan_bytes = exact_apple_session::BootBytes::from(slice::from_raw_parts(bytes, len));
    let viewport = host_viewport(width, height, font);
    let m = SendMeasure(measure);
    let session = WorkerSession::start(
        move |_| core_engine(&plan_bytes, id, Box::new(PlatformMeasure(m.0)), viewport),
        links.is_null(),
        f64::from(height).max(200.0),
    );
    Box::into_raw(Box::new(session)).cast()
}

/// # Safety
/// Transient plans are copied before the worker starts. `measure` must be thread-safe.
#[no_mangle]
pub unsafe extern "C" fn exact_worker_create_styled_inputs(
    bytes: *const u8,
    len: usize,
    id: u64,
    width: f32,
    height: f32,
    font: f32,
    measure: StyledMeasure,
    links: *mut c_void,
) -> *mut c_void {
    start_styled(
        bytes,
        len,
        id,
        host_viewport(width, height, font),
        links,
        move || Box::new(PlatformStyledMeasure(measure)),
    )
}

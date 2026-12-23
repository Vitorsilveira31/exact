//! Declared HTTP reads (LLP 1197 D1). Only the `reads` feature links a network client.
use crate::Sources;
use exact_plan::Plan;

#[cfg(not(feature = "reads"))]
type Carrier = ();

/// A plan without HTTP starts no network threads.
#[cfg(feature = "reads")]
type Carrier = Option<display::reads::Reads>;

/// A display session with the read carrier this build links.
pub type Host<C = ()> = display::Host<C, Carrier>;

#[cfg(feature = "loopback")]
pub(crate) fn local<C: Sources>(calls: &C) -> Option<&crate::LocalGet> {
    calls.local_get()
}

#[cfg(not(feature = "loopback"))]
pub(crate) fn local<C: Sources>(_: &C) -> Option<std::convert::Infallible> {
    None
}

/// The first turn can start a read, so connect the workers before the session boots.
pub(crate) fn open<C: Sources>(_plan: &Plan, _calls: &C) -> Result<Carrier, String> {
    #[cfg(feature = "reads")]
    if !_plan.fetches.is_empty() && local(_calls).is_none() {
        return display::reads::Reads::open().map(Some);
    }
    Ok(Carrier::default())
}

#[cfg(not(feature = "reads"))]
pub(crate) fn admit(_: &Plan) -> Result<(), String> {
    Err("This app loads data over HTTP. Build exact-windows with --features reads.".into())
}

/// The plan declares each URL, as on Linux (LLP 1231.000).
#[cfg(feature = "reads")]
pub(crate) fn admit(plan: &Plan) -> Result<(), String> {
    for read in plan.fetches.iter() {
        if plan.str(read.method) != "GET"
            || !plan.str(read.body).is_empty()
            || !read.headers.is_empty()
            || plan.str(read.origin) == Plan::SERVING_ORIGIN
            || !exact_linux_api::read_url(plan.str(read.url))
        {
            return Err(format!(
                "`{}` {}: Windows needs GET over HTTPS or numeric loopback HTTP without a body or custom headers",
                plan.str(read.method),
                plan.str(read.url)
            ));
        }
    }
    Ok(())
}

//! Where a field draws a range of its text, which only its host can measure.
use alloc::rc::Rc;
use core::ffi::c_void;
use exact_core_plan::RangeReader;

/// Writes x, y, width and height, measured from the top left of the window. Returns false
/// when the field shows no such range.
pub type ReadRange = unsafe extern "C" fn(
    host: *mut c_void,
    node: u32,
    generation: u32,
    start: u32,
    end: u32,
    rect: *mut f64,
) -> bool;

/// The host's object and the call that gives it back.
struct RangeHost {
    host: *mut c_void,
    read: ReadRange,
    release: unsafe extern "C" fn(*mut c_void),
}

// A worker engine calls `read` from its own thread, and Swift takes the call to its main one.
unsafe impl Send for RangeHost {}

impl Drop for RangeHost {
    fn drop(&mut self) {
        // SAFETY: `ranges` received the object with this call, and nothing else releases it.
        unsafe { (self.release)(self.host) }
    }
}

/// # Safety
/// The caller meets the contract of [`ranges`].
pub unsafe fn range_reader(
    host: *mut c_void,
    read: ReadRange,
    release: unsafe extern "C" fn(*mut c_void),
) -> RangeReader {
    Rc::new(ranges(host, read, release))
}

/// # Safety
/// `read` accepts `host` until `release` has run, which happens once.
pub unsafe fn ranges(
    host: *mut c_void,
    read: ReadRange,
    release: unsafe extern "C" fn(*mut c_void),
) -> impl Fn([u32; 2], [u32; 2]) -> Option<[f64; 4]> + Send {
    let owner = RangeHost {
        host,
        read,
        release,
    };
    move |[node, generation], [start, end]| {
        let owner = &owner;
        let mut rect = [0.; 4];
        // SAFETY: the owner is live, and `rect` has room for the four numbers.
        let known =
            unsafe { (owner.read)(owner.host, node, generation, start, end, rect.as_mut_ptr()) };
        known.then_some(rect)
    }
}

#[doc(hidden)]
#[macro_export]
macro_rules! range_entries {
    ($session:ty, $export:meta) => {
        /// # Safety
        /// The session is live and exclusive. `read` accepts `host` until `release` has run.
        #[$export]
        pub unsafe extern "C" fn exact_session_read_ranges(
            raw: *mut c_void,
            host: *mut c_void,
            read: $crate::ReadRange,
            release: unsafe extern "C" fn(*mut c_void),
        ) {
            let reader = $crate::range_reader(host, read, release);
            if let Ok(loaded) = (*raw.cast::<$session>()).engine() {
                loaded.engine.read_ranges(reader);
            }
        }
    };
}

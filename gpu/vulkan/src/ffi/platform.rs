//! The platform functions that a system below API 33 may lack, and what the pacing uses
//! without them (LLP 1187.001 B4). Every choice takes the lookup as an argument.
use std::{
    ffi::{CStr, c_void},
    marker::PhantomData,
    mem::transmute_copy,
    ptr::NonNull,
};

pub(super) type Found = Result<NonNull<c_void>, String>;

pub(super) type Callback = unsafe extern "C" fn(*const c_void, *mut c_void);
pub(super) type FrameCallback = unsafe extern "C" fn(i64, *mut c_void);
type Post = unsafe extern "C" fn(*mut c_void, Callback, *mut c_void);
type PostFrame = unsafe extern "C" fn(*mut c_void, FrameCallback, *mut c_void);
type Index = unsafe extern "C" fn(*const c_void) -> usize;
type Time = unsafe extern "C" fn(*const c_void, usize) -> i64;
type SetRate = unsafe extern "C" fn(*mut c_void, f32, i8) -> i32;

/// A function of the NDK: its name, the API level that added it, and its signature.
struct Function<F>(&'static CStr, u32, PhantomData<F>);

const POST: Function<Post> = Function(c"AChoreographer_postVsyncCallback", 33, PhantomData);
const LENGTH: Function<Index> = Function(
    c"AChoreographerFrameCallbackData_getFrameTimelinesLength",
    33,
    PhantomData,
);
const PREFERRED: Function<Index> = Function(
    c"AChoreographerFrameCallbackData_getPreferredFrameTimelineIndex",
    33,
    PhantomData,
);
const DEADLINE: Function<Time> = Function(
    c"AChoreographerFrameCallbackData_getFrameTimelineDeadlineNanos",
    33,
    PhantomData,
);
const TARGET: Function<Time> = Function(
    c"AChoreographerFrameCallbackData_getFrameTimelineExpectedPresentationTimeNanos",
    33,
    PhantomData,
);
const POST_FRAME: Function<PostFrame> =
    Function(c"AChoreographer_postFrameCallback64", 29, PhantomData);
const SET_RATE: Function<SetRate> = Function(c"ANativeWindow_setFrameRate", 30, PhantomData);

impl<F: Copy> Function<F> {
    fn find(&self, symbol: &impl Fn(&CStr, u32) -> Found) -> Result<F, String> {
        const { assert!(size_of::<F>() == size_of::<NonNull<c_void>>()) };
        let found = symbol(self.0, self.1)?;
        // SAFETY: The constants above are the only values, and each has the function pointer
        // type that the NDK declares for its name.
        Ok(unsafe { transmute_copy::<NonNull<c_void>, F>(&found) })
    }
}

pub(super) struct Timeline {
    pub post: Post,
    pub length: Index,
    pub preferred: Index,
    pub deadline: Time,
    pub target: Time,
}

impl Timeline {
    fn find(symbol: &impl Fn(&CStr, u32) -> Found) -> Result<Self, String> {
        Ok(Self {
            post: POST.find(symbol)?,
            length: LENGTH.find(symbol)?,
            preferred: PREFERRED.find(symbol)?,
            deadline: DEADLINE.find(symbol)?,
            target: TARGET.find(symbol)?,
        })
    }
}

pub(super) enum Choreographer {
    /// API 33 and later: each callback carries the frame timelines.
    Timeline(Timeline),
    /// API 29 to 32: each callback carries the frame's start alone.
    Frame(PostFrame),
}

impl Choreographer {
    /// The timeline functions are used together or not at all.
    pub fn load(symbol: impl Fn(&CStr, u32) -> Found) -> Result<Self, String> {
        if let Ok(timeline) = Timeline::find(&symbol) {
            return Ok(Self::Timeline(timeline));
        }
        POST_FRAME.find(&symbol).map(Self::Frame)
    }
}

/// Tells the display the rate that a window asks for. The rate is a hint: below API 30 the
/// display is not told and the sink still keeps the cap.
///
/// # Safety
/// `window` is a live ANativeWindow, and `symbol` finds the NDK's functions.
pub(super) unsafe fn set_rate(
    window: *mut c_void,
    hz: u32,
    symbol: impl Fn(&CStr, u32) -> Found,
) -> Result<(), String> {
    let Ok(set) = SET_RATE.find(&symbol) else {
        return Ok(());
    };
    // SAFETY: The caller keeps the window live.
    let result = unsafe { set(window, hz as f32, 0) };
    if result == 0 {
        Ok(())
    } else {
        Err(format!(
            "ANativeWindow_setFrameRate({hz}) returned {result}; fix: use a live Android window"
        ))
    }
}

#[cfg(test)]
mod tests;

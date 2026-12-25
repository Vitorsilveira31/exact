//! A low-latency stereo `f32` output stream of Android's AAudio, for a game's mixer (LLP 1227 D3)
//! and for an app's short sounds (LLP 1096 D9). `android/sound` includes this file by path,
//! because neither workspace may depend on the other.
//!
//! - The data callback allocates nothing and takes no lock.
//! - The error callback only sets a flag and wakes the owner. AAudio forbids a close there.
//! - A close joins the callbacks before it takes the output back.

use std::ffi::c_void;
use std::sync::atomic::{AtomicBool, Ordering};

type AAudioResult = i32;
type AAudioDataCallbackResult = i32;

const AAUDIO_OK: AAudioResult = 0;
const AAUDIO_DIRECTION_OUTPUT: i32 = 0;
const AAUDIO_FORMAT_PCM_FLOAT: i32 = 2;
const AAUDIO_SHARING_MODE_SHARED: i32 = 1;
const AAUDIO_PERFORMANCE_MODE_LOW_LATENCY: i32 = 12;
const AAUDIO_CONTENT_TYPE_SONIFICATION: i32 = 4;
const AAUDIO_CALLBACK_RESULT_CONTINUE: AAudioDataCallbackResult = 0;

#[repr(C)]
struct AAudioStreamBuilder {
    _private: [u8; 0],
}

#[repr(C)]
pub struct AAudioStream {
    _private: [u8; 0],
}

type AAudioStreamDataCallback = unsafe extern "C" fn(
    stream: *mut AAudioStream,
    user_data: *mut c_void,
    audio_data: *mut c_void,
    num_frames: i32,
) -> AAudioDataCallbackResult;

type AAudioStreamErrorCallback =
    unsafe extern "C" fn(stream: *mut AAudioStream, user_data: *mut c_void, error: AAudioResult);

#[link(name = "aaudio")]
extern "C" {
    fn AAudio_createStreamBuilder(builder: *mut *mut AAudioStreamBuilder) -> AAudioResult;
    fn AAudioStreamBuilder_delete(builder: *mut AAudioStreamBuilder) -> AAudioResult;
    fn AAudioStreamBuilder_setDirection(builder: *mut AAudioStreamBuilder, direction: i32);
    fn AAudioStreamBuilder_setChannelCount(builder: *mut AAudioStreamBuilder, channel_count: i32);
    fn AAudioStreamBuilder_setFormat(builder: *mut AAudioStreamBuilder, format: i32);
    fn AAudioStreamBuilder_setSharingMode(builder: *mut AAudioStreamBuilder, sharing_mode: i32);
    fn AAudioStreamBuilder_setPerformanceMode(
        builder: *mut AAudioStreamBuilder,
        performance_mode: i32,
    );
    fn AAudioStreamBuilder_setUsage(builder: *mut AAudioStreamBuilder, usage: i32);
    fn AAudioStreamBuilder_setContentType(builder: *mut AAudioStreamBuilder, content_type: i32);
    fn AAudioStreamBuilder_setDataCallback(
        builder: *mut AAudioStreamBuilder,
        callback: AAudioStreamDataCallback,
        user_data: *mut c_void,
    );
    fn AAudioStreamBuilder_setErrorCallback(
        builder: *mut AAudioStreamBuilder,
        callback: AAudioStreamErrorCallback,
        user_data: *mut c_void,
    );
    fn AAudioStreamBuilder_openStream(
        builder: *mut AAudioStreamBuilder,
        stream: *mut *mut AAudioStream,
    ) -> AAudioResult;
    fn AAudioStream_getSampleRate(stream: *mut AAudioStream) -> i32;
    fn AAudioStream_requestStart(stream: *mut AAudioStream) -> AAudioResult;
    fn AAudioStream_requestPause(stream: *mut AAudioStream) -> AAudioResult;
    fn AAudioStream_requestStop(stream: *mut AAudioStream) -> AAudioResult;
    fn AAudioStream_close(stream: *mut AAudioStream) -> AAudioResult;
}

/// What a stream plays. The audio thread has it from the start of the stream to its close.
pub trait Output: Send + 'static {
    /// Fills `out` with interleaved stereo. False asks the owner for another stream.
    /// `stream` is live for the call, for reads that AAudio allows in a callback.
    fn render(&mut self, out: &mut [f32], sample_rate: u32, stream: *mut AAudioStream) -> bool;
}

struct State<O> {
    output: O,
    failed: Failed,
}

struct Failed {
    set: AtomicBool,
    wake: Box<dyn Fn() + Send + Sync>,
}

impl Failed {
    fn report(&self) {
        if !self.set.swap(true, Ordering::AcqRel) {
            (self.wake)();
        }
    }
}

#[allow(unsafe_code)]
unsafe extern "C" fn data_callback<O: Output>(
    stream: *mut AAudioStream,
    user_data: *mut c_void,
    audio_data: *mut c_void,
    num_frames: i32,
) -> AAudioDataCallbackResult {
    if user_data.is_null() || audio_data.is_null() || num_frames <= 0 {
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    let state = user_data.cast::<State<O>>();
    let samples = (num_frames as usize).saturating_mul(2);
    // SAFETY: the state outlives the close that joins this thread, and this callback alone uses
    // `output`. `failed` is a field of its own, which the error callback only reads. AAudio opened
    // the stream with two `f32` channels, so `audio_data` holds `samples` writable samples.
    let (output, failed, out) = unsafe {
        (
            &mut (*state).output,
            &(*state).failed,
            std::slice::from_raw_parts_mut(audio_data.cast::<f32>(), samples),
        )
    };
    let rate = unsafe { AAudioStream_getSampleRate(stream) };
    if !output.render(out, rate.max(0) as u32, stream) {
        failed.report();
    }
    AAUDIO_CALLBACK_RESULT_CONTINUE
}

#[allow(unsafe_code)]
unsafe extern "C" fn error_callback<O: Output>(
    _stream: *mut AAudioStream,
    user_data: *mut c_void,
    _error: AAudioResult,
) {
    if !user_data.is_null() {
        // SAFETY: as in `data_callback`.
        unsafe { &(*user_data.cast::<State<O>>()).failed }.report();
    }
}

/// An open stream. Dropping it closes it first and frees its output afterwards.
pub struct Stream<O: Output> {
    raw: *mut AAudioStream,
    state: *mut State<O>,
    sample_rate: u32,
}

// SAFETY: `&mut self` serializes the control calls. The audio thread uses only the state.
#[allow(unsafe_code)]
unsafe impl<O: Output> Send for Stream<O> {}

impl<O: Output> Stream<O> {
    /// Opens a stream that plays nothing until [`Self::start`]. `wake` runs on an audio thread
    /// once the stream needs a replacement. A refusal gives the output back.
    #[allow(unsafe_code)]
    pub fn open(
        output: O,
        usage: i32,
        wake: Box<dyn Fn() + Send + Sync>,
    ) -> Result<Self, (O, String)> {
        let mut builder: *mut AAudioStreamBuilder = std::ptr::null_mut();
        let rc = unsafe { AAudio_createStreamBuilder(&mut builder) };
        if rc != AAUDIO_OK || builder.is_null() {
            return Err((output, format!("AAudio_createStreamBuilder failed ({rc})")));
        }
        let failed = Failed {
            set: AtomicBool::new(false),
            wake,
        };
        let state = Box::into_raw(Box::new(State { output, failed }));
        let mut raw: *mut AAudioStream = std::ptr::null_mut();
        // SAFETY: the builder is live until its delete, and `close` frees the state after AAudio.
        let rc = unsafe {
            AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
            AAudioStreamBuilder_setChannelCount(builder, 2);
            AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
            AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
            AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
            AAudioStreamBuilder_setUsage(builder, usage);
            AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_SONIFICATION);
            AAudioStreamBuilder_setDataCallback(builder, data_callback::<O>, state.cast());
            AAudioStreamBuilder_setErrorCallback(builder, error_callback::<O>, state.cast());
            let rc = AAudioStreamBuilder_openStream(builder, &mut raw);
            let _ = AAudioStreamBuilder_delete(builder);
            rc
        };
        let mut stream = Self {
            raw,
            state,
            sample_rate: 0,
        };
        if rc != AAUDIO_OK || raw.is_null() {
            stream.raw = std::ptr::null_mut();
            let why = format!("AAudioStreamBuilder_openStream failed ({rc})");
            return Err((stream.close(), why));
        }
        let rate = unsafe { AAudioStream_getSampleRate(raw) };
        match u32::try_from(rate) {
            Ok(rate) if rate > 0 => stream.sample_rate = rate,
            _ => {
                let why = format!("AAudioStream_getSampleRate returned invalid rate ({rate})");
                return Err((stream.close(), why));
            }
        }
        Ok(stream)
    }

    pub fn sample_rate(&self) -> u32 {
        self.sample_rate
    }

    /// The device went away, or the output asked for another stream.
    #[allow(unsafe_code)]
    pub fn failed(&self) -> bool {
        // SAFETY: the state lives until the close, and `failed` is shared by reference only.
        unsafe { &(*self.state).failed }.set.load(Ordering::Acquire)
    }

    #[allow(unsafe_code)]
    pub fn start(&mut self) -> Result<(), String> {
        checked("requestStart", unsafe {
            AAudioStream_requestStart(self.raw)
        })
    }

    #[allow(unsafe_code)]
    pub fn pause(&mut self) -> Result<(), String> {
        checked("requestPause", unsafe {
            AAudioStream_requestPause(self.raw)
        })
    }

    #[allow(unsafe_code)]
    pub fn stop(&mut self) -> Result<(), String> {
        checked("requestStop", unsafe { AAudioStream_requestStop(self.raw) })
    }

    /// Closes the stream and gives its output back.
    pub fn close(self) -> O {
        std::mem::ManuallyDrop::new(self).release().output
    }

    #[allow(unsafe_code)]
    fn release(&mut self) -> Box<State<O>> {
        if !self.raw.is_null() {
            // SAFETY: the close returns after the last callback, so nothing else uses the state.
            let _ = unsafe { AAudioStream_close(self.raw) };
        }
        // SAFETY: `open` made the box, and `release` runs once: in `close` or in `drop`.
        unsafe { Box::from_raw(self.state) }
    }
}

impl<O: Output> Drop for Stream<O> {
    fn drop(&mut self) {
        drop(self.release());
    }
}

fn checked(call: &str, rc: AAudioResult) -> Result<(), String> {
    if rc == AAUDIO_OK {
        return Ok(());
    }
    Err(format!("AAudioStream_{call} failed ({rc})"))
}

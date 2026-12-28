//! Input events read through their Java getters. `AMotionEvent_fromJava` and
//! `AKeyEvent_fromJava` need API 31, and a world may support API 30.
//! The accessors match those of `ndk::event`, so one macro decodes both.

pub(crate) struct Pointer(pub i32, pub f32, pub f32);

impl Pointer {
    pub fn pointer_id(&self) -> i32 {
        self.0
    }

    pub fn x(&self) -> f32 {
        self.1
    }

    pub fn y(&self) -> f32 {
        self.2
    }
}

pub(crate) struct Moment {
    pub at_ns: i64,
    pub pointers: Vec<Pointer>,
}

impl Moment {
    pub fn event_time(&self) -> i64 {
        self.at_ns
    }

    pub fn pointers(&self) -> impl Iterator<Item = &Pointer> {
        self.pointers.iter()
    }
}

pub(crate) struct Motion {
    pub action: i32,
    pub index: usize,
    pub flags: u32,
    pub history: Vec<Moment>,
    pub current: Moment,
}

pub(crate) struct Flags(pub u32);

impl Flags {
    pub fn cancelled(&self) -> bool {
        self.0 & 0x20 != 0
    }
}

impl Motion {
    pub fn action(&self) -> impl Into<i32> {
        self.action
    }

    pub fn pointer_index(&self) -> usize {
        self.index
    }

    pub fn flags(&self) -> Flags {
        Flags(self.flags)
    }

    pub fn history(&self) -> impl Iterator<Item = &Moment> {
        self.history.iter()
    }

    pub fn event_time(&self) -> i64 {
        self.current.event_time()
    }

    pub fn pointers(&self) -> impl Iterator<Item = &Pointer> {
        self.current.pointers()
    }
}

#[derive(Clone, Copy)]
pub(crate) struct Key {
    pub source: i32,
    pub action: i32,
    pub device_id: i32,
    pub key_code: i32,
    pub scan_code: i32,
    pub repeat_count: i32,
    pub event_time: i64,
    pub flags: u32,
}

impl Key {
    pub fn source(&self) -> impl Into<i32> {
        self.source
    }

    pub fn action(&self) -> impl Into<i32> {
        self.action
    }

    pub fn device_id(&self) -> i32 {
        self.device_id
    }

    pub fn key_code(&self) -> impl Into<i32> {
        self.key_code
    }

    pub fn scan_code(&self) -> i32 {
        self.scan_code
    }

    pub fn repeat_count(&self) -> i32 {
        self.repeat_count
    }

    pub fn event_time(&self) -> i64 {
        self.event_time
    }

    pub fn flags(&self) -> Flags {
        Flags(self.flags)
    }
}

#[cfg(any(
    target_os = "android",
    all(test, any(target_os = "linux", target_os = "macos"))
))]
pub(crate) use read::{pad, FromJava, NdkEvents, Release};

#[cfg(any(
    target_os = "android",
    all(test, any(target_os = "linux", target_os = "macos"))
))]
mod read {
    use super::{Key, Moment, Motion, Pointer};
    use jni::errors::Result;
    use jni::objects::{JObject, JValue};
    use jni::strings::JNIStr;
    use jni::sys::jobject;
    use jni::{jni_sig, jni_str, Env};
    use std::ffi::{c_void, CStr};
    use std::mem::transmute;
    use std::ptr::NonNull;

    pub(crate) type FromJava = unsafe extern "C" fn(*mut c_void, jobject) -> *mut c_void;
    pub(crate) type Release = unsafe extern "C" fn(*mut c_void);

    /// The NDK functions of API 31 that read a Java event. An Activity finds them once,
    /// because a lookup is too slow for each touch.
    #[derive(Clone, Copy)]
    pub(crate) struct NdkEvents {
        pub motion: FromJava,
        pub key: FromJava,
        pub release: Release,
    }

    #[allow(unsafe_code)]
    impl NdkEvents {
        /// `None` below API 31.
        pub fn find(mut symbol: impl FnMut(&CStr) -> Option<NonNull<c_void>>) -> Option<Self> {
            let motion = symbol(c"AMotionEvent_fromJava")?;
            let key = symbol(c"AKeyEvent_fromJava")?;
            let release = symbol(c"AInputEvent_release")?;
            // SAFETY: The names have these signatures in the API 31 NDK.
            Some(unsafe {
                Self {
                    motion: transmute::<NonNull<c_void>, FromJava>(motion),
                    key: transmute::<NonNull<c_void>, FromJava>(key),
                    release: transmute::<NonNull<c_void>, Release>(release),
                }
            })
        }
    }

    fn int(env: &mut Env<'_>, event: &JObject<'_>, name: &JNIStr) -> Result<i32> {
        env.call_method(event, name, jni_sig!("()I"), &[])?.i()
    }

    /// Java reports whole milliseconds on the clock the NDK reports in nanoseconds.
    fn time(env: &mut Env<'_>, event: &JObject<'_>) -> Result<i64> {
        let at = env.call_method(event, jni_str!("getEventTime"), jni_sig!("()J"), &[])?;
        Ok(at.j()?.saturating_mul(1_000_000))
    }

    impl Motion {
        pub fn read(env: &mut Env<'_>, event: &JObject<'_>) -> Result<Self> {
            let count = int(env, event, jni_str!("getPointerCount"))?;
            let mut ids = Vec::new();
            for pointer in 0..count {
                let id = env.call_method(
                    event,
                    jni_str!("getPointerId"),
                    jni_sig!("(I)I"),
                    &[JValue::Int(pointer)],
                )?;
                ids.push(id.i()?);
            }
            let mut history = Vec::new();
            for past in 0..int(env, event, jni_str!("getHistorySize"))? {
                let past = JValue::Int(past);
                let at = env.call_method(
                    event,
                    jni_str!("getHistoricalEventTime"),
                    jni_sig!("(I)J"),
                    &[past],
                )?;
                let at_ns = at.j()?.saturating_mul(1_000_000);
                let mut pointers = Vec::new();
                for (&id, pointer) in ids.iter().zip(0..) {
                    let mut side = |name| {
                        env.call_method(
                            event,
                            name,
                            jni_sig!("(II)F"),
                            &[JValue::Int(pointer), past],
                        )?
                        .f()
                    };
                    let x = side(jni_str!("getHistoricalX"))?;
                    pointers.push(Pointer(id, x, side(jni_str!("getHistoricalY"))?));
                }
                history.push(Moment { at_ns, pointers });
            }
            let mut pointers = Vec::new();
            for (id, pointer) in ids.into_iter().zip(0..) {
                let mut side = |name| {
                    env.call_method(event, name, jni_sig!("(I)F"), &[JValue::Int(pointer)])?
                        .f()
                };
                let x = side(jni_str!("getX"))?;
                pointers.push(Pointer(id, x, side(jni_str!("getY"))?));
            }
            Ok(Self {
                action: int(env, event, jni_str!("getActionMasked"))?,
                index: int(env, event, jni_str!("getActionIndex"))? as usize,
                flags: int(env, event, jni_str!("getFlags"))? as u32,
                history,
                current: Moment {
                    at_ns: time(env, event)?,
                    pointers,
                },
            })
        }
    }

    impl Key {
        pub fn read(env: &mut Env<'_>, event: &JObject<'_>) -> Result<Self> {
            Ok(Self {
                source: int(env, event, jni_str!("getSource"))?,
                action: int(env, event, jni_str!("getAction"))?,
                device_id: int(env, event, jni_str!("getDeviceId"))?,
                key_code: int(env, event, jni_str!("getKeyCode"))?,
                scan_code: int(env, event, jni_str!("getScanCode"))?,
                repeat_count: int(env, event, jni_str!("getRepeatCount"))?,
                event_time: time(env, event)?,
                flags: int(env, event, jni_str!("getFlags"))? as u32,
            })
        }
    }

    /// The controller sample of a joystick event, given to `decode_pad_axes`. A getter can
    /// throw, so no axis is delivered before all are read.
    pub(crate) fn pad(
        env: &mut Env<'_>,
        event: &JObject<'_>,
        connected: bool,
        mut input: impl FnMut(crate::Input) -> bool,
    ) -> Result<bool> {
        let source = int(env, event, jni_str!("getSource"))?;
        let device = int(env, event, jni_str!("getDeviceId"))?;
        let at_ns = time(env, event)? as u64;
        let mut failed = Ok(());
        let mut axes = Vec::new();
        crate::events::decode_pad_axes(
            source,
            connected,
            device,
            at_ns,
            |axis| {
                if failed.is_err() {
                    return f32::NAN;
                }
                env.call_method(
                    event,
                    jni_str!("getAxisValue"),
                    jni_sig!("(I)F"),
                    &[JValue::Int(axis)],
                )
                .and_then(|value| value.f())
                .unwrap_or_else(|error| {
                    failed = Err(error);
                    f32::NAN
                })
            },
            |axis| {
                axes.push(axis);
                true
            },
        );
        failed?;
        Ok(axes
            .into_iter()
            .fold(false, |accepted, axis| input(axis) | accepted))
    }
}

#[cfg(all(test, any(target_os = "linux", target_os = "macos")))]
#[path = "java_events/tests.rs"]
pub(crate) mod tests;

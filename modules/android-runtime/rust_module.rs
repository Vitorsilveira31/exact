//! The calls from `RustModule.kt` to an app's Rust provider (LLP 1172.008.003 D3). The build
//! compiles this file into the provider's own crate, whose lock belongs to the app, so it uses
//! only `std`.
#![allow(unexpected_cfgs)] // `exact_streams`, as in `module.rs`.
use super::module::{base64, Context, Fields, Json, Module, Service};
use std::{
    any::Any,
    ffi::{c_void, OsString},
    mem::transmute,
    os::unix::ffi::OsStringExt,
    panic::{catch_unwind, AssertUnwindSafe},
    path::PathBuf,
    ptr::null_mut,
    sync::{
        atomic::{AtomicBool, Ordering},
        Arc,
    },
};

/// Java's functions are in a table, each at the index that the JNI specification gives it.
pub type Env = *const *const *const c_void;
pub type Object = *mut c_void;

const GET_ARRAY_LENGTH: usize = 171;
const NEW_BYTE_ARRAY: usize = 176;
const GET_BYTE_ARRAY_REGION: usize = 200;
const SET_BYTE_ARRAY_REGION: usize = 208;
const GET_DIRECT_BUFFER_ADDRESS: usize = 230;

/// Precedes the arrays that cross beside a value, which has `@` and an index in the place of each.
/// No value starts with it. Without arrays, bytes are base64.
const ARRAYS: u8 = 0xfe;

struct Provider<P> {
    module: Module<P>,
    data_dir: PathBuf,
    #[cfg(exact_streams)]
    lines: super::native_stream::Lines,
}

pub unsafe fn open<P: Service + Default>(env: Env, folder: Object) -> i64 {
    let folder = OsString::from_vec(unsafe { bytes(env, folder) });
    let provider = Provider {
        module: Module::<P>::default(),
        data_dir: folder.into(),
        #[cfg(exact_streams)]
        lines: Default::default(),
    };
    Box::into_raw(Box::new(provider)) as i64
}

/// Null if the provider declined. `names` has the arguments of an operation in the order of the
/// plan's encoding, and `cancelled` is a byte of the call's own that `cancel` changes.
pub unsafe fn invoke<P: Service + Default>(
    env: Env,
    provider: i64,
    names: fn(&str) -> &'static [&'static str],
    operation: Object,
    arguments: Object,
    cancelled: Object,
) -> Object {
    let provider = unsafe { &mut *(provider as *mut Provider<P>) };
    let operation = unsafe { bytes(env, operation) };
    let operation = String::from_utf8_lossy(&operation);
    let arguments = unsafe { bytes(env, arguments) };
    let context = Context::new(&provider.data_dir, unsafe { flag(env, cancelled) });
    #[cfg(exact_streams)]
    let (context, arguments) = unsafe { provider.lines.start(context, &arguments) };
    let mut reader = Reader(&arguments, None);
    let fields = reader
        .arrays()
        .and_then(|()| reader.fields(names(&operation)));
    // The reply carries its bytes as the arguments do.
    let mut beside = reader.1.is_some().then(Vec::new);
    let result = provider.module.call(&context, &operation, fields);
    if let Some(panic) = provider.module.panic.take() {
        log(&operation, &*panic);
    }
    let mut reply = Vec::new();
    let written = result
        .ok()
        .and_then(|value| write(&value, &mut reply, &mut beside));
    match written {
        Some(()) => unsafe { array(env, &frame(beside, reply)) },
        None => null_mut(),
    }
}

/// Any thread can cancel a call, before it runs and while it does.
pub unsafe fn cancel(env: Env, cancelled: Object) {
    let cancelled = unsafe { flag(env, cancelled) };
    cancelled.store(true, Ordering::Release);
}

pub unsafe fn free<P>(provider: i64) {
    let provider = unsafe { Box::from_raw(provider as *mut Provider<P>) };
    #[cfg(exact_streams)]
    provider.lines.close();
    if let Err(panic) = catch_unwind(AssertUnwindSafe(|| drop(provider))) {
        log("drop", &*panic);
    }
}

/// Android discards the standard error, where Rust reports a panic with its line. The hook that
/// makes this report is one for the whole library, so it stays as the provider's crates set it.
#[cfg(target_os = "android")]
fn log(call: &str, panic: &(dyn Any + Send)) {
    use std::ffi::{c_char, CString};
    #[link(name = "log")]
    unsafe extern "C" {
        fn __android_log_write(priority: i32, tag: *const c_char, text: *const c_char) -> i32;
    }
    let text = panic.downcast_ref::<&str>().copied();
    let text = text.or_else(|| panic.downcast_ref::<String>().map(String::as_str));
    let text = text.unwrap_or("no text");
    let text = format!("{call} panicked in {}: {text}", env!("CARGO_CRATE_NAME"));
    let text = CString::new(text.replace('\0', " ")).unwrap_or_default();
    unsafe { __android_log_write(6, b"Exact\0".as_ptr().cast(), text.as_ptr()) };
}

#[cfg(not(target_os = "android"))]
fn log(_: &str, _: &(dyn Any + Send)) {}

/// Java allocates the byte, which is zero, and leaves it to Rust.
unsafe fn flag<'a>(env: Env, cancelled: Object) -> &'a AtomicBool {
    unsafe {
        let address = *(*env).add(GET_DIRECT_BUFFER_ADDRESS);
        let address: extern "system" fn(Env, Object) -> *const AtomicBool = transmute(address);
        &*address(env, cancelled)
    }
}

unsafe fn bytes(env: Env, array: Object) -> Vec<u8> {
    unsafe {
        let length = *(*env).add(GET_ARRAY_LENGTH);
        let length: extern "system" fn(Env, Object) -> i32 = transmute(length);
        let copy = *(*env).add(GET_BYTE_ARRAY_REGION);
        let copy: extern "system" fn(Env, Object, i32, i32, *mut u8) = transmute(copy);
        let length = length(env, array);
        let mut bytes = vec![0; length as usize];
        copy(env, array, 0, length, bytes.as_mut_ptr());
        bytes
    }
}

/// Null, with a Java exception, if there is no room for the array.
pub(super) unsafe fn array(env: Env, bytes: &[u8]) -> Object {
    unsafe {
        let new = *(*env).add(NEW_BYTE_ARRAY);
        let new: extern "system" fn(Env, i32) -> Object = transmute(new);
        let fill = *(*env).add(SET_BYTE_ARRAY_REGION);
        let fill: extern "system" fn(Env, Object, i32, i32, *const u8) = transmute(fill);
        let length = bytes.len().min(i32::MAX as usize) as i32;
        let array = new(env, length);
        if !array.is_null() {
            fill(env, array, 0, length, bytes.as_ptr());
        }
        array
    }
}

fn frame(arrays: Option<Vec<Arc<Vec<u8>>>>, value: Vec<u8>) -> Vec<u8> {
    let Some(arrays) = arrays else {
        return value;
    };
    let size = arrays.iter().map(|bytes| 4 + bytes.len()).sum::<usize>();
    let mut out = Vec::with_capacity(5 + size + value.len());
    out.push(ARRAYS);
    out.extend((arrays.len() as u32).to_le_bytes());
    for bytes in arrays {
        out.extend((bytes.len() as u32).to_le_bytes());
        out.extend(bytes.iter());
    }
    out.extend(value);
    out
}

/// Reads the plan's encoding of the arguments: a list that is empty or holds one record, and any
/// arrays before it.
struct Reader<'a>(&'a [u8], Option<Vec<Arc<Vec<u8>>>>);

impl Reader<'_> {
    fn arrays(&mut self) -> Option<()> {
        let Some(rest) = self.0.strip_prefix(&[ARRAYS]) else {
            return Some(());
        };
        self.0 = rest;
        let count = self.length()?;
        let arrays = (0..count).map(|_| self.sized().map(|bytes| bytes.to_vec().into()));
        self.1 = Some(arrays.collect::<Option<_>>()?);
        Some(())
    }

    fn sized(&mut self) -> Option<&[u8]> {
        let length = self.length()?;
        let (taken, rest) = self.0.split_at_checked(length)?;
        self.0 = rest;
        Some(taken)
    }

    fn fields(&mut self, names: &[&str]) -> Option<Fields> {
        let mut fields = Fields::new();
        self.count(6, usize::from(!names.is_empty()))?;
        if !names.is_empty() {
            self.count(7, names.len())?;
        }
        for name in names {
            let value = self.scalar()?;
            fields.insert(name.to_string(), value);
        }
        self.0.is_empty().then_some(fields)
    }

    fn take<const N: usize>(&mut self) -> Option<[u8; N]> {
        let (taken, rest) = self.0.split_first_chunk()?;
        self.0 = rest;
        Some(*taken)
    }

    fn length(&mut self) -> Option<usize> {
        self.take().map(|bytes| u32::from_le_bytes(bytes) as usize)
    }

    fn count(&mut self, tag: u8, count: usize) -> Option<()> {
        (self.take()? == [tag] && self.length()? == count).then_some(())
    }

    fn array(&self, place: &str) -> Option<Arc<Vec<u8>>> {
        let index: usize = place.strip_prefix('@')?.parse().ok()?;
        self.1.as_ref()?.get(index).cloned()
    }

    fn scalar(&mut self) -> Option<Json> {
        Some(match self.take()? {
            [0] => Json::Number(f64::from_le_bytes(self.take()?)),
            [1] => Json::Bool(self.take()? != [0]),
            [2] => {
                let text = String::from_utf8(self.sized()?.to_vec()).ok()?;
                match self.array(&text) {
                    Some(bytes) => Json::Bytes(bytes, text),
                    None => Json::String(text),
                }
            }
            _ => return None,
        })
    }
}

/// Writes the plan's encoding of a value, and its bytes to `beside` if that takes them. An infinite
/// number and NaN have no encoding.
pub(super) fn write(
    value: &Json,
    out: &mut Vec<u8>,
    beside: &mut Option<Vec<Arc<Vec<u8>>>>,
) -> Option<()> {
    let count = |out: &mut Vec<u8>, tag: u8, count: usize| {
        out.push(tag);
        out.extend((count as u32).to_le_bytes());
    };
    match value {
        Json::Number(value) => {
            value.is_finite().then_some(())?;
            out.push(0);
            out.extend(value.to_le_bytes());
        }
        Json::Bool(value) => out.extend([1, u8::from(*value)]),
        Json::String(value) => {
            count(out, 2, value.len());
            out.extend(value.as_bytes());
        }
        Json::Bytes(bytes, _) => {
            let text = match beside {
                Some(arrays) => {
                    arrays.push(bytes.clone());
                    format!("@{}", arrays.len() - 1)
                }
                None => base64(bytes),
            };
            count(out, 2, text.len());
            out.extend(text.as_bytes());
        }
        Json::Null => out.push(3),
        Json::Option(None) => out.push(4),
        Json::Option(Some(value)) => {
            out.push(5);
            write(value, out, beside)?;
        }
        Json::List(items) => {
            count(out, 6, items.len());
            for item in items {
                write(item, out, beside)?;
            }
        }
        Json::Object(fields) => {
            count(out, 7, fields.len());
            for value in fields.values() {
                write(value, out, beside)?;
            }
        }
    }
    Some(())
}

//! `exactBodyFrom`: a request body that is an app file, or a part of it, which the transport
//! reads while it sends (LLP 1185.002 D4). Only [`read`] leads to the code that checks and opens
//! a file, so an app whose transport does not name it links none of that code.
use crate::capsec::js_str;
use crate::capsec_carriers::{CarrierError, ExactHttpCarrier};
use exact_grants::{AppFilePart, HttpMethod};
use ibex_value::Value;
use ibex_vm::object::get_prop_result;
use ibex_vm::Vm;
use std::borrow::Cow;
use std::fs::File;
use std::ops::Range;
use std::sync::atomic::{AtomicU64, Ordering::Relaxed};
use std::sync::Arc;

/// The bytes a request sends.
#[derive(Debug)]
pub enum RequestBody {
    Bytes(Vec<u8>),
    File(Upload),
}

impl From<Vec<u8>> for RequestBody {
    fn from(bytes: Vec<u8>) -> Self {
        Self::Bytes(bytes)
    }
}

/// Reads the option of a call that has one, given the call's method.
pub type Read = fn(&mut Vm, Value, &str) -> Result<Upload, Value>;

type Open = fn(&ExactHttpCarrier, &str, Upload, u64) -> Result<Option<Arc<FilePart>>, CarrierError>;

/// A file part a call has named, before the host opens the file.
#[derive(Debug)]
pub struct Upload {
    pub(crate) part: AppFilePart,
    pub progress: Arc<Progress>,
    pub(crate) open: Open,
}

impl Upload {
    pub fn new(part: AppFilePart) -> Result<Self, CarrierError> {
        match part.refusal() {
            Some(why) => Err(CarrierError::InvalidInput(why)),
            None => Ok(Self {
                part,
                progress: Default::default(),
                open: ExactHttpCarrier::open,
            }),
        }
    }
}

/// An open file and the bytes of it to send. Read by position: each hop starts at `start`.
#[derive(Debug)]
pub struct FilePart {
    pub file: File,
    pub start: u64,
    /// Never zero: a transport sends an empty part as an empty body.
    pub len: u64,
    pub progress: Arc<Progress>,
}

/// An open file and the bytes of it that an `app:/` path names. A host can keep several app files
/// in one.
pub type AppFile = (File, Range<u64>);

/// All of `file`.
pub fn whole(file: File) -> Result<AppFile, String> {
    let size = file.metadata().map_err(|e| e.to_string())?.len();
    Ok((file, 0..size))
}

/// How much of a file part has gone out. The transport records it, any thread reads it.
#[derive(Debug, Default)]
pub struct Progress {
    sent: AtomicU64,
    total: AtomicU64,
}

impl Progress {
    /// The part has `total` bytes.
    pub fn begin(&self, total: u64) {
        self.total.store(total, Relaxed);
    }

    /// The bytes of the part this hop has sent so far.
    pub fn record(&self, sent: u64) {
        self.sent.store(sent, Relaxed);
    }

    /// The bytes sent and the length of the part, once the file is open.
    pub fn read(&self) -> Option<(u64, u64)> {
        let total = self.total.load(Relaxed);
        (total > 0).then(|| (self.sent.load(Relaxed), total))
    }
}

/// The [`Read`] of a transport that sends files. It reads the option's fields once.
pub fn read(vm: &mut Vm, option: Value, method: &str) -> Result<Upload, Value> {
    if let Some(HttpMethod::Get | HttpMethod::Head) = HttpMethod::parse(method) {
        return Err(vm.make_type_error("fetch: a GET or HEAD request cannot have a body"));
    }
    let part = file_part(vm, option)?;
    Upload::new(part).map_err(|refused| refused.into_js_error(vm))
}

fn file_part(vm: &mut Vm, option: Value) -> Result<AppFilePart, Value> {
    if let Some(path) = js_str(vm, option) {
        return Ok(AppFilePart::whole(path));
    }
    let expected = "exactBodyFrom must be an app:/ path or { path, start, end }";
    if !option.is_object() {
        return Err(vm.make_type_error(expected));
    }
    let mut scope = vm.root_scope();
    let option = scope.root(option).index();
    let vm = scope.vm();
    let field = |vm: &mut Vm, name: &str| {
        let atom = vm.roots.atoms.intern(name);
        get_prop_result(vm, vm.root_at(option), atom, None)
    };
    let path = field(vm, "path")?;
    let Some(path) = js_str(vm, path).map(Cow::into_owned) else {
        return Err(vm.make_type_error(expected));
    };
    let start = field(vm, "start")?;
    let start = byte_offset(vm, "start", start)?.unwrap_or(0);
    let end = field(vm, "end")?;
    let end = byte_offset(vm, "end", end)?;
    Ok(AppFilePart { path, start, end })
}

fn byte_offset(vm: &mut Vm, name: &str, value: Value) -> Result<Option<u64>, Value> {
    const MAX_SAFE_INTEGER: f64 = 9_007_199_254_740_991.0;
    if value.is_undefined() {
        return Ok(None);
    }
    match value.as_f64() {
        Some(n) if n.fract() == 0.0 && (0.0..=MAX_SAFE_INTEGER).contains(&n) => Ok(Some(n as u64)),
        _ => {
            let shown = crate::one_line(&vm.inspect_thrown(value).summary);
            Err(vm.make_type_error(&format!(
                "exactBodyFrom: {name} must be a whole number of bytes, not {shown}"
            )))
        }
    }
}

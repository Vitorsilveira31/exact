//! `exactBodyTo`: the body of a 2xx reply, which the carrier writes to an app file as it arrives
//! (LLP 1185.002 D4). Only [`read`] leads to the code that writes a file, so an app whose
//! transport does not name it links none of that code.
use crate::capsec::js_str;
use crate::capsec_carriers::{CarrierError, ExactHttpCarrier, Save};
use exact_grants::HttpMethod;
use ibex_value::Value;
use ibex_vm::Vm;
use std::borrow::Cow;

pub(crate) const NO_REPLY_FILES: &str =
    "exactBodyTo: this host cannot write a reply to an app file. Read `body` here";

/// A file that takes the place of an app file once it is whole. Dropped before that, it is gone
/// and the app file is as it was.
pub trait StagedFile {
    fn write(&mut self, bytes: &[u8]) -> Result<(), String>;
    fn publish(self: Box<Self>) -> Result<(), String>;
}

/// The app file that took a reply's body, and its size.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Written {
    pub path: String,
    pub bytes: u64,
}

/// Reads the option of a call that has one, given the call's method.
pub type Read = fn(&mut Vm, Value, &str) -> Result<Download, Value>;

type Stage = for<'a> fn(&'a ExactHttpCarrier, &str, String, u64) -> Result<Save<'a>, CarrierError>;

/// The app file a call has named, before the host starts to write.
#[derive(Debug)]
pub struct Download {
    pub(crate) path: String,
    pub(crate) stage: Stage,
}

impl Download {
    pub fn new(path: impl Into<String>) -> Result<Self, CarrierError> {
        let path = path.into();
        match exact_grants::app_path_refusal("exactBodyTo", &path) {
            Some(why) => Err(CarrierError::InvalidInput(why)),
            None => Ok(Self {
                path,
                stage: ExactHttpCarrier::stage,
            }),
        }
    }
}

/// The [`Read`] of a transport that writes files.
pub fn read(vm: &mut Vm, option: Value, method: &str) -> Result<Download, Value> {
    if HttpMethod::parse(method) == Some(HttpMethod::Head) {
        return Err(vm.make_type_error("exactBodyTo: a HEAD reply has no body to write"));
    }
    let Some(path) = js_str(vm, option).map(Cow::into_owned) else {
        return Err(vm.make_type_error("exactBodyTo must be an app:/ path"));
    };
    Download::new(path).map_err(|refused| refused.into_js_error(vm))
}

/// Start the file that replaces `name`, for a host whose app keeps `app:/data/` in `folder`.
#[cfg(feature = "reply-files")]
pub fn stage(folder: &std::path::Path, name: &str) -> Result<Box<dyn StagedFile>, String> {
    struct Staged(exact_fs::Staged);
    impl StagedFile for Staged {
        fn write(&mut self, bytes: &[u8]) -> Result<(), String> {
            self.0.write_all(bytes).map_err(|e| e.to_string())
        }
        fn publish(self: Box<Self>) -> Result<(), String> {
            self.0.publish().map_err(|e| e.to_string())
        }
    }
    if !name.starts_with("app:/data/") {
        return Err("write a reply below app:/data/".into());
    }
    let file = exact_fs::stage_data_file(folder, name).map_err(|e| e.to_string())?;
    Ok(Box::new(Staged(file)))
}

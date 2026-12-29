//! What a host gives an app's Rust provider (LLP 1172.008.003 D3). The build compiles this file
//! into the provider's own crate, whose lock belongs to the app, so it uses only `std`.
#![allow(unexpected_cfgs)] // The build sets the names that start with `exact_`.
use std::{
    any::Any,
    collections::BTreeMap,
    panic::{catch_unwind, AssertUnwindSafe},
    path::Path,
    sync::atomic::{AtomicBool, Ordering},
};

#[path = "later.rs"]
pub(super) mod later;

/// The end of a call in a program that takes its answer later.
pub(super) trait Program: Sync {
    fn reply(&self) -> Result<Box<dyn later::Reply>, String>;
}

pub struct Context<'a> {
    #[cfg_attr(exact_web, allow(dead_code))]
    data_dir: &'a Path,
    cancelled: &'a AtomicBool,
    program: Option<&'a dyn Program>,
    #[cfg(exact_streams)]
    pub(super) output: Option<std::sync::Arc<dyn super::stream::Output>>,
    #[cfg(exact_app_window)]
    window: Option<super::interface::Window>,
}

impl<'a> Context<'a> {
    pub(super) fn new(data_dir: &'a Path, cancelled: &'a AtomicBool) -> Self {
        Self {
            data_dir,
            cancelled,
            program: None,
            #[cfg(exact_streams)]
            output: None,
            #[cfg(exact_app_window)]
            window: None,
        }
    }

    pub(super) fn in_program(self, program: &'a dyn Program) -> Self {
        let program = Some(program);
        Self { program, ..self }
    }

    #[cfg(exact_app_window)]
    pub(super) fn in_window(self, window: Option<super::interface::Window>) -> Self {
        Self { window, ..self }
    }

    /// The `HWND` of the window that shows the page, for a dialog or a picker that needs an owner.
    #[cfg(exact_app_window)]
    pub fn app_window(&self) -> Option<*mut std::ffi::c_void> {
        self.window
            .map(|window| window())
            .filter(|window| !window.is_null())
    }

    /// The generated adapter passes it to the function that opens a stream.
    #[cfg(exact_streams)]
    pub(super) fn sender<T>(&self) -> Result<super::stream::Sender<T>, String> {
        let output = self.output.clone().ok_or("this call opens no stream")?;
        Ok(super::stream::Sender::new(output))
    }

    /// The package owns this directory. Merely resolving the path creates no files. The web has no
    /// files, so a provider that needs them does not compile there.
    #[cfg(not(exact_web))]
    pub fn data_dir(&self) -> Result<&Path, String> {
        if self.data_dir.as_os_str().is_empty() {
            return Err("this session has no folder for the app's data".into());
        }
        Ok(self.data_dir)
    }

    pub fn cancelled(&self) -> bool {
        self.cancelled.load(Ordering::Acquire)
    }

    /// Answer this call with what `work` returns. On macOS, Linux and Windows `work` runs
    /// on its own thread. Return this result at once so the next call can run. Other hosts
    /// wait for `work` here. It gets a function that says whether the call was cancelled.
    pub fn later<T: Into<Json>>(
        &self,
        work: impl FnOnce(&dyn Fn() -> bool) -> Result<T, String> + Send + 'static,
    ) -> Result<T, String> {
        #[cfg(exact_streams)]
        if self.output.is_some() {
            return Err("this call has no later answer to give".into());
        }
        match self.program {
            Some(program) => later::answer(program.reply()?, work),
            None => later::guarded(|| work(&|| self.cancelled())),
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum Json {
    Null,
    Bool(bool),
    Number(f64),
    String(String),
    /// Bytes, and the text that an encoding has in their place. In a field without bytes, that text
    /// is the app's own.
    Bytes(std::sync::Arc<Vec<u8>>, String),
    /// JSON has the value itself or null. The encoding of the plan tells an absent value from `()`.
    Option(Option<Box<Json>>),
    List(Vec<Json>),
    Object(Fields),
}

pub type Fields = BTreeMap<String, Json>;

/// The generated adapter converts fields to the provider's own argument type.
pub trait Service: Send {
    fn invoke(
        &mut self,
        context: &Context,
        operation: &str,
        fields: &Fields,
    ) -> Result<Json, String>;
}

/// One session's provider. The first call makes it.
#[derive(Default)]
pub struct Module<P> {
    provider: Option<P>,
    retired: bool,
    /// The panic that retired the provider, for a host that logs it.
    pub panic: Option<Box<dyn Any + Send>>,
}

impl<P: Service + Default> Module<P> {
    /// A panic fails this call and every later one. `fields` is empty when they cannot be read.
    pub fn call(
        &mut self,
        context: &Context,
        operation: &str,
        fields: Option<Fields>,
    ) -> Result<Json, String> {
        if self.retired || context.cancelled() {
            return Err("provider retired".into());
        }
        let provider = &mut self.provider;
        let call = AssertUnwindSafe(|| {
            let fields = fields.ok_or("invalid module arguments")?;
            let provider = provider.get_or_insert_with(P::default);
            provider.invoke(context, operation, &fields)
        });
        catch_unwind(call).unwrap_or_else(|panic| {
            self.retired = true;
            self.panic = Some(panic);
            Err("provider panicked".into())
        })
    }
}

impl Json {
    pub fn as_bool(&self) -> Option<bool> {
        match self {
            Json::Bool(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_f64(&self) -> Option<f64> {
        match self {
            Json::Number(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_str(&self) -> Option<&str> {
        match self {
            Json::String(text) | Json::Bytes(_, text) => Some(text),
            _ => None,
        }
    }

    pub fn as_array(&self) -> Option<&[Json]> {
        match self {
            Json::List(items) => Some(items),
            _ => None,
        }
    }

    pub fn is_null(&self) -> bool {
        matches!(self, Json::Null)
    }
}

impl From<()> for Json {
    fn from((): ()) -> Self {
        Json::Null
    }
}

impl From<bool> for Json {
    fn from(value: bool) -> Self {
        Json::Bool(value)
    }
}

impl From<f64> for Json {
    fn from(value: f64) -> Self {
        Json::Number(value)
    }
}

impl From<String> for Json {
    fn from(value: String) -> Self {
        Json::String(value)
    }
}

impl<T: Into<Json>> From<Option<T>> for Json {
    fn from(value: Option<T>) -> Self {
        Json::Option(value.map(|value| Box::new(value.into())))
    }
}

impl<T: Into<Json>> From<Vec<T>> for Json {
    fn from(items: Vec<T>) -> Self {
        Json::List(items.into_iter().map(Into::into).collect())
    }
}

const BASE64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// The six bits of each base64 character, and 64 for every other byte.
const SIX_BITS: [u8; 256] = {
    let mut table = [64; 256];
    let mut index = 0;
    while index < 64 {
        table[BASE64[index as usize] as usize] = index;
        index += 1;
    }
    table
};

impl Json {
    /// The bytes themselves, or those that a plan's text holds. None if it is not their only
    /// base64 form.
    pub fn to_bytes(&self) -> Option<Vec<u8>> {
        if let Json::Bytes(bytes, _) = self {
            return Some(bytes.to_vec());
        }
        let text = self.as_str()?;
        let digits = text.strip_suffix("==").or_else(|| text.strip_suffix('='));
        let digits = digits.unwrap_or(text).as_bytes();
        if text.len() % 4 != 0 {
            return None;
        }
        let mut bytes = Vec::with_capacity(text.len() / 4 * 3);
        for digits in digits.chunks(4) {
            let mut block = 0;
            for &digit in digits {
                let bits = SIX_BITS[usize::from(digit)];
                if bits == 64 {
                    return None;
                }
                block = block << 6 | u32::from(bits);
            }
            block <<= 6 * (4 - digits.len());
            let [_, block @ ..] = block.to_be_bytes();
            let (whole, rest) = block.split_at(digits.len() - 1);
            if rest.iter().any(|&byte| byte != 0) {
                return None;
            }
            bytes.extend_from_slice(whole);
        }
        Some(bytes)
    }
}

impl From<Vec<u8>> for Json {
    fn from(bytes: Vec<u8>) -> Self {
        Json::Bytes(bytes.into(), String::new())
    }
}

/// The text of bytes in a plan, which has none of its own.
#[allow(dead_code)] // Only an encoding that carries text calls it.
pub(super) fn base64(bytes: &[u8]) -> String {
    let mut text = String::with_capacity(bytes.len().div_ceil(3) * 4);
    for bytes in bytes.chunks(3) {
        let mut block = [0; 4];
        block[1..=bytes.len()].copy_from_slice(bytes);
        let block = u32::from_be_bytes(block);
        for digit in 0..4 {
            let bits = block >> (18 - 6 * digit) & 63;
            let padding = digit > bytes.len();
            text.push(if padding {
                '='
            } else {
                BASE64[bits as usize].into()
            });
        }
    }
    text
}

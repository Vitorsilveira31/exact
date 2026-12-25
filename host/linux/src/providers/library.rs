//! A provider that the build compiled into a library of its own (LLP 1172.008.003 D3).
use super::{Context, Fields, Json, Package, Service};
use interface::{Call, Interface, Text, VERSION};
use std::{
    ffi::{c_void, CStr},
    path::{Path, PathBuf},
    sync::Arc,
};

const ENTRY: &CStr = c"exact_module";
type Entry = unsafe extern "C" fn() -> *const Interface;

#[path = "../../../../modules/rust-runtime/interface.rs"]
mod interface;
#[cfg(test)]
mod tests;

impl Package {
    /// `file` is beside the program. No other folder can supply it.
    pub fn library(bytes: &[u8], file: &str, build: u64) -> Result<Self, String> {
        let program = std::env::current_exe().map_err(|e| e.to_string())?;
        let path = program.with_file_name(file);
        Self::linked(bytes, move || Box::new(Library::new(path, build)))
    }
}

struct Library {
    path: PathBuf,
    build: u64,
    module: Option<Module>,
}

impl Library {
    fn new(path: PathBuf, build: u64) -> Self {
        Self {
            path,
            build,
            module: None,
        }
    }
}

impl Service for Library {
    fn invoke(
        &mut self,
        context: &Context,
        operation: &str,
        args: &Fields,
    ) -> Result<Json, String> {
        if self.module.is_none() {
            let entry = entry(&self.path).map_err(|reason| {
                format!(
                    "{} did not load. Install the app again. ({reason})",
                    self.path.display()
                )
            })?;
            // SAFETY: this is the entry of a module's library.
            let module = unsafe { Module::open(entry(), self.build) };
            let refused = || {
                format!(
                    "{} belongs to another build of the app. Open the app again, or install it again.",
                    self.path.display()
                )
            };
            self.module = Some(module.ok_or_else(refused)?);
        }
        let module = self.module.as_mut().ok_or("the module is not open")?;
        module.call(context, operation, args)
    }
}

/// The provider in the library, which stays loaded: its threads can outlive the session.
struct Module {
    interface: &'static Interface,
    provider: *mut c_void,
}

// SAFETY: the provider is `Send`, and one thread at a time has the module.
unsafe impl Send for Module {}

impl Module {
    /// None if the library is not of this `build`.
    ///
    /// # Safety
    /// `interface` leads to the interface of a library, in any version.
    unsafe fn open(interface: *const Interface, build: u64) -> Option<Self> {
        unsafe {
            if interface.is_null()
                || (&raw const (*interface).version).read() != VERSION
                || (*interface).build != build
            {
                return None;
            }
            let interface = &*interface;
            let provider = (interface.open)();
            Some(Self {
                interface,
                provider,
            })
        }
    }

    fn call(&mut self, context: &Context, operation: &str, args: &Fields) -> Result<Json, String> {
        let fields = serde_json::to_string(args).map_err(|e| e.to_string())?;
        let folder = match context.data_dir() {
            Ok(folder) => folder
                .to_str()
                .ok_or("a module needs a UTF-8 path to the app's data")?,
            Err(_) => "",
        };
        let mut answer: Option<Result<String, String>> = None;
        let call = Call {
            operation: Text::new(operation),
            fields: Text::new(&fields),
            folder: Text::new(folder),
            cancelled: Arc::as_ptr(&context.cancelled),
            owner: (&raw mut answer).cast(),
            reply,
        };
        // SAFETY: everything in `call` lives until the function returns.
        unsafe { (self.interface.call)(self.provider, &call) };
        let text = answer.ok_or("the module gave no answer")??;
        serde_json::from_str(&text).map_err(|e| e.to_string())
    }
}

impl Drop for Module {
    fn drop(&mut self) {
        // SAFETY: `open` made the provider, and no call runs.
        unsafe { (self.interface.close)(self.provider) }
    }
}

/// # Safety
/// `owner` and `text` are those of the call that runs.
unsafe extern "C" fn reply(owner: *mut c_void, answered: bool, text: Text) {
    unsafe {
        let text = text.get().to_owned();
        let answer = if answered { Ok(text) } else { Err(text) };
        *owner.cast::<Option<Result<String, String>>>() = Some(answer);
    }
}

/// Load the library at `path`, which has a folder, so the system searches no other.
#[cfg(unix)]
fn entry(path: &Path) -> Result<Entry, String> {
    use std::ffi::{c_char, c_int, CString};
    unsafe extern "C" {
        fn dlopen(file: *const c_char, flags: c_int) -> *mut c_void;
        fn dlsym(library: *mut c_void, name: *const c_char) -> *mut c_void;
        fn dlerror() -> *const c_char;
    }
    const RTLD_NOW: c_int = 2;
    const RTLD_LOCAL: c_int = if cfg!(target_os = "macos") { 4 } else { 0 };
    let file = CString::new(path.as_os_str().as_encoded_bytes()).map_err(|e| e.to_string())?;
    // SAFETY: `ENTRY` has this type in every library that the build makes.
    unsafe {
        let library = dlopen(file.as_ptr(), RTLD_NOW | RTLD_LOCAL);
        let entry = match library.is_null() {
            true => library,
            false => dlsym(library, ENTRY.as_ptr()),
        };
        if entry.is_null() {
            let reason = dlerror();
            return Err(match reason.is_null() {
                true => "the system gave no reason".into(),
                false => CStr::from_ptr(reason).to_string_lossy().into(),
            });
        }
        Ok(std::mem::transmute::<*mut c_void, Entry>(entry))
    }
}

/// Load the library at `path`, which is absolute. Windows looks for what the library itself needs
/// among its own DLLs alone.
#[cfg(windows)]
fn entry(path: &Path) -> Result<Entry, String> {
    use std::{ffi::c_char, io::Error, os::windows::ffi::OsStrExt};
    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn LoadLibraryExW(file: *const u16, reserved: *mut c_void, flags: u32) -> *mut c_void;
        fn GetProcAddress(library: *mut c_void, name: *const c_char) -> *mut c_void;
    }
    const LOAD_LIBRARY_SEARCH_SYSTEM32: u32 = 0x800;
    let file: Vec<u16> = path.as_os_str().encode_wide().chain([0]).collect();
    // SAFETY: `ENTRY` has this type in every library that the build makes.
    unsafe {
        let library = LoadLibraryExW(
            file.as_ptr(),
            std::ptr::null_mut(),
            LOAD_LIBRARY_SEARCH_SYSTEM32,
        );
        let entry = match library.is_null() {
            true => library,
            false => GetProcAddress(library, ENTRY.as_ptr()),
        };
        if entry.is_null() {
            return Err(Error::last_os_error().to_string());
        }
        Ok(std::mem::transmute::<*mut c_void, Entry>(entry))
    }
}

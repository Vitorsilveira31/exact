//! What the program of an app with native modules links (LLP 1271.008).
use crate::{App, Plan, Standard};
pub use exact_windows::modules::{Context, Fields, Json, Package, Sender, Service};
use exact_windows::modules::{Services, SessionGrants, Target};
/// The app's own window, and the shape that its page keeps.
#[cfg(windows)]
pub use exact_windows::{app_window, hold_shape, shaped};
pub use exact_windows_api::Runner;
use std::path::PathBuf;
/// The app's own window or null, for a provider in a library of its own.
#[cfg(windows)]
pub extern "C" fn window() -> *mut std::ffi::c_void {
    app_window().unwrap_or(std::ptr::null_mut())
}
/// The Win32 calls that a provider can make.
#[cfg(windows)]
pub use windows_sys;

/// Add `packages` to the page that this program was built for. Each package keeps
/// its files in a folder of its own under `folder`.
pub fn link(
    identity: &'static str,
    packages: fn() -> Result<Vec<Package>, String>,
    folder: impl FnOnce(&App) -> Option<PathBuf>,
) -> impl FnOnce(&App, &Plan, &mut Standard) -> Result<(), String> {
    move |app, plan, page| {
        if app.providers.as_deref() != Some(identity) {
            return Err(
                "app.exact was built with other native modules. Build the app again.".into(),
            );
        }
        let mut grants = SessionGrants::default();
        for grant in &app.grants {
            grants.allow_capability(grant);
        }
        let folder = folder(app);
        if let Some(artwork) = &mut page.artwork {
            std::sync::Arc::make_mut(artwork).folder = folder.clone();
        }
        let services = Services::start(
            plan,
            packages()?,
            grants,
            folder.as_deref(),
            Target::Windows,
        )?;
        page.modules = Some(services);
        Ok(())
    }
}

/// Whether the person works in a window of `process`.
#[cfg(windows)]
pub fn foreground(process: u32) -> bool {
    use windows_sys::Win32::UI::WindowsAndMessaging::{
        GetForegroundWindow, GetWindowThreadProcessId,
    };
    let mut owner = 0;
    unsafe { GetWindowThreadProcessId(GetForegroundWindow(), &mut owner) };
    owner == process
}

/// There is no window here.
#[cfg(not(windows))]
pub fn foreground(_: u32) -> bool {
    false
}

/// Check the app library against the digest the build put in this program.
#[cfg(feature = "surfaces")]
fn verify_surface(file: &std::path::Path, digest: [u8; 32]) -> Result<std::fs::File, String> {
    use sha2::{Digest, Sha256};
    let mut options = std::fs::File::options();
    options.read(true);
    // Keep the verified file open without sharing writes or deletion until the last worker exits.
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        options.share_mode(1);
    }
    let mut library = options
        .open(file)
        .map_err(|e| format!("surface.dll: {e}"))?;
    let mut hash = Sha256::new();
    std::io::copy(&mut library, &mut hash).map_err(|e| e.to_string())?;
    if hash.finalize()[..] != digest {
        return Err("surface.dll belongs to another build. Build the app again.".into());
    }
    Ok(library)
}

/// The entry of the program that the build generates.
pub fn main(
    runner: Runner,
    identity: &'static str,
    packages: fn() -> Result<Vec<Package>, String>,
    #[cfg(feature = "surfaces")] digest: [u8; 32],
) {
    #[cfg(windows)]
    let folder = |app: &App| crate::folder(app).ok();
    #[cfg(not(windows))]
    let folder = |_: &App| None;
    let load = link(identity, packages, folder);
    crate::start(runner, move |app, plan, page| {
        #[cfg(feature = "surfaces")]
        {
            let file = std::env::current_exe()
                .map_err(|e| e.to_string())?
                .with_file_name("surface.dll");
            page.surface = Some(verify_surface(&file, digest)?.into());
        }
        load(app, plan, page)
    });
}

#[cfg(feature = "surfaces")]
#[test]
fn verify_surface_requires_the_library_of_this_build() {
    use sha2::{Digest, Sha256};
    let folder = tempfile::tempdir().unwrap();
    let file = folder.path().join("surface.dll");
    let digest = Sha256::digest(b"this build").into();
    assert!(verify_surface(&file, digest)
        .unwrap_err()
        .contains("surface.dll"));
    std::fs::write(&file, b"this build").unwrap();
    drop(verify_surface(&file, digest).unwrap());
    std::fs::write(&file, b"that build").unwrap();
    assert!(verify_surface(&file, digest)
        .unwrap_err()
        .contains("another build"));
}

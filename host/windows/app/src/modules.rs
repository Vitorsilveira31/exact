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
    link_page(identity, move |_| packages(), folder)
}

fn link_page(
    identity: &'static str,
    packages: impl FnOnce(&Standard) -> Result<Vec<Package>, String>,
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
            packages(page)?,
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

/// Check the library without loading it or running any of the app's code.
fn verify_library(file: &std::path::Path, digest: [u8; 32]) -> Result<std::fs::File, String> {
    use sha2::{Digest, Sha256};
    let name = file.file_name().unwrap_or_default().to_string_lossy();
    let mut options = std::fs::File::options();
    options.read(true);
    // Keep the verified file open without sharing writes or deletion until the last worker exits.
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        options.share_mode(1);
    }
    let mut library = options.open(file).map_err(|e| format!("{name}: {e}"))?;
    let mut hash = Sha256::new();
    std::io::copy(&mut library, &mut hash).map_err(|e| e.to_string())?;
    if hash.finalize()[..] != digest {
        return Err(format!(
            "{name} belongs to another build. Build the app again."
        ));
    }
    Ok(library)
}

fn verify_libraries(
    program: &std::path::Path,
    libraries: &[(&str, [u8; 32])],
) -> Result<(), String> {
    for (name, digest) in libraries {
        verify_library(&program.with_file_name(name), *digest)?;
    }
    Ok(())
}

/// The entry of the program that the build generates.
pub fn main(
    runner: Runner,
    identity: &'static str,
    packages: fn() -> Result<Vec<Package>, String>,
    libraries: &[(&str, [u8; 32])],
    #[cfg(feature = "surfaces")] digest: [u8; 32],
    #[cfg(feature = "clipboard-image")] clipboard: &'static [u8],
) {
    #[cfg(windows)]
    let folder = |app: &App| crate::folder(app).ok();
    #[cfg(not(windows))]
    let folder = |_: &App| None;
    #[cfg(all(feature = "clipboard-image", windows))]
    let load = link_page(
        identity,
        move |page| {
            let mut linked = packages()?;
            let art = page.artwork.clone().ok_or("missing clipboard pictures")?;
            linked.push(Package::linked(clipboard, move || {
                Box::new(exact_windows::clipboard::Pictures(art))
            })?);
            Ok(linked)
        },
        folder,
    );
    #[cfg(not(all(feature = "clipboard-image", windows)))]
    let load = link(identity, packages, folder);
    crate::start(runner, move |request, app, plan, page| {
        if request == crate::Request::Verify && !libraries.is_empty() {
            let program = std::env::current_exe().map_err(|e| e.to_string())?;
            verify_libraries(&program, libraries)?;
        }
        #[cfg(feature = "surfaces")]
        {
            let file = std::env::current_exe()
                .map_err(|e| e.to_string())?
                .with_file_name("surface.dll");
            page.surface = Some(verify_library(&file, digest)?.into());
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
    assert!(verify_library(&file, digest)
        .unwrap_err()
        .contains("surface.dll"));
    std::fs::write(&file, b"this build").unwrap();
    drop(verify_library(&file, digest).unwrap());
    std::fs::write(&file, b"that build").unwrap();
    assert!(verify_library(&file, digest)
        .unwrap_err()
        .contains("another build"));
}

#[test]
fn seeded_verification_requires_every_rust_library_from_this_build() {
    use sha2::{Digest, Sha256};
    let folder = tempfile::tempdir().unwrap();
    let program = folder.path().join("Meter.exe");
    let files = [
        ("exact_module_first.dll", Sha256::digest(b"first").into()),
        ("exact_module_meter.dll", Sha256::digest(b"meter").into()),
    ];
    std::fs::write(folder.path().join(files[0].0), b"first").unwrap();
    let meter = folder.path().join(files[1].0);
    let failure = || verify_libraries(&program, &files).unwrap_err();
    assert!(failure().contains("exact_module_meter.dll"));
    std::fs::write(&meter, b"other").unwrap();
    assert!(failure().contains("another build"));
    std::fs::write(&meter, b"meter").unwrap();
    verify_libraries(&program, &files).unwrap();
}

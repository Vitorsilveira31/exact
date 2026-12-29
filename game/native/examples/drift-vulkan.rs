//! Drift on the Vulkan screen with its baked bundle beside the executable.
//! Build with `--no-default-features` for the Vulkan executor alone.

#[cfg(any(target_os = "linux", target_os = "windows"))]
fn main() -> std::process::ExitCode {
    baked::main()
}

/// On other systems, name the example that runs there.
#[cfg(not(any(target_os = "linux", target_os = "windows")))]
fn main() -> std::process::ExitCode {
    eprintln!("the Vulkan screen runs on Linux and Windows; fix: run --example drift");
    std::process::ExitCode::FAILURE
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[path = "support/bundle.rs"]
mod bundle;

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[path = "support/drift_baked.rs"]
mod baked;
#[cfg(any(target_os = "linux", target_os = "windows"))]
use exact_game_native::vulkan as screen;

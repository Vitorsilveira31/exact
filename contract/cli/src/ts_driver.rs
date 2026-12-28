use crate::{sources::name_error, CompileError};
use contract_syntax::Span;
use std::path::{Path, PathBuf};

/// The program that compiles an app's `app.ts` to bytecode, or the command that installs it.
pub fn ts_driver() -> Result<PathBuf, CompileError> {
    let directory = std::env::var_os("EXACT_TS_TOOLS_DIR")
        .filter(|dir| !dir.is_empty())
        .map(PathBuf::from)
        .or_else(|| {
            let cache = std::env::var_os("XDG_CACHE_HOME")
                .filter(|dir| !dir.is_empty())
                .map(PathBuf::from)
                .or_else(|| {
                    std::env::var_os("HOME")
                        .or_else(|| std::env::var_os("USERPROFILE"))
                        .map(|home| PathBuf::from(home).join(".cache"))
                })?;
            Some(cache.join("exact/ts-tools"))
        });
    let directory = directory.as_deref().unwrap_or(Path::new("<directory>"));
    directory
        .join("bin/exact-ts-build")
        .with_extension(std::env::consts::EXE_EXTENSION)
        .canonicalize()
        .ok()
        .filter(|path| path.is_file())
        .ok_or_else(|| {
            name_error(
                "contract-ts-tools-missing",
                format!(
                    "This build compiles app.ts with exact-ts-build, which is not installed. Run this from the clone: cargo install --locked --path js/ts-build --root \"{}\"",
                    directory.display()
                ),
                Span::default(),
            )
        })
}

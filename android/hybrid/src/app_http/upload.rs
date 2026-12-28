//! A request body that is an app file, or a part of it (LLP 1185.002 D4).
use super::{HttpClient, Step, PART};
use exact_core_engine::ibex_carrier::upload::{self, AppFile, FilePart};
use std::ffi::OsStr;
use std::fs::File;
use std::os::unix::{ffi::OsStrExt, fs::FileExt};

pub(super) const READ: upload::Read = upload::read;

/// The host finds the file inside the app's own folders.
pub(super) fn open(client: &HttpClient, path: &str) -> Result<AppFile, String> {
    let found = client(Step::File, 0, path.as_bytes()).ok_or("the app has no such file")?;
    upload::whole(File::open(OsStr::from_bytes(&found)).map_err(|e| e.to_string())?)
}

/// Hand the part over in pieces, until `write` reports that the request failed.
pub fn send(file: &FilePart, write: impl Fn(&[u8]) -> bool) -> Result<(), String> {
    let mut piece = vec![0; PART];
    let mut sent = 0;
    while sent < file.len {
        let size = (file.len - sent).min(PART as u64);
        let piece = &mut piece[..size as usize];
        (file.file.read_exact_at(piece, file.start + sent))
            .map_err(|e| format!("exactBodyFrom: the file ended before its part did: {e}"))?;
        if !write(piece) {
            break;
        }
        sent += size;
        file.progress.record(sent);
    }
    Ok(())
}

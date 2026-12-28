//! Writes an IPA, a ZIP of `Payload/<name>.app` (LLP 1242).
//!
//! Entry order, times, modes and compression depend only on the bundle, so every build host
//! writes the same bytes. Field order follows the ZIP specification (PKWARE APPNOTE 4.3).

use crate::fs_confined::{read_no_follow, sorted_entries};
use crate::StampError;
use exact_toolchain_api::macho::executable_bit;
use std::fs::{self, File};
use std::io::Write;
use std::path::Path;

const VERSION: u16 = 20;
const MADE_ON_UNIX: u16 = 3 << 8;
const UTF8_NAMES: u16 = 1 << 11;
const STORED: u16 = 0;
const DEFLATED: u16 = 8;
/// 1 January 1980, the earliest date the format can hold.
const DATE: u16 = 1 << 5 | 1;

fn failed(err: impl std::fmt::Display) -> StampError {
    StampError::new("stamp.archive", err.to_string())
}

fn field<T: TryFrom<usize>>(value: usize) -> Result<T, StampError> {
    T::try_from(value).map_err(|_| failed("Keep the app under 4 GB and 65,536 files for an IPA."))
}

pub(crate) fn write(bundle: &Path, output: &Path) -> Result<(), StampError> {
    let name = bundle.file_name().and_then(|name| name.to_str());
    let name = name.ok_or_else(|| failed("missing bundle name"))?;
    let mut zip = Zip {
        file: File::create_new(output).map_err(failed)?,
        offset: 0,
        entries: 0,
        directory: Vec::new(),
    };
    zip.entry("Payload/", 0o040755, &[])?;
    zip.folder(bundle, &format!("Payload/{name}/"))?;
    zip.finish()
}

struct Zip {
    file: File,
    offset: usize,
    entries: usize,
    directory: Vec<u8>,
}

impl Zip {
    fn folder(&mut self, dir: &Path, prefix: &str) -> Result<(), StampError> {
        self.entry(prefix, 0o040755, &[])?;
        for entry in sorted_entries(dir)? {
            let path = entry.path();
            let name = entry.file_name();
            let name = name
                .to_str()
                .ok_or_else(|| failed(format!("Rename `{}` in UTF-8.", path.display())))?;
            let name = format!("{prefix}{name}");
            let meta = fs::symlink_metadata(&path).map_err(failed)?;
            if meta.is_dir() {
                self.folder(&path, &format!("{name}/"))?;
            } else if meta.is_symlink() {
                let target = fs::read_link(&path).map_err(failed)?;
                let target = target.to_str().ok_or_else(|| failed("link target"))?;
                self.entry(&name, 0o120755, target.as_bytes())?;
            } else {
                let mode = if executable_bit(&meta) {
                    0o100755
                } else {
                    0o100644
                };
                self.entry(&name, mode, &read_no_follow(&path)?)?;
            }
        }
        Ok(())
    }

    fn entry(&mut self, name: &str, mode: u32, data: &[u8]) -> Result<(), StampError> {
        let packed = miniz_oxide::deflate::compress_to_vec(data, 6);
        let (method, body) = if packed.len() < data.len() {
            (DEFLATED, packed.as_slice())
        } else {
            (STORED, data)
        };
        // The local header and the central directory share these fields.
        let mut shared = Vec::new();
        for value in [VERSION, UTF8_NAMES, method, 0, DATE] {
            shared.extend(value.to_le_bytes());
        }
        for value in [
            crc32fast::hash(data),
            field(body.len())?,
            field(data.len())?,
        ] {
            shared.extend(value.to_le_bytes());
        }
        shared.extend(field::<u16>(name.len())?.to_le_bytes());
        shared.extend([0; 2]);

        let directory = &mut self.directory;
        directory.extend(b"PK\x01\x02");
        directory.extend((MADE_ON_UNIX | VERSION).to_le_bytes());
        directory.extend(&shared);
        directory.extend([0; 6]);
        directory.extend((mode << 16).to_le_bytes());
        directory.extend(field::<u32>(self.offset)?.to_le_bytes());
        directory.extend(name.as_bytes());

        self.entries += 1;
        self.put(&[b"PK\x03\x04", shared.as_slice(), name.as_bytes(), body].concat())
    }

    fn finish(mut self) -> Result<(), StampError> {
        let entries = field::<u16>(self.entries)?.to_le_bytes();
        let start = field::<u32>(self.offset)?.to_le_bytes();
        let directory = std::mem::take(&mut self.directory);
        let size = field::<u32>(directory.len())?.to_le_bytes();
        self.put(&directory)?;
        self.put(
            &[
                b"PK\x05\x06\0\0\0\0",
                entries.as_slice(),
                &entries,
                &size,
                &start,
                &[0; 2],
            ]
            .concat(),
        )
    }

    fn put(&mut self, bytes: &[u8]) -> Result<(), StampError> {
        self.offset += bytes.len();
        self.file.write_all(bytes).map_err(failed)
    }
}

#[cfg(all(test, unix))]
#[path = "ipa_tests.rs"]
mod tests;

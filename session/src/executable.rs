//! The program a session runs, compared with the one a client runs.
use std::fs::{File, Metadata};
use std::io::{self, BufRead, BufReader, Seek};
use std::path::Path;

pub(crate) struct Executable(File);

impl Executable {
    /// The file stays open because its path can come to name another program.
    pub(crate) fn running() -> io::Result<Self> {
        File::open(std::env::current_exe()?).map(Self)
    }

    /// Whether `path` holds this program. An identical copy does: a build or an installation
    /// can replace the file without changing it.
    pub(crate) fn is(&self, path: &Path) -> io::Result<bool> {
        let other = File::open(path)?;
        let (ours, theirs) = (self.0.metadata()?, other.metadata()?);
        if same_file(&ours, &theirs) {
            return Ok(true);
        }
        if ours.len() != theirs.len() {
            return Ok(false);
        }
        (&self.0).rewind()?;
        let (mut ours, mut theirs) = (BufReader::new(&self.0), BufReader::new(other));
        loop {
            let (a, b) = (ours.fill_buf()?, theirs.fill_buf()?);
            let read = a.len().min(b.len());
            if read == 0 {
                return Ok(a.len() == b.len());
            }
            if a[..read] != b[..read] {
                return Ok(false);
            }
            ours.consume(read);
            theirs.consume(read);
        }
    }
}

#[cfg(unix)]
fn same_file(a: &Metadata, b: &Metadata) -> bool {
    use std::os::unix::fs::MetadataExt;
    (a.dev(), a.ino()) == (b.dev(), b.ino())
}

#[cfg(not(unix))]
fn same_file(_: &Metadata, _: &Metadata) -> bool {
    false
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_replaced_path_is_the_same_program_only_with_the_same_bytes() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("exact");
        let program = vec![7; 20_000];
        let mut changed = program.clone();
        *changed.last_mut().unwrap() = 8;
        std::fs::write(&path, &program).unwrap();
        let running = Executable(File::open(&path).unwrap());
        assert!(running.is(&path).unwrap());
        let mut replaced = |bytes: &[u8]| {
            let fresh = dir.path().join("fresh");
            std::fs::write(&fresh, bytes).unwrap();
            std::fs::rename(&fresh, &path).unwrap();
            running.is(&path).unwrap()
        };
        assert!(!replaced(&changed));
        assert!(!replaced(&program[1..]));
        assert!(replaced(&program));
        assert!(
            replaced(&program),
            "a second comparison starts at the first byte"
        );
    }
}

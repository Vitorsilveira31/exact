use super::*;
use std::io::{Seek, SeekFrom, Write};
use windows::Win32::{Foundation::*, System::Com::*};

#[path = "../../src/win32/stream.rs"]
mod stream;

#[test]
fn seeded_large_track_keeps_the_selected_file_and_independent_cursors() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("Lake.mp4");
    let mut writer = std::fs::File::create(&path).unwrap();
    let offset = 19u64;
    writer.seek(SeekFrom::Start(offset)).unwrap();
    writer.write_all(b"lake").unwrap();
    let open = || stream::LocalTrack::open(&path, "video/mp4");
    assert!(open().is_err());
    drop(writer);
    let file = open().unwrap();
    assert_eq!(file.mime, "video/mp4");
    assert_eq!(file.size(), offset + 4);
    let write = || std::fs::OpenOptions::new().write(true).open(&path);
    assert!(write().is_err());
    let active = std::sync::Arc::new(());
    let a = file.stream(std::sync::Arc::downgrade(&active));
    let mut stat = STATSTG::default();
    let mut at = 0;
    let read = |s: &IStream| {
        let mut bytes = [0u8; 3];
        let mut read = 0;
        let hr = unsafe { s.Read(bytes.as_mut_ptr().cast(), 3, Some(&mut read)) };
        (hr, read, bytes)
    };
    unsafe {
        a.Stat(&mut stat, STATFLAG_DEFAULT).unwrap();
        assert!(stat.pwcsName.is_null());
        assert_eq!(stat.cbSize, offset + 4);
        assert!(a.Seek(-1, STREAM_SEEK_CUR, None).is_err());
        assert!(a.SetSize(0).is_err());
        a.Seek(-4, STREAM_SEEK_END, Some(&mut at)).unwrap();
        assert_eq!(at, offset);
        let b = a.Clone().unwrap();
        assert_eq!(read(&a), (S_OK, 3, *b"lak"));
        assert_eq!(read(&b), (S_OK, 3, *b"lak"));
        assert_eq!(read(&a), (S_FALSE, 1, *b"e\0\0"));
        assert_eq!(read(&a), (S_FALSE, 0, [0; 3]));
        let far = (1i64 << 32) + 19;
        b.Seek(far, STREAM_SEEK_SET, Some(&mut at)).unwrap();
        assert_eq!(at, far as u64);
        assert_eq!(read(&b), (S_FALSE, 0, [0; 3]));
        b.Seek(offset as i64, STREAM_SEEK_SET, None).unwrap();
        drop(active);
        assert_eq!(read(&b).0, STG_E_REVERTED);
    }
    drop(a);
    drop(file);
    assert!(write().is_ok());
}

#[test]
fn seeded_large_playlist_needs_consent_and_does_not_reopen_a_name() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("Lake.mp4");
    let other = dir.path().join("Intro.wav");
    std::fs::write(&other, b"abc").unwrap();
    std::fs::File::create(&path)
        .unwrap()
        .set_len(MAX_BYTES)
        .unwrap();
    let one = Playlist::choose(std::slice::from_ref(&path), || {
        panic!("prompt at the limit")
    })
    .unwrap()
    .unwrap();
    assert!(matches!(one.media(), Some(MediaFiles::Snapshots(_))));
    drop(one);
    let paths = [other.clone(), path.clone()];
    assert!(Playlist::choose(&paths, || false).unwrap().is_none());
    let queue = Playlist::choose(&paths, || true).unwrap().unwrap();
    assert_eq!(queue.rows.len(), 2);
    let exact_windows::MediaFiles::Selected(files) = queue.media().unwrap() else {
        panic!()
    };
    assert_eq!(files.len(), 2);
    assert!(!files.contains_key("Intro.wav"));
    assert!(std::fs::write(&other, b"change").is_err());
    std::fs::rename(&other, dir.path().join("held.wav")).unwrap();
    std::fs::write(&other, b"replacement").unwrap();
    assert_eq!(files[&queue.rows[0].0].size(), 3);
}

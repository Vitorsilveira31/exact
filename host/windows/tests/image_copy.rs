#![cfg(all(windows, feature = "clipboard-image"))]
//! The only test in this process owns a separate window station and clipboard.
#[path = "desktop/isolated.rs"]
mod isolated;

use exact_windows::{
    clipboard::{self, Pictures},
    Artwork,
};
use std::{cell::Cell, fs};
use windows::Win32::{
    Foundation::*,
    System::{
        DataExchange::*,
        Memory::*,
        Ole::{CF_DIB, CF_UNICODETEXT},
        StationsAndDesktops::*,
    },
    UI::WindowsAndMessaging::*,
};
use windows_core::{w, Owned, Result};

struct Restore(HWINSTA);

impl Drop for Restore {
    fn drop(&mut self) {
        unsafe { SetProcessWindowStation(self.0).unwrap() }
    }
}

#[test]
#[ignore = "requires a new noninteractive Windows window station"]
fn a_bitmap_keeps_row_and_channel_order_and_survives_a_bad_copy() -> Result<()> {
    let mut bytes = vec![];
    let mut png = png::Encoder::new(&mut bytes, 2, 2);
    png.set_color(png::ColorType::Rgba);
    png.write_header()
        .unwrap()
        .write_image_data(&[255, 0, 0, 255, 0, 0, 0, 128, 0, 0, 255, 255, 255, 0, 0, 0])
        .unwrap();
    unsafe {
        let name = windows_core::HSTRING::from(format!("ExactClipboard{}", std::process::id()));
        let rights = WINSTA_CREATEDESKTOP
            | WINSTA_ACCESSCLIPBOARD
            | WINSTA_ACCESSGLOBALATOMS
            | WINSTA_READATTRIBUTES;
        let station = Owned::new(CreateWindowStationW(
            &name,
            CWF_CREATE_ONLY,
            rights as u32,
            None,
        )?);
        let prior = Restore(GetProcessWindowStation()?);
        assert_ne!(*station, prior.0);
        SetProcessWindowStation(*station)?;
        let _desktop = isolated::enter()?;
        assert_eq!(GetProcessWindowStation()?, *station);
        let window = CreateWindowExW(
            Default::default(),
            w!("STATIC"),
            w!("Copy"),
            WS_POPUP,
            0,
            0,
            1,
            1,
            None,
            None,
            None,
            None,
        )?;
        let folder = tempfile::tempdir().unwrap();
        let mut art = Artwork::default();
        art.folder = Some(folder.path().to_owned());
        let asset = "assets/dots.png";
        art.pictures.insert(asset.into(), bytes.clone());
        let pictures = Pictures(art.into());
        let file = folder.path().join("dots.png");
        let data = "app:/data/dots.png";
        fs::write(&file, &bytes).unwrap();
        for source in [asset, "./assets/dots.png", data] {
            pictures.copy(window, source, || true).unwrap();
        }
        let sequence = GetClipboardSequenceNumber();
        fs::write(&file, &bytes[..20]).unwrap();
        assert!(pictures.copy(window, data, || true).is_err());
        fs::File::create(file)
            .unwrap()
            .set_len((64 << 20) + 1)
            .unwrap();
        assert_eq!(
            pictures.copy(window, data, || true).unwrap_err(),
            "PAYLOAD_TOO_LARGE"
        );
        assert_eq!(
            pictures
                .copy(window, "assets/missing.png", || true)
                .unwrap_err(),
            "UNREADABLE_SOURCE"
        );
        let active = Cell::new(true);
        assert!(pictures
            .copy(window, asset, || active.replace(false))
            .is_err());
        let active = Cell::new(true);
        assert!(pictures
            .copy(window, asset, || {
                if !active.replace(false) {
                    clipboard::lost_focus(window);
                }
                true
            })
            .is_err());
        assert_eq!(GetClipboardSequenceNumber(), sequence);
        OpenClipboard(Some(window))?;
        let block = HGLOBAL(GetClipboardData(CF_DIB.0.into())?.0);
        assert!(GlobalSize(block) >= 56);
        let raw = GlobalLock(block);
        assert!(!raw.is_null());
        let dib = std::slice::from_raw_parts(raw.cast::<u8>(), 56);
        assert_eq!(&dib[..8], &[40, 0, 0, 0, 2, 0, 0, 0]);
        assert_eq!(&dib[8..12], &(-2i32).to_le_bytes());
        assert_eq!(&dib[12..16], &[1, 0, 32, 0]);
        assert_eq!(
            &dib[40..],
            &[0, 0, 255, 0, 127, 127, 127, 0, 255, 0, 0, 0, 255, 255, 255, 0]
        );
        let _ = GlobalUnlock(block);
        CloseClipboard()?;
        let started = Cell::new(false);
        let newer = Cell::new(false);
        pictures
            .copy(window, asset, || {
                if started.replace(true) && !newer.replace(true) {
                    clipboard::write(window, ["newer"].into_iter()).unwrap();
                }
                true
            })
            .unwrap();
        assert!(IsClipboardFormatAvailable(CF_UNICODETEXT.0.into()).is_ok());
        DestroyWindow(window)?;
    }
    Ok(())
}

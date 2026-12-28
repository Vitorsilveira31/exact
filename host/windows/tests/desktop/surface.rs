//! EXACT_SURFACE_SAMPLES contains software and d3d folders, each with Meter and Terminals.
use super::*;
use windows::Win32::{
    Foundation::WAIT_OBJECT_0,
    Storage::Xps::{PrintWindow, PRINT_WINDOW_FLAGS, PW_CLIENTONLY},
    System::Threading::WaitForSingleObject,
};
use windows_sys::Win32::Graphics::Gdi::*;

fn printed(window: HWND) -> Option<Vec<u32>> {
    // SAFETY: The caller has verified the child's window on the private desktop.
    unsafe {
        let mut rect = RECT::default();
        assert_ne!(GetClientRect(window, &mut rect), 0);
        let (w, h) = (rect.right, rect.bottom);
        assert!(w > 0 && h > 0);
        let dc = CreateCompatibleDC(null_mut());
        assert!(!dc.is_null());
        let mut info = BITMAPINFO::default();
        info.bmiHeader.biSize = size_of::<BITMAPINFOHEADER>() as u32;
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        let mut bits = null_mut();
        let bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &mut bits, null_mut(), 0);
        assert!(!bitmap.is_null());
        let old = SelectObject(dc, bitmap);
        assert!(!old.is_null());
        bits.cast::<u32>().write_bytes(0, (w * h) as usize);
        let done = PrintWindow(
            windows::Win32::Foundation::HWND(window),
            windows::Win32::Graphics::Gdi::HDC(dc),
            PRINT_WINDOW_FLAGS(PW_RENDERFULLCONTENT | PW_CLIENTONLY.0),
        );
        let rows = (done.as_bool() && GdiFlush() != 0)
            .then(|| std::slice::from_raw_parts(bits.cast::<u32>(), (w * h) as usize).to_vec());
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        rows
    }
}

#[test]
#[ignore = "requires the packaged meter and terminal on Windows"]
fn seeded_a_surface_draws_on_a_private_desktop() -> windows_core::Result<()> {
    let root = std::path::PathBuf::from(std::env::var_os("EXACT_SURFACE_SAMPLES").unwrap());
    let desktop = isolated::enter()?;
    for renderer in ["software", "d3d"] {
        for app in ["Meter", "Terminals"] {
            let exe = root.join(renderer).join(app).join(format!("{app}.exe"));
            let data = tempfile::tempdir()?;
            let back = data.path().join("back.bgra");
            let vars = [
                ("LOCALAPPDATA", data.path().to_str().unwrap()),
                ("EXACT_TEST_BACK_BUFFER", back.to_str().unwrap()),
            ];
            // SAFETY: Only the child on this thread's private desktop receives messages.
            unsafe {
                let (process, pid) =
                    process::start_with(desktop.as_ref(), exe.to_str().unwrap(), "", Some(&vars))?;
                let own = || {
                    assert!(isolated::private(desktop.as_ref()).unwrap());
                    assert_ne!(
                        WaitForSingleObject(*process.0, 0),
                        WAIT_OBJECT_0,
                        "{app} exited"
                    );
                    find_window(pid)
                };
                let window = until(app, own);
                let counts = until(&format!("{renderer} {app} pixels"), || {
                    assert_eq!(own(), Some(window));
                    let pixels = if renderer == "software" {
                        printed(window)?
                    } else {
                        let bytes = std::fs::read(&back).ok()?;
                        bytes
                            .chunks_exact(4)
                            .map(|p| u32::from_le_bytes(p.try_into().unwrap()))
                            .collect()
                    };
                    let count = |rgb| pixels.iter().filter(|&&p| p & 0xffffff == rgb).count();
                    // The meter starts at 40%. The terminal starts with a full log.
                    let (base, ink) = if app == "Meter" {
                        (count(0xcccccc), count(0x28b45a))
                    } else {
                        (count(0x0d0d12), count(0xdedede) + count(0xff786e))
                    };
                    let filled = if app == "Meter" {
                        (ink * 5).abs_diff((base + ink) * 2) < (base + ink) / 10
                    } else {
                        ink > 50
                    };
                    (base > 1000 && filled).then_some((base, ink))
                });
                eprintln!("{renderer} {app} background and ink pixels {counts:?}");
                assert_eq!(own(), Some(window));
                assert_ne!(PostMessageW(window, WM_CLOSE, 0, 0), 0);
                assert_eq!(WaitForSingleObject(*process.0, 10000), WAIT_OBJECT_0);
            }
        }
    }
    Ok(())
}

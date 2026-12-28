use super::*;
use windows::Win32::Graphics::Gdi::*;

unsafe fn frame(window: &Window) -> RECT {
    let mut frame = RECT::default();
    GetWindowRect(window.hwnd, &mut frame).unwrap();
    frame
}

/// The app's answer to the frame that Windows proposes while a person drags the right edge.
unsafe fn dragged(window: &Window, by: i32) -> RECT {
    let mut proposed = frame(window);
    proposed.right += by;
    let (edge, place) = (WPARAM(WMSZ_RIGHT as usize), &raw mut proposed);
    SendMessageW(
        window.hwnd,
        WM_SIZING,
        Some(edge),
        Some(LPARAM(place as isize)),
    );
    proposed
}

/// The page of a frame, as wide as so many times its height.
unsafe fn ratio(window: &Window, frame: RECT) -> f64 {
    let (mut now, mut page) = (RECT::default(), RECT::default());
    GetWindowRect(window.hwnd, &mut now).unwrap();
    GetClientRect(window.hwnd, &mut page).unwrap();
    let width = frame.right - frame.left - (now.right - now.left - page.right);
    let height = frame.bottom - frame.top - (now.bottom - now.top - page.bottom);
    f64::from(width) / f64::from(height)
}

/// Maximizing makes a window the active one of its desktop, so it stays on the test's own.
unsafe fn maximize(desktop: &HSTRING, window: &Window) -> Result<()> {
    assert!(isolated::private(desktop)?, "not on the private desktop");
    let _ = ShowWindow(window.hwnd, SW_MAXIMIZE);
    Ok(())
}

/// Press a button whose call answers with a boolean.
unsafe fn answers(window: &Window, button: &str, expected: bool) -> Result<()> {
    window.press("Clear")?;
    window.shows("Nothing asked");
    window.press(button)?;
    window.shows(&format!("Answer {expected}"));
    Ok(())
}

/// Ask for the frame until it is the one expected.
#[track_caller]
unsafe fn stands(window: &Window, expected: &str) {
    until(expected, || {
        window.press("Ask").ok()?;
        window.find(expected)
    });
}

#[test]
#[ignore = "compiles a program with the exact.exe beside this test's programs"]
fn seeded_a_page_places_its_window_and_holds_its_shape() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        let window = Window::open_dev(desktop, program)?;
        let scale = f64::from(GetDpiForWindow(window.hwnd)) / 96.;
        answers(&window, "Dock", true)?;
        stands(&window, "Frame 40, 60, 500, 400");
        // The window has an invisible border of at most 8 units around what a person sees.
        let docked = frame(&window);
        let border = f64::from(docked.left) / scale - 40.;
        assert!((-9. ..=1.).contains(&border), "{docked:?} at {scale}");

        // A page can ask for any frame. The next call wins over a move that still runs.
        let mut info = MONITORINFO {
            cbSize: size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        let monitor = MonitorFromWindow(window.hwnd, MONITOR_DEFAULTTONEAREST);
        assert!(GetMonitorInfoW(monitor, &mut info).as_bool());
        window.press("Dock")?;
        window.press("Away")?;
        // The least page is 300 wide, and 200 units of the title bar show.
        let away = until("the window in the corner", || {
            let now = frame(&window);
            let shown = f64::from(info.rcWork.right - now.left) / scale;
            (199. ..=209.).contains(&shown).then_some(now)
        });
        assert!(f64::from(away.right - away.left) / scale >= 300.);
        assert!((away.top - info.rcWork.top).abs() <= 1);

        maximize(desktop, &window)?;
        answers(&window, "Flat", false)?;
        assert!(IsZoomed(window.hwnd).as_bool());
        answers(&window, "Dock", true)?;
        assert!(!IsZoomed(window.hwnd).as_bool());
        stands(&window, "Frame 40, 60, 500, 400");

        maximize(desktop, &window)?;
        answers(&window, "Hold", true)?;
        assert!(!IsZoomed(window.hwnd).as_bool());
        let now = frame(&window);
        let next = dragged(&window, 100);
        for frame in [now, next] {
            let shaped = ratio(&window, frame);
            assert!((shaped - 2.).abs() < 0.02, "{shaped}");
        }
        assert_eq!(
            (next.left, next.top, next.right),
            (now.left, now.top, now.right + 100)
        );
        // Any process can write to a window. The app takes no such ratio.
        let far = HANDLE((1000 << 16) as *mut _);
        SetPropW(window.hwnd, windows_core::w!("ExactShape"), Some(far))?;
        assert_eq!(dragged(&window, 100).bottom, now.bottom);
        answers(&window, "Hold", true)?;
        assert_ne!(dragged(&window, 100).bottom, now.bottom);
        answers(&window, "Let go", true)?;
        assert_eq!(dragged(&window, 100).bottom, now.bottom);

        let _ = ShowWindow(window.hwnd, SW_SHOWMINNOACTIVE);
        answers(&window, "Dock", false)?;
        assert!(IsIconic(window.hwnd).as_bool());
        window.close()
    }
    let id = format!("test.exact.bounds{}", std::process::id());
    let folder = tempfile::tempdir().unwrap();
    let root = folder.path();
    let size = serde_json::json!({
        "width": 640, "height": 480, "minWidth": 300, "minHeight": 200,
    });
    let manifest = serde_json::json!({
        "app": { "id": id, "name": "Bounds" },
        "host": { "windows": { "window": size } },
    });
    std::fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let (installed, said) = exact(root, "module install desktop-window");
    assert!(installed, "{said}");
    let page = include_str!("../fixtures/bounds.contract");
    std::fs::write(root.join("app.contract"), page).unwrap();
    let (built, said) = exact(root, "build windows");
    assert!(built, "{said}");
    let program = root.join("target/exact-windows/build/Bounds/Bounds.exe");
    operated(&program, &id, check)
}

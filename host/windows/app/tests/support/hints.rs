//! The fixture `hints` in the packaged program: hints in the tooltip of the system.
use super::*;
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromWindow, MONITORINFO, MONITOR_DEFAULTTONEAREST,
};

/// The tooltips that the thread of the app's own window shows. Windows names no other window here.
unsafe fn tips(window: &Window) -> Vec<HWND> {
    unsafe extern "system" fn keep(next: HWND, into: LPARAM) -> windows_core::BOOL {
        let mut class = [0; 32];
        let length = GetClassNameW(next, &mut class) as usize;
        if IsWindowVisible(next).as_bool()
            && String::from_utf16_lossy(&class[..length]) == "tooltips_class32"
        {
            (*(into.0 as *mut Vec<HWND>)).push(next);
        }
        true.into()
    }
    let mut process = 0;
    let thread = GetWindowThreadProcessId(window.hwnd, Some(&mut process));
    // Zero would ask about every thread of the desktop.
    assert!(thread != 0 && process == GetProcessId(*window.process.0));
    let mut tips = Vec::new();
    let _ = EnumThreadWindows(thread, Some(keep), LPARAM((&raw mut tips) as isize));
    tips
}

/// What the one tooltip says and where it is, once it is `there`.
#[track_caller]
unsafe fn tip(window: &Window, there: impl Fn(&RECT) -> bool) -> (String, RECT) {
    let mut seen = Vec::new();
    let found = soon(|| {
        let place = |tip: &HWND| {
            let mut at = RECT::default();
            GetWindowRect(*tip, &mut at).map(|()| at)
        };
        let tips = tips(window);
        seen = tips.iter().map(place).collect();
        let ([tip], [Ok(at)]) = (&tips[..], &seen[..]) else {
            return None;
        };
        assert_eq!(GetWindow(*tip, GW_OWNER).ok()?, window.hwnd);
        let element = window.client.ElementFromHandle(*tip).ok()?;
        there(at).then(|| (element.CurrentName().unwrap().to_string(), *at))
    });
    found.unwrap_or_else(|| panic!("no tooltip there: {seen:?}"))
}

unsafe fn gone(window: &Window) {
    until("no tooltip", || tips(window).is_empty().then_some(()));
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_the_keyboard_opens_a_hint_beside_its_button() -> Result<()> {
    const TAB: (usize, isize) = (0x09, 0x0f);
    const ESCAPE: (usize, isize) = (0x1b, 0x01);
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        let window = Window::open(desktop, program)?;
        let app = window.hwnd;
        let dpi = GetDpiForWindow(app) as i32;
        let gap = 4 * dpi / 96;
        let save = until("Save", || window.find("Save"));
        let save: IUIAutomationElement6 = save.cast()?;
        let text = save.CurrentFullDescription()?;
        assert_eq!(text, "Saves a copy of the draft");
        assert!(tips(&window).is_empty());

        let start = Instant::now();
        key(app, TAB)?;
        let button = area(&window, "Save");
        let below = |at: &RECT| (at.left, at.top) == (button.left, button.bottom + gap);
        let (text, first) = tip(&window, below);
        // app.json asks for 1500 ms.
        assert!(start.elapsed() > Duration::from_millis(1400));
        assert_eq!(text, "Saves a copy of the draft");
        // The tooltip takes no focus.
        until("the page to have the keyboard", || keyboard(&window));

        // It goes along with the window, and to the other side where there is no room.
        let mut screen = MONITORINFO {
            cbSize: size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        let monitor = MonitorFromWindow(app, MONITOR_DEFAULTTONEAREST);
        assert!(GetMonitorInfoW(monitor, &mut screen).as_bool());
        let mut outer = RECT::default();
        GetWindowRect(app, &mut outer)?;
        let bottom = screen.rcWork.bottom - (button.bottom - outer.top) - gap;
        let flags = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;
        SetWindowPos(app, None, outer.left, bottom, 0, 0, flags)?;
        let top = button.top - outer.top + bottom;
        tip(&window, |at| at.bottom == top - gap);
        SetWindowPos(app, None, outer.left, outer.top, 0, 0, flags)?;
        tip(&window, below);

        key(app, ESCAPE)?;
        gone(&window);
        key(app, TAB)?;
        let button = area(&window, "Send");
        let (text, second) = tip(&window, |at| at.left == button.right + gap);
        assert_eq!(
            text,
            "Sends the draft to everybody who can see this page\r\nand to nobody else"
        );
        // It is as wide as the page says, so the first text has several lines.
        let size = |at: RECT| (at.right - at.left, at.bottom - at.top);
        assert!(size(second).0 <= 160 * dpi / 96, "{second:?}");
        assert!(size(second).1 > 2 * size(first).1, "{first:?} {second:?}");
        // The tooltip ends with the window.
        window.close()
    }
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/hints");
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let program = env!("CARGO_BIN_EXE_exact-windows-standard");
    installed_from(&root, program, &source, Default::default(), check)
}

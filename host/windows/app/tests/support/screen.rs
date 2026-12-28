use super::*;
use windows::Win32::Graphics::Gdi::*;

const PAGE: &str = r#"type Window = { fullscreen: bool }
component App:
  state note = ""
  state heard = 0
  resource view = exactViewport() as shape Window
  action toggle:
    if view.fullscreen:
      exitFullscreen()
    else:
      requestFullscreen()
  action escape:
    heard = heard + 1
  action write(v: string):
    note = v
  view:
    column align-items="start":
      button "Toggle" -exact-menu="view" press=toggle
      button "Escape" aria-keyshortcuts="Escape" press=escape
      if view.fullscreen:
        button "More" -exact-menu="help" press=escape
      input value=note input=write aria-label="Note"
      text `Full ${view.fullscreen}`
      text `Heard ${heard}`
"#;

/// The window's rectangle, its frame, whether it is maximized, and its menus.
type State = ([i32; 4], u32, bool, i32);

unsafe fn state(hwnd: HWND) -> State {
    // The page can hear of a change while the window's thread still makes it.
    SendMessageW(hwnd, WM_NULL, None, None);
    let mut at = RECT::default();
    GetWindowRect(hwnd, &mut at).unwrap();
    (
        [at.left, at.top, at.right, at.bottom],
        GetWindowLongW(hwnd, GWL_STYLE) as u32 & WS_OVERLAPPEDWINDOW.0,
        IsZoomed(hwnd).as_bool(),
        GetMenuItemCount(Some(GetMenu(hwnd))).max(0),
    )
}

unsafe fn monitor(monitor: HMONITOR) -> [i32; 4] {
    let mut info = MONITORINFO {
        cbSize: size_of::<MONITORINFO>() as u32,
        ..Default::default()
    };
    assert!(GetMonitorInfoW(monitor, &mut info).as_bool());
    let r = info.rcMonitor;
    [r.left, r.top, r.right, r.bottom]
}

/// Every connected monitor.
unsafe fn monitors() -> Vec<[i32; 4]> {
    unsafe extern "system" fn add(
        found: HMONITOR,
        _: HDC,
        _: *mut RECT,
        list: LPARAM,
    ) -> windows_core::BOOL {
        // SAFETY: the call below lends the list for as long as Windows calls this.
        (*(list.0 as *mut Vec<[i32; 4]>)).push(monitor(found));
        true.into()
    }
    let mut list = Vec::new();
    let into = LPARAM(&raw mut list as isize);
    assert!(EnumDisplayMonitors(None, None, Some(add), into).as_bool());
    list
}

/// Post Escape to one window of the app. No other window can get it.
unsafe fn escape(to: HWND, held: bool) -> Result<()> {
    let down = LPARAM(1 | isize::from(held) << 30);
    PostMessageW(Some(to), WM_KEYDOWN, WPARAM(0x1b), down)
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_window_fills_its_monitor_and_comes_back() -> Result<()> {
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        let window = Window::open_dev(desktop, program)?;
        let hwnd = window.hwnd;
        let toggle = |full: bool| {
            window.press("Toggle").unwrap();
            window.shows(&format!("Full {full}"));
        };
        // The bar follows a little after the page.
        let returns = |to: State| {
            let back = soon(|| (state(hwnd) == to).then_some(()));
            assert!(back.is_some(), "{:?} instead of {to:?}", state(hwnd));
        };
        window.shows("Full false");
        for [left, top, right, bottom] in monitors() {
            let flags = SWP_NOZORDER | SWP_NOACTIVATE;
            SetWindowPos(hwnd, None, left + 40, top + 50, 600, 400, flags)?;
            let placed = state(hwnd);
            toggle(true);
            assert_eq!(state(hwnd), ([left, top, right, bottom], 0, false, 0));
            toggle(false);
            returns(placed);
        }

        let whole = monitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST));
        let covers = || {
            let now = state(hwnd);
            now.0 == whole && now.1 == 0 && now.3 == 0
        };
        // The field brings the Edit menu.
        let before = state(hwnd);
        assert!(
            before.1 != 0 && before.3 == 2 && before.0 != whole,
            "{before:?}"
        );

        toggle(true);
        assert!(covers(), "{:?}", state(hwnd));
        let mut page = RECT::default();
        GetClientRect(hwnd, &mut page)?;
        assert_eq!(
            [page.right, page.bottom],
            [whole[2] - whole[0], whole[3] - whole[1]]
        );
        // Another program or Windows proposes a place, and the displays change.
        let small = |flags| SetWindowPos(hwnd, None, 30, 40, 500, 300, SWP_NOACTIVATE | flags);
        small(SWP_NOZORDER)?;
        assert!(covers(), "another place was accepted");
        small(SWP_NOZORDER | SWP_NOSENDCHANGING)?;
        assert!(!covers());
        SendMessageW(hwnd, WM_DISPLAYCHANGE, None, None);
        assert!(covers(), "it does not follow the displays");

        // It returns from the taskbar to the whole monitor, wherever Windows puts it.
        let mut minimized = WINDOWPLACEMENT {
            length: size_of::<WINDOWPLACEMENT>() as u32,
            ..Default::default()
        };
        let _ = ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
        GetWindowPlacement(hwnd, &mut minimized)?;
        assert!(IsIconic(hwnd).as_bool());
        (minimized.rcNormalPosition.right, minimized.showCmd) = (
            minimized.rcNormalPosition.left + 500,
            SW_SHOWMINNOACTIVE.0 as u32,
        );
        SetWindowPlacement(hwnd, &minimized)?;
        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        assert!(covers(), "{:?}", state(hwnd));

        // Escape leaves from the field too, and the page does not hear that press.
        let editor = textarea::focus(&window)?;
        escape(editor, false)?;
        escape(editor, true)?;
        window.shows("Full false");
        returns(before);
        window.shows("Heard 0");
        escape(hwnd, false)?;
        window.shows("Heard 1");

        // A maximized window becomes maximized again.
        assert!(isolated::private(desktop)?, "not on the private desktop");
        let _ = ShowWindow(hwnd, SW_MAXIMIZE);
        let large = state(hwnd);
        assert!(large.2, "{large:?}");
        toggle(true);
        assert!(covers(), "{:?}", state(hwnd));
        toggle(false);
        returns(large);
        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        returns(before);

        // A minimized window stays so.
        let _ = ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
        window.press("Toggle")?;
        window.press("Escape")?;
        window.shows("Heard 2");
        // This key comes after what the app asked for.
        escape(hwnd, false)?;
        window.shows("Heard 3");
        assert!(IsIconic(hwnd).as_bool());
        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        window.shows("Full false");
        returns(before);

        // The next start does not begin in the full screen.
        toggle(true);
        window.close()?;
        let again = Window::open_dev(desktop, program)?;
        again.shows("Full false");
        assert_eq!(state(again.hwnd), before);
        again.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

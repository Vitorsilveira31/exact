//! Mouse messages to the window of the packaged program (LLP 1271.005 D12).
use super::*;

const PAGE: &str = r##"component App:
  state held = false
  state left = 0
  state top = 0
  state right = 0
  state bottom = 0
  state picked = "nothing"
  state ends = 0
  state presses = 0
  action start(e: PointerEvent):
    held = true
    left = e.offsetX
    top = e.offsetY
    right = e.offsetX
    bottom = e.offsetY
  action pull(e: PointerEvent):
    if held:
      right = e.offsetX
      bottom = e.offsetY
  action finish(e: PointerEvent):
    held = false
    picked = `${left},${top} to ${e.offsetX},${e.offsetY}`
    ends = ends + 1
  action go:
    presses = presses + 1
  view:
    column align-items="start":
      button press=go pointerdown=start pointermove=pull pointerup=finish aria-label="Area" position="relative" width=300 height=200:
        if held:
          box position="absolute" left=left top=top width=(right - left) height=(bottom - top) background-color="#3366ff"
      text `Picked ${picked}`
      text `Ends ${ends}, presses ${presses}`
"##;

/// Post a mouse message at a place in the area, in layout units.
unsafe fn mouse(window: &Window, message: u32, buttons: usize, x: i32, y: i32) -> Result<()> {
    let area = area(window, "Area");
    let mut origin = POINT::default();
    let _ = windows::Win32::Graphics::Gdi::ClientToScreen(window.hwnd, &mut origin);
    let dpi = GetDpiForWindow(window.hwnd) as i32;
    let at = |n: i32, edge: i32| (edge + n * dpi / 96) as u16 as isize;
    let point = at(y, area.top - origin.y) << 16 | at(x, area.left - origin.x);
    PostMessageW(Some(window.hwnd), message, WPARAM(buttons), LPARAM(point))
}

#[test]
#[ignore = "requires a signed-in Windows session for UI Automation"]
fn seeded_a_drag_selects_an_area_and_a_lost_mouse_ends_it_once() -> Result<()> {
    const HELD: usize = 1;
    unsafe fn check(desktop: &HSTRING, program: &Path) -> Result<()> {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        let window = Window::open_dev(desktop, program)?;
        window.shows("Ends 0, presses 0");
        // Every message is in the queue before the app reads the first moves.
        mouse(&window, WM_MOUSEMOVE, 0, 8, 8)?;
        mouse(&window, WM_LBUTTONDOWN, HELD, 16, 24)?;
        for step in 1..=20 {
            mouse(&window, WM_MOUSEMOVE, HELD, 16 + 8 * step, 24 + 4 * step)?;
        }
        // The release is outside the area.
        mouse(&window, WM_LBUTTONUP, 0, 400, 240)?;
        window.shows("Picked 16,24 to 400,240");
        window.shows("Ends 1, presses 0");

        mouse(&window, WM_LBUTTONDOWN, HELD, 16, 24)?;
        mouse(&window, WM_MOUSEMOVE, HELD, 80, 80)?;
        PostMessageW(Some(window.hwnd), WM_CANCELMODE, WPARAM(0), LPARAM(0))?;
        mouse(&window, WM_LBUTTONUP, 0, 96, 96)?;
        window.shows("Picked 16,24 to 80,80");
        window.shows("Ends 2, presses 0");

        mouse(&window, WM_LBUTTONDOWN, HELD, 40, 40)?;
        mouse(&window, WM_LBUTTONUP, 0, 40, 40)?;
        window.shows("Ends 3, presses 1");

        // A drag that returns is not a click, however many of its moves the app reads as one.
        mouse(&window, WM_LBUTTONDOWN, HELD, 40, 40)?;
        mouse(&window, WM_MOUSEMOVE, HELD, 80, 40)?;
        mouse(&window, WM_MOUSEMOVE, HELD, 40, 40)?;
        mouse(&window, WM_LBUTTONUP, 0, 40, 40)?;
        window.shows("Ends 4, presses 1");

        // No move came between this press and its distant release.
        mouse(&window, WM_LBUTTONDOWN, HELD, 40, 40)?;
        mouse(&window, WM_LBUTTONUP, 0, 80, 40)?;
        window.shows("Ends 5, presses 1");
        window.close()
    }
    packaged(env!("CARGO_BIN_EXE_exact-windows-standard"), PAGE, check)
}

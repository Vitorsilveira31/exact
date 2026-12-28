//! The number on a window that keeps the shape of its page (LLP 1271.008 D11). A module sets it
//! from its own thread, and no code of a module runs on the window's thread.
use super::*;
use crate::shape::{held, Edges, RIGHT};

const SHAPE: PCWSTR = w!("ExactShape");
/// A property is an integer, so the ratio is kept in steps.
const STEPS: f64 = 65536.;

/// The window of this process that shows its page.
pub fn app_window() -> Option<HWND> {
    window_of(std::process::id())
}

/// Keep the page of `window` at `ratio`, its width divided by its height, while a person drags an
/// edge. 0 lets go. The size of the window stays.
pub fn hold_shape(window: HWND, ratio: f64) {
    unsafe {
        match (ratio * STEPS) as isize {
            0 => drop(RemovePropW(window, SHAPE)),
            kept => drop(SetPropW(window, SHAPE, kept as HANDLE)),
        }
    }
}

/// The width and height of `window` with its page at `ratio`, as wide as it is if its display has
/// room for that. `None` if the display has no room for the shape.
pub fn shaped(window: HWND, ratio: f64) -> Option<[i32; 2]> {
    let mut info = MINMAXINFO::default();
    unsafe { SendMessageW(window, WM_GETMINMAXINFO, 0, &raw mut info as isize) };
    let (now, around, work) = unsafe { measure(window) }?;
    let [left, top, ..] = work;
    let size = [now[2] - now[0], now[3] - now[1]];
    let start = [left, top, left + size[0], top + size[1]];
    let least = [info.ptMinTrackSize.x, info.ptMinTrackSize.y];
    let [_, _, right, bottom] = shape(start, RIGHT, ratio, around, least, work)?;
    Some([right - left, bottom - top])
}

/// Correct the frame that `WM_SIZING` proposes.
pub(super) unsafe fn sizing(
    window: HWND,
    edge: usize,
    proposed: isize,
    least: (i32, i32),
) -> Option<isize> {
    let kept = GetPropW(window, SHAPE);
    if kept.is_null() {
        return None;
    }
    let (now, around, work) = measure(window)?;
    // A window that already reaches past the work area does not shrink at the first move.
    let room = [
        work[0].min(now[0]),
        work[1].min(now[1]),
        work[2].max(now[2]),
        work[3].max(now[3]),
    ];
    // SAFETY: Windows lends this rectangle for the duration of the message.
    let frame = &mut *(proposed as *mut RECT);
    let ratio = kept as isize as f64 / STEPS;
    let [left, top, right, bottom] = shape(edges(*frame), edge, ratio, around, least.into(), room)?;
    *frame = RECT {
        left,
        top,
        right,
        bottom,
    };
    Some(1)
}

/// Another process can set the property too, so a ratio that no page needs has no shape.
fn shape(
    frame: Edges,
    edge: usize,
    ratio: f64,
    around: [i32; 2],
    least: [i32; 2],
    room: Edges,
) -> Option<Edges> {
    let sane = (0.1..=10.).contains(&ratio) && (1..=8).contains(&edge);
    sane.then(|| held(frame, edge, ratio, around, least, room))?
}

fn edges(r: RECT) -> Edges {
    [r.left, r.top, r.right, r.bottom]
}

/// The frame of `window`, what it adds to the page, and the work area of its display.
unsafe fn measure(window: HWND) -> Option<(Edges, [i32; 2], Edges)> {
    let (mut now, mut page) = (RECT::default(), RECT::default());
    let mut info = MONITORINFO {
        cbSize: size_of::<MONITORINFO>() as u32,
        ..Default::default()
    };
    let monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    let read = GetWindowRect(window, &mut now) != 0
        && GetClientRect(window, &mut page) != 0
        && GetMonitorInfoW(monitor, &mut info) != 0;
    let around = [
        now.right - now.left - page.right,
        now.bottom - now.top - page.bottom,
    ];
    read.then(|| (edges(now), around, edges(info.rcWork)))
}

//! A window that fills its monitor without a frame (LLP 1271.005 D11).
use super::*;
use std::cell::Cell;

pub(super) struct Screen {
    /// F11 enters and leaves, for a program that offers nothing else.
    keys: bool,
    /// Where the window returns to, while it fills the monitor.
    saved: Cell<Option<WINDOWPLACEMENT>>,
}

const FRAME: SET_WINDOW_POS_FLAGS = SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED;

impl Screen {
    pub(super) fn new(keys: bool) -> Self {
        Self {
            keys,
            saved: Cell::new(None),
        }
    }

    pub(super) unsafe fn key(&self, port: &Port, key: u16, repeat: bool) -> bool {
        let busy = GetCapture() == port.hwnd || IsIconic(port.hwnd) != 0;
        if !self.keys || !matches!(key, VK_F11 | VK_ESCAPE) || busy {
            return false;
        }
        let full = self.saved.get().is_some();
        if !repeat && key == VK_ESCAPE && !full {
            return false;
        }
        if !repeat {
            self.show(port, !full);
        }
        true
    }

    /// Where the window was before it filled the monitor.
    #[cfg(feature = "resident")]
    pub(super) fn before(&self) -> Option<WINDOWPLACEMENT> {
        self.saved.get()
    }

    /// Fill the monitor, or go back. A hidden or minimized window stays as it is.
    pub(super) unsafe fn show(&self, port: &Port, full: bool) {
        let (hwnd, before) = (port.hwnd, self.saved.get());
        if full == before.is_some() || IsIconic(hwnd) != 0 || IsWindowVisible(hwnd) == 0 {
            return;
        }
        let Some(place) = before.or_else(|| placement(hwnd)) else {
            return;
        };
        if full {
            #[cfg(feature = "tray")]
            if let Some(bar) = &port.bar {
                bar.put_away(true);
            }
            self.saved.set(Some(place));
            if cover(hwnd) {
                return;
            }
        }
        // Without this the window would keep to its monitor.
        self.saved.set(None);
        if !restore(hwnd, &place) {
            return self.saved.set(Some(place));
        }
        #[cfg(feature = "resident")]
        port.targets.look.fill(None);
        #[cfg(feature = "tray")]
        if let Some(bar) = &port.bar {
            bar.put_away(false);
        }
    }

    /// Keep one whole monitor when Windows or another program proposes another place.
    #[cfg(feature = "resident")]
    pub(super) unsafe fn hold(&self, port: &Port, place: &mut WINDOWPOS) {
        const SAME: SET_WINDOW_POS_FLAGS = SWP_NOMOVE | SWP_NOSIZE;
        let (hwnd, mut at) = (port.hwnd, RECT::default());
        if self.saved.get().is_none()
            || place.flags & SAME == SAME
            || IsIconic(hwnd) != 0
            || GetWindowRect(hwnd, &mut at) == 0
        {
            return;
        }
        if place.flags & SWP_NOMOVE == 0 {
            OffsetRect(&mut at, place.x - at.left, place.y - at.top);
        }
        if place.flags & SWP_NOSIZE == 0 {
            (at.right, at.bottom) = (at.left + place.cx, at.top + place.cy);
        }
        if let Some(r) = bounds(MonitorFromRect(&at, MONITOR_DEFAULTTONEAREST)) {
            (place.x, place.y) = (r.left, r.top);
            (place.cx, place.cy) = (r.right - r.left, r.bottom - r.top);
            place.flags &= !SAME;
            let size = (place.cx as u32, place.cy as u32);
            port.targets.look.fill(Some(size));
        }
    }

    /// Fill the monitor again after the displays changed.
    #[cfg(feature = "resident")]
    pub(super) unsafe fn follow(&self, hwnd: HWND) {
        if self.saved.get().is_some() && IsIconic(hwnd) == 0 {
            cover(hwnd);
        }
    }
}

unsafe fn placement(hwnd: HWND) -> Option<WINDOWPLACEMENT> {
    let mut placement = WINDOWPLACEMENT {
        length: size_of::<WINDOWPLACEMENT>() as u32,
        ..Default::default()
    };
    (GetWindowPlacement(hwnd, &mut placement) != 0).then_some(placement)
}

unsafe fn bounds(monitor: HMONITOR) -> Option<RECT> {
    let mut info = MONITORINFO {
        cbSize: size_of::<MONITORINFO>() as u32,
        ..Default::default()
    };
    (GetMonitorInfoW(monitor, &mut info) != 0).then_some(info.rcMonitor)
}

unsafe fn cover(hwnd: HWND) -> bool {
    let Some(r) = bounds(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)) else {
        return false;
    };
    let style = GetWindowLongW(hwnd, GWL_STYLE) as u32;
    let (w, h) = (r.right - r.left, r.bottom - r.top);
    SetWindowLongW(hwnd, GWL_STYLE, (style & !WS_OVERLAPPEDWINDOW) as i32) != 0
        && SetWindowPos(hwnd, null_mut(), r.left, r.top, w, h, FRAME) != 0
}

unsafe fn restore(hwnd: HWND, placement: &WINDOWPLACEMENT) -> bool {
    // Placement uses workspace coordinates. Only the monitor bounds above
    // are in screen coordinates.
    let style = GetWindowLongW(hwnd, GWL_STYLE) as u32;
    let mut placement = *placement;
    if placement.showCmd == SW_SHOWNORMAL as u32 {
        // The person can be at work in another window.
        placement.showCmd = SW_SHOWNOACTIVATE as u32;
    }
    let still = FRAME | SWP_NOMOVE | SWP_NOSIZE;
    SetWindowLongW(hwnd, GWL_STYLE, (style | WS_OVERLAPPEDWINDOW) as i32) != 0
        && SetWindowPlacement(hwnd, &placement) != 0
        && SetWindowPos(hwnd, null_mut(), 0, 0, 0, 0, still) != 0
}

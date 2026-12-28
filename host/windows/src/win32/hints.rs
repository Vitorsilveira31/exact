//! The tooltip of the system that shows a hint (LLP 1271.005 D10).
//!
//! The engine's half, which says when and what, is `hints.rs`.
use super::*;
use crate::hints::Shown;
use std::{
    cell::RefCell,
    sync::{
        atomic::{AtomicBool, Ordering},
        Mutex,
    },
};
use windows_sys::Win32::{
    Graphics::Gdi::{
        ClientToScreen, CreateFontIndirectW, DeleteObject, GetMonitorInfoW, MonitorFromRect, HFONT,
        MONITORINFO, MONITOR_DEFAULTTONEAREST,
    },
    UI::Controls::{
        InitCommonControlsEx, SetWindowTheme, ICC_BAR_CLASSES, INITCOMMONCONTROLSEX,
        TOOLTIPS_CLASSW, TTF_ABSOLUTE, TTF_TRACK, TTF_TRANSPARENT, TTM_ADDTOOLW, TTM_GETBUBBLESIZE,
        TTM_SETMAXTIPWIDTH, TTM_TRACKACTIVATE, TTM_TRACKPOSITION, TTS_ALWAYSTIP, TTS_NOPREFIX,
        TTTOOLINFOW,
    },
};

/// The engine changed what the tooltip shows.
const SHOW: u32 = WM_APP + 52;

/// What the two threads tell each other.
#[derive(Default)]
pub(crate) struct Slot {
    shown: Mutex<Option<Shown>>,
    /// The pointer went where a finger or a pen touched.
    touch: AtomicBool,
}

/// Give the window the hint to show now.
pub(super) fn publish<C: crate::Sources>(
    handle: usize,
    display: &mut Display<C>,
    now: Duration,
    active: bool,
) -> Result<(), String> {
    let slot = display.view.targets.hint.clone();
    let shown = display.hint(now, active, !slot.touch.load(Ordering::Acquire));
    if std::mem::replace(&mut *slot.shown.lock().unwrap(), shown.clone()) == shown {
        return Ok(());
    }
    match unsafe { PostMessageW(handle as HWND, SHOW, 0, 0) } {
        0 => Err(error("posting a hint")),
        _ => Ok(()),
    }
}

/// The hint on the display, and the tooltip that shows it.
#[derive(Default)]
pub(super) struct Tooltip(RefCell<Option<(Shown, Tip)>>);

pub(super) unsafe fn handle(port: &Port, message: u32) {
    let slot = &port.targets.hint;
    match message {
        // The tooltip goes along with its button.
        SHOW | WM_MOVE => (),
        WM_MOUSEMOVE => {
            // Windows signs the pointer messages that it makes from a touch.
            let touch = GetMessageExtraInfo() as u32 & 0xffff_ff00 == 0xff51_5700;
            return slot.touch.store(touch, Ordering::Release);
        }
        // A tooltip that opens sends other messages here.
        _ => return,
    }
    let shown = slot.shown.lock().unwrap().clone();
    // A call to the tooltip can bring another message here, so nothing stays borrowed.
    let open = port.hint.0.take();
    let Some(next) = shown else {
        return;
    };
    let look = Look::now(port.hwnd, next.dark);
    let same = |(old, tip): &(Shown, Tip)| {
        (&old.text, old.width, tip.look) == (&next.text, next.width, look)
    };
    let tip = match open.filter(same) {
        Some((_, tip)) => tip,
        None => match Tip::new(port.hwnd, &next, look) {
            Some(tip) => tip,
            // The page works without the hint.
            None => return eprintln!("{}", error("a hint")),
        },
    };
    tip.place(&next);
    port.hint.0.replace(Some((next, tip)));
}

/// What a tooltip keeps from its beginning.
#[derive(Clone, Copy, PartialEq)]
struct Look {
    dpi: u32,
    dark: bool,
}

impl Look {
    unsafe fn now(owner: HWND, dark: bool) -> Self {
        Self {
            dpi: GetDpiForWindow(owner),
            dark: dark && !high_contrast(),
        }
    }
}

struct Tip {
    owner: HWND,
    window: HWND,
    font: HFONT,
    look: Look,
}

impl Drop for Tip {
    fn drop(&mut self) {
        unsafe {
            DestroyWindow(self.window);
            DeleteObject(self.font);
        }
    }
}

impl Tip {
    unsafe fn new(owner: HWND, hint: &Shown, look: Look) -> Option<Self> {
        InitCommonControlsEx(&INITCOMMONCONTROLSEX {
            dwSize: size_of::<INITCOMMONCONTROLSEX>() as u32,
            dwICC: ICC_BAR_CLASSES,
        });
        let window = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_NOACTIVATE,
            TOOLTIPS_CLASSW,
            null_mut(),
            WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            owner,
            null_mut(),
            GetModuleHandleW(null_mut()),
            null_mut(),
        );
        if window.is_null() {
            return None;
        }
        let mut metrics = NONCLIENTMETRICSW {
            cbSize: size_of::<NONCLIENTMETRICSW>() as u32,
            ..Default::default()
        };
        SystemParametersInfoForDpi(
            SPI_GETNONCLIENTMETRICS,
            metrics.cbSize,
            (&raw mut metrics).cast(),
            0,
            look.dpi,
        );
        let tip = Self {
            owner,
            window,
            font: CreateFontIndirectW(&metrics.lfStatusFont),
            look,
        };
        SendMessageW(window, WM_SETFONT, tip.font as WPARAM, 0);
        if look.dark {
            SetWindowTheme(window, windows_sys::w!("DarkMode_Explorer"), null_mut());
        }
        // The letters of this font can be a little wider than those that the page measured.
        let width = hint.width + hint.width / 10 + 1;
        SendMessageW(window, TTM_SETMAXTIPWIDTH, 0, width as LPARAM);
        let mut text: Vec<u16> = hint.text.encode_utf16().chain([0]).collect();
        let mut tool = tip.tool();
        tool.lpszText = text.as_mut_ptr();
        let added = SendMessageW(window, TTM_ADDTOOLW, 0, (&raw const tool) as LPARAM);
        (added != 0).then_some(tip)
    }

    /// The one button that this tooltip has.
    fn tool(&self) -> TTTOOLINFOW {
        TTTOOLINFOW {
            cbSize: size_of::<TTTOOLINFOW>() as u32,
            uFlags: TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT,
            hwnd: self.owner,
            ..Default::default()
        }
    }

    /// Show the tooltip on its side of the button, inside the monitor's work area.
    unsafe fn place(&self, hint: &Shown) {
        let tool = self.tool();
        let tool = (&raw const tool) as LPARAM;
        let mut at = POINT::default();
        ClientToScreen(self.owner, &mut at);
        // The gap lies between the two, and not along the button.
        let (dx, dy) = match hint.side.side() {
            3 | 4 => (hint.gap, 0),
            _ => (0, hint.gap),
        };
        let button = RECT {
            left: at.x + hint.opener.x - dx,
            top: at.y + hint.opener.y - dy,
            right: at.x + hint.opener.x + hint.opener.w + dx,
            bottom: at.y + hint.opener.y + hint.opener.h + dy,
        };
        let mut info = MONITORINFO {
            cbSize: size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        GetMonitorInfoW(
            MonitorFromRect(&button, MONITOR_DEFAULTTONEAREST),
            &mut info,
        );
        let work = info.rcWork;
        let around = [
            button.left - work.left,
            button.top - work.top,
            button.right - button.left,
            button.bottom - button.top,
        ];
        let room = [work.right - work.left, work.bottom - work.top].map(|n| n as u32);
        // A tooltip knows its exact size once it shows.
        for _ in 0..2 {
            let (x, y) = hint.side.place(around, self.size(tool), (room[0], room[1]));
            let (x, y) = (work.left + x, work.top + y);
            // One number holds both coordinates.
            let to = (y as u16 as usize) << 16 | x as u16 as usize;
            SendMessageW(self.window, TTM_TRACKPOSITION, 0, to as LPARAM);
            SendMessageW(self.window, TTM_TRACKACTIVATE, 1, tool);
        }
    }

    unsafe fn size(&self, tool: LPARAM) -> [i32; 2] {
        let mut now = RECT::default();
        if IsWindowVisible(self.window) != 0 && GetWindowRect(self.window, &mut now) != 0 {
            return [now.right - now.left, now.bottom - now.top];
        }
        let size = SendMessageW(self.window, TTM_GETBUBBLESIZE, 0, tool);
        [size as u16 as i32, (size >> 16) as u16 as i32]
    }
}

//! A picker row and the checks that keep capture on the chosen window.
pub struct Window<H> {
    pub hwnd: H,
    pub thread: u32,
    pub process: u32,
    pub title: Vec<u16>,
}

impl<H: PartialEq> Window<H> {
    pub fn matches(&self, current: &Self) -> bool {
        self.hwnd == current.hwnd
            && self.thread == current.thread
            && self.process == current.process
    }
}

pub fn interruption(window_open: bool, device_ok: bool) -> Option<&'static str> {
    if !device_ok {
        Some("failed")
    } else if !window_open {
        Some("window-closed")
    } else {
        None
    }
}

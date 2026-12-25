use windows::Win32::{
    Foundation::*,
    UI::{Input::KeyboardAndMouse::*, WindowsAndMessaging::*},
};

/// Give a window of this thread the messages of one key. No key goes down for anybody else.
pub(crate) fn send(hwnd: HWND, key: KEYBDINPUT) {
    let post = |message, w: u16, l| unsafe {
        PostMessageW(Some(hwnd), message, WPARAM(w.into()), LPARAM(l)).unwrap();
    };
    assert_eq!(unsafe { GetFocus() }, hwnd);
    if key.dwFlags.contains(KEYEVENTF_UNICODE) {
        return post(WM_CHAR, key.wScan, 1);
    }
    let scan = unsafe { MapVirtualKeyW(key.wVk.0.into(), MAPVK_VK_TO_VSC) };
    let once = (scan as isize) << 16 | 1;
    post(WM_KEYDOWN, key.wVk.0, once);
    // It was down, and it goes up.
    post(WM_KEYUP, key.wVk.0, once | 0xc000_0000);
}

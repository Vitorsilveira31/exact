use windows::{
    core::{w, Result},
    Win32::{
        Foundation::*,
        Graphics::Gdi::UpdateWindow,
        System::Com::*,
        UI::{Input::KeyboardAndMouse::SetFocus, WindowsAndMessaging::*},
    },
};

#[path = "../desktop/isolated.rs"]
pub(crate) mod isolated;

pub(crate) struct Window(
    pub(crate) HWND,
    #[allow(dead_code)] pub(crate) Option<isolated::Restore>,
);
impl Drop for Window {
    fn drop(&mut self) {
        unsafe {
            let _ = DestroyWindow(self.0);
            CoUninitialize();
        }
    }
}

pub(crate) fn refuse_signed_in_desktop() -> Result<()> {
    assert!(isolated::entered()?, "not on a private desktop");
    Ok(())
}

/// Open a window that the signed-in person never sees and that takes no focus from them.
pub(crate) fn window() -> Result<Window> {
    let desktop = match isolated::entered()? {
        true => None,
        false => Some(isolated::enter()?),
    };
    refuse_signed_in_desktop()?;
    unsafe {
        CoInitializeEx(None, COINIT_APARTMENTTHREADED).ok()?;
        match CreateWindowExW(
            WINDOW_EX_STYLE::default(),
            w!("STATIC"),
            w!("Exact note"),
            WS_OVERLAPPEDWINDOW,
            40,
            40,
            540,
            180,
            None,
            None,
            None,
            None,
        ) {
            Ok(hwnd) => Ok(Window(hwnd, desktop)),
            Err(error) => {
                CoUninitialize();
                Err(error)
            }
        }
    }
}

pub(crate) fn show(hwnd: HWND) -> Result<()> {
    unsafe {
        let _ = ShowWindow(hwnd, SW_SHOWNORMAL);
        let _ = SetForegroundWindow(hwnd);
        let _ = SetFocus(Some(hwnd));
        UpdateWindow(hwnd).ok()?;
    }
    Ok(())
}

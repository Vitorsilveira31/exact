use windows_sys::Win32::UI::WindowsAndMessaging::*;

pub(super) struct Popup(pub(super) HMENU);

impl Popup {
    pub(super) fn new() -> Option<Self> {
        let raw = unsafe { CreatePopupMenu() };
        (!raw.is_null()).then_some(Self(raw))
    }

    pub(super) fn add(&self, id: usize, name: &str, flags: MENU_ITEM_FLAGS) -> Option<()> {
        let text: Vec<_> = name.replace('&', "&&").encode_utf16().chain([0]).collect();
        (unsafe { AppendMenuW(self.0, flags, id, text.as_ptr()) } != 0).then_some(())
    }

    #[cfg(any(feature = "shortcut-menu", feature = "controls"))]
    pub(super) fn build(actions: &[(String, bool)]) -> Option<Self> {
        let menu = Self::new()?;
        for (index, (name, enabled)) in actions.iter().enumerate() {
            menu.add(index + 1, name, if *enabled { 0 } else { MF_GRAYED })?;
        }
        Some(menu)
    }
}

impl Drop for Popup {
    fn drop(&mut self) {
        unsafe {
            DestroyMenu(self.0);
        }
    }
}

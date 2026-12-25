//! Reserve one Print Screen chord across the desktop for the life of its window.
use super::*;
use windows_sys::Win32::System::Registry::*;

const ID: i32 = 1;

pub(super) struct Hotkey {
    hwnd: HWND,
    key: &'static str,
    chord: LPARAM,
    pub(super) watch: crate::buttons::Watch,
}

/// A successful registration cannot rule out that Windows captures the screen on
/// bare Print Screen. Trust only a setting that turns the capture off.
unsafe fn captures_screen() -> bool {
    let mut enabled = 1u32;
    let result = RegGetValueW(
        HKEY_CURRENT_USER,
        w!("Control Panel\\Keyboard"),
        w!("PrintScreenKeyForSnippingEnabled"),
        RRF_RT_REG_DWORD,
        null_mut(),
        (&raw mut enabled).cast(),
        &mut 4,
    );
    result != ERROR_SUCCESS || enabled != 0
}

/// A held chord runs its command once.
fn modifiers(key: &str) -> HOT_KEY_MODIFIERS {
    MOD_NOREPEAT
        | match key {
            "PrintScreen" => 0,
            _ => MOD_CONTROL | MOD_SHIFT,
        }
}

impl Hotkey {
    pub(super) unsafe fn register(
        hwnd: HWND,
        key: &'static str,
        targets: &Targets,
    ) -> Result<Self, String> {
        if key == "PrintScreen" && captures_screen() {
            return Err("Windows may reserve PrintScreen for screen capture. Use Control+Shift+PrintScreen.".into());
        }
        let modifiers = modifiers(key);
        if RegisterHotKey(hwnd, ID, modifiers, VK_SNAPSHOT.into()) == 0 {
            let refused = format!("Cannot register {key}. Release it or choose another shortcut");
            return Err(error(&refused));
        }
        Ok(Self {
            hwnd,
            key,
            chord: (VK_SNAPSHOT as isize) << 16 | (modifiers & !MOD_NOREPEAT) as isize,
            watch: targets.watch_buttons(),
        })
    }

    pub(super) fn pressed(&self, id: WPARAM, chord: LPARAM) -> Option<&'static str> {
        (id == ID as usize && chord == self.chord).then_some(self.key)
    }
}

impl Drop for Hotkey {
    fn drop(&mut self) {
        unsafe { UnregisterHotKey(self.hwnd, ID) };
    }
}

#[cfg(test)]
#[test]
fn seeded_a_held_chord_does_not_repeat() {
    for key in ["PrintScreen", "Control+Shift+PrintScreen"] {
        assert_ne!(modifiers(key) & MOD_NOREPEAT, 0, "{key}");
    }
}

//! The window owns the system session across changes of decoder.
use super::playback::{button, Status};
use super::{Held, Input, Message, Port, Sender};
use std::sync::{Arc, Mutex, Weak};
use windows::{
    core::{factory, h, Result},
    Foundation::TypedEventHandler,
    Media::{
        MediaPlaybackStatus as Playback, MediaPlaybackType,
        SystemMediaTransportControls as Controls,
        SystemMediaTransportControlsButtonPressedEventArgs as Pressed,
    },
    Win32::{Foundation::HWND, System::WinRT::ISystemMediaTransportControlsInterop},
};
use windows_sys::Win32::UI::WindowsAndMessaging::{PostMessageW, WM_APP};

pub(super) const UPDATE: u32 = WM_APP + 8;

pub(super) fn publish(hwnd: usize, slot: Option<&Mutex<Status>>, paused: Option<bool>) {
    notify(hwnd, slot, |s| s.publish(paused));
}

pub(super) fn minimize(port: &Port, minimized: bool) {
    notify(port.hwnd as usize, port.targets.playback.as_deref(), |s| {
        s.minimize(minimized)
    });
}

fn notify(hwnd: usize, slot: Option<&Mutex<Status>>, change: impl FnOnce(&mut Status) -> bool) {
    let Some(slot) = slot else { return };
    let post = change(&mut slot.lock().unwrap());
    if post && unsafe { PostMessageW(hwnd as _, UPDATE, 0, 0) } == 0 {
        let mut status = slot.lock().unwrap();
        status.take();
        status.failed();
    }
}

pub(super) struct Panel {
    controls: Controls,
    token: Option<i64>,
    route: Option<Arc<Sender<Message>>>,
    navigation: Weak<()>,
}

impl Panel {
    fn open(port: &Port) -> Result<Self> {
        let interop = factory::<Controls, ISystemMediaTransportControlsInterop>()?;
        let panel = Self {
            controls: unsafe { interop.GetForWindow(HWND(port.hwnd))? },
            token: None,
            route: None,
            navigation: Weak::new(),
        };
        let controls = &panel.controls;
        controls.SetIsEnabled(false)?;
        controls.SetIsPlayEnabled(true)?;
        controls.SetIsPauseEnabled(true)?;
        let display = controls.DisplayUpdater()?;
        display.ClearAll()?;
        display.SetType(MediaPlaybackType::Music)?;
        display.MusicProperties()?.SetTitle(h!("Player"))?;
        display.Update()?;
        Ok(panel)
    }

    fn connect(&mut self, port: &Port, navigation: Weak<()>) -> Result<()> {
        if self.token.is_some() && self.navigation.ptr_eq(&navigation) {
            return Ok(());
        }
        self.route = None;
        if let Some(token) = self.token.take() {
            self.controls.RemoveButtonPressed(token)?;
        }
        self.navigation = navigation.clone();
        let tracks = navigation.strong_count() != 0;
        self.controls.SetIsNextEnabled(tracks)?;
        self.controls.SetIsPreviousEnabled(tracks)?;
        let targets = port.targets.clone();
        let tx = Arc::downgrade(self.route.insert(Arc::new(port.tx.clone())));
        let handler = TypedEventHandler::<Controls, Pressed>::new(move |_, args| {
            if let (Some(args), Some(tx)) = (args.as_ref(), tx.upgrade()) {
                if let Some(key) = button(args.Button()?, tracks) {
                    let stroke = Input::Stroke(key, Held::default(), false);
                    let mut event = targets.capture(stroke);
                    if matches!(key, "MediaTrackNext" | "MediaTrackPrevious") {
                        event.navigation = Some(navigation.clone());
                    }
                    let _ = tx.try_send(event);
                }
            }
            Ok(())
        });
        self.token = Some(self.controls.ButtonPressed(&handler)?);
        Ok(())
    }
}

impl Drop for Panel {
    fn drop(&mut self) {
        self.route = None;
        if let Some(token) = self.token {
            let _ = self.controls.RemoveButtonPressed(token);
        }
        let _ = self.controls.SetPlaybackStatus(Playback::Closed);
        let _ = self.controls.SetIsEnabled(false);
        if let Ok(display) = self.controls.DisplayUpdater() {
            let _ = display.ClearAll();
            let _ = display.Update();
        }
    }
}

pub(super) fn update(panel: &mut Option<Panel>, port: &Port) {
    let Some(slot) = &port.targets.playback else {
        return;
    };
    let (paused, navigation) = {
        let mut status = slot.lock().unwrap();
        let Some(paused) = status.take() else { return };
        (paused, status.navigation())
    };
    *panel = paused.and_then(|paused| {
        let mut active = panel.take().or_else(|| Panel::open(port).ok())?;
        active.connect(port, navigation).ok()?;
        let status = if paused {
            Playback::Paused
        } else {
            Playback::Playing
        };
        active.controls.SetPlaybackStatus(status).ok()?;
        active.controls.SetIsEnabled(true).ok()?;
        Some(active)
    });
    if paused.is_some() && panel.is_none() {
        slot.lock().unwrap().failed();
    }
}

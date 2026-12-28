//! The buttons of game controllers, read from the kernel's event devices for the shortcuts of a
//! window (LLP 1172.015 E12). GTK reports no controller.
use super::*;
use gtk4::gio::{self, prelude::*};
use rustix::fs::{Mode, OFlags};
use std::{
    os::fd::{AsFd, AsRawFd, OwnedFd},
    path::{Path, PathBuf},
    rc::Weak,
};

#[cfg(test)]
mod tests;
#[cfg(test)]
use tests::{describe, folder};

#[cfg(not(test))]
fn folder() -> PathBuf {
    "/dev/input".into()
}

#[cfg(not(test))]
fn describe(device: &OwnedFd) -> Option<Pad> {
    Pad::describe(device)
}

type Watched = RefCell<HashMap<PathBuf, glib::SourceId>>;
type Press = Rc<dyn Fn(&'static str)>;

/// The connected controllers, until this is dropped.
pub(super) struct Pads {
    watched: Rc<Watched>,
    monitor: Option<gio::FileMonitor>,
}

impl Pads {
    /// Call `press` with a name of `aria-keyshortcuts` each time that button goes down.
    pub fn watch(press: impl Fn(&'static str) + 'static) -> Self {
        let press: Press = Rc::new(press);
        let watched = Rc::new(Watched::default());
        let folder = folder();
        let monitor = gio::File::for_path(&folder)
            .monitor_directory(gio::FileMonitorFlags::NONE, gio::Cancellable::NONE)
            .ok();
        if let Some(monitor) = &monitor {
            let (watched, press) = (Rc::downgrade(&watched), press.clone());
            monitor.connect_changed(move |_, file, _, event| {
                use gio::FileMonitorEvent::{AttributeChanged, Created};
                let (Some(watched), Some(path)) = (watched.upgrade(), file.path()) else {
                    return;
                };
                if event == Created {
                    forget(&watched, &path);
                }
                // The person gets access to the device after it appears.
                if matches!(event, Created | AttributeChanged) {
                    open(&watched, path, &press);
                }
            });
        }
        for entry in std::fs::read_dir(&folder).into_iter().flatten().flatten() {
            open(&watched, entry.path(), &press);
        }
        Self { watched, monitor }
    }
}

impl Drop for Pads {
    fn drop(&mut self) {
        if let Some(monitor) = &self.monitor {
            monitor.cancel();
        }
        for (_, source) in self.watched.take() {
            source.remove();
        }
    }
}

fn forget(watched: &Watched, path: &Path) {
    let source = watched.borrow_mut().remove(path);
    if let Some(source) = source {
        source.remove();
    }
}

/// Listen to the device at `path` if it is a controller that this person can read.
fn open(watched: &Rc<Watched>, path: PathBuf, press: &Press) {
    let event = |name: &std::ffi::OsStr| name.as_encoded_bytes().starts_with(b"event");
    if !path.file_name().is_some_and(event) || watched.borrow().contains_key(&path) {
        return;
    }
    let flags = OFlags::RDONLY | OFlags::NONBLOCK | OFlags::CLOEXEC;
    let Ok(device) = rustix::fs::open(&path, flags, Mode::empty()) else {
        return;
    };
    let Some(mut pad) = describe(&device) else {
        return;
    };
    let (held, press, at) = (Rc::downgrade(watched), press.clone(), path.clone());
    let source = glib::unix_fd_add_local(
        device.as_raw_fd(),
        glib::IOCondition::IN | glib::IOCondition::HUP | glib::IOCondition::ERR,
        move |_, _| {
            if drain(&device, &mut pad, &press) {
                return glib::ControlFlow::Continue;
            }
            if let Some(watched) = Weak::upgrade(&held) {
                watched.borrow_mut().remove(&at);
            }
            glib::ControlFlow::Break
        },
    );
    watched.borrow_mut().insert(path, source);
}

/// `struct input_event`: a time of two words, a type, a code and a value.
const TIME: usize = size_of::<[usize; 2]>();
const EVENT: usize = TIME + 8;

/// Read what the device has. `false` means that it is gone.
fn drain(device: &OwnedFd, pad: &mut Pad, press: &Press) -> bool {
    let mut bytes = [0; EVENT * 32];
    loop {
        let read = match rustix::io::read(device, &mut bytes) {
            Ok(0) => return false,
            Ok(read) => read,
            Err(rustix::io::Errno::INTR) => continue,
            Err(error) => return error == rustix::io::Errno::AGAIN,
        };
        for event in bytes[..read].chunks_exact(EVENT) {
            let half = |at| u16::from_ne_bytes([event[TIME + at], event[TIME + at + 1]]);
            let value = i32::from_ne_bytes(event[TIME + 4..].try_into().unwrap());
            if let Some(name) = pad.event(half(0), half(2), value) {
                press(name);
            }
        }
    }
}

// linux/input-event-codes.h
const SYN: u16 = 0;
const SYN_DROPPED: u16 = 3;
const KEY: u16 = 1;
const ABS: u16 = 3;
const BTN_SOUTH: u16 = 0x130;
const BTN_NORTH: u16 = 0x133;
const BTN_WEST: u16 = 0x134;
const BTN_TL2: u16 = 0x138;
const BTN_DPAD_UP: u16 = 0x220;
const ABS_Z: u16 = 2;
const ABS_RX: u16 = 3;
const ABS_RZ: u16 = 5;
const ABS_GAS: u16 = 9;
const ABS_BRAKE: u16 = 10;
const ABS_HAT0X: u16 = 16;
const ABS_HAT0Y: u16 = 17;

/// The axis of a trigger, with the values at rest and at the end of its travel.
struct Trigger {
    axis: u16,
    range: [i32; 2],
    name: &'static str,
}

/// One controller: which button each of its events is, and what is down now.
#[derive(Default)]
struct Pad {
    /// Its driver names X and Y by their place, as the kernel's gamepad document asks. Other
    /// drivers name them by the label of an Xbox controller, where the two codes are swapped.
    placed: bool,
    triggers: Vec<Trigger>,
    down: Vec<(u16, u16, &'static str)>,
}

impl Pad {
    /// Ask the kernel about a device. `None` means that it is not a controller.
    fn describe(device: &OwnedFd) -> Option<Self> {
        use rustix::ioctl::{ioctl, opcode::read, Getter};
        const VENDOR: rustix::ioctl::Opcode = read::<[u16; 4]>(b'E', 0x02);
        const KEYS: rustix::ioctl::Opcode = read::<[u8; 96]>(b'E', 0x20 + KEY as u8);
        const AXES: rustix::ioctl::Opcode = read::<[u8; 8]>(b'E', 0x20 + ABS as u8);
        // SAFETY: EVIOCGBIT fills all the bytes that hold a bit for each key, or each axis.
        let (keys, axes) = unsafe {
            (
                ioctl(device, Getter::<KEYS, [u8; 96]>::new()).ok()?,
                ioctl(device, Getter::<AXES, [u8; 8]>::new()).unwrap_or_default(),
            )
        };
        // SAFETY: EVIOCGID fills a `struct input_id` of four u16.
        let id = unsafe { ioctl(device, Getter::<VENDOR, [u16; 4]>::new()) }.ok()?;
        Self::new(&keys, &axes, id[1], |axis| range(device, axis))
    }

    fn new(
        keys: &[u8],
        axes: &[u8],
        vendor: u16,
        range: impl Fn(u16) -> Option<[i32; 2]>,
    ) -> Option<Self> {
        let has = |bits: &[u8], code: u16| bits[usize::from(code / 8)] & (1 << (code % 8)) != 0;
        if !has(keys, BTN_SOUTH) && !has(keys, BTN_DPAD_UP) {
            return None;
        }
        // Without a right stick on RX, the axes Z and RZ can be that stick.
        let axis = match () {
            _ if has(keys, BTN_TL2) => None,
            _ if has(axes, ABS_BRAKE) && has(axes, ABS_GAS) => Some([ABS_BRAKE, ABS_GAS]),
            _ if has(axes, ABS_RX) && has(axes, ABS_Z) && has(axes, ABS_RZ) => {
                Some([ABS_Z, ABS_RZ])
            }
            _ => None,
        };
        let names = ["GamepadLeftTrigger", "GamepadRightTrigger"];
        let triggers = axis.into_iter().flatten().zip(names);
        Some(Self {
            // Sony and Nintendo.
            placed: matches!(vendor, 0x054c | 0x057e),
            triggers: triggers
                .filter_map(|(axis, name)| {
                    let range = range(axis)?;
                    Some(Trigger { axis, range, name })
                })
                .collect(),
            down: Vec::new(),
        })
    }

    /// The button that this event presses, if it was up.
    fn event(&mut self, kind: u16, code: u16, value: i32) -> Option<&'static str> {
        match (kind, code) {
            // The kernel lost events, perhaps a release. A trigger reports its place again.
            (SYN, SYN_DROPPED) => {
                let triggers = &self.triggers;
                self.down
                    .retain(|&(_, _, name)| triggers.iter().any(|t| t.name == name));
                None
            }
            (KEY, code) => {
                let name = self.button(code)?;
                self.set(kind, code, name, value != 0)
            }
            (ABS, ABS_HAT0X | ABS_HAT0Y) => {
                let [low, high] = match code {
                    ABS_HAT0X => ["GamepadDPadLeft", "GamepadDPadRight"],
                    _ => ["GamepadDPadUp", "GamepadDPadDown"],
                };
                let first = self.set(kind, code, low, value < 0);
                let second = self.set(kind, code, high, value > 0);
                first.or(second)
            }
            (ABS, _) => {
                let trigger = self.triggers.iter().find(|t| t.axis == code)?;
                let ([rest, end], name) = (trigger.range.map(i64::from), trigger.name);
                let (travel, quarter) = (i64::from(value) - rest, (end - rest) / 4);
                // The gap keeps a trigger that is held half way from pressing again.
                if travel > 2 * quarter {
                    self.set(kind, code, name, true)
                } else if travel <= quarter {
                    self.set(kind, code, name, false)
                } else {
                    None
                }
            }
            _ => None,
        }
    }

    /// A controller can report one button as a key and as an axis. It is down while either is.
    fn set(&mut self, kind: u16, code: u16, name: &'static str, on: bool) -> Option<&'static str> {
        let was = self.down.iter().any(|d| d.2 == name);
        self.down.retain(|&d| d != (kind, code, name));
        if on {
            self.down.push((kind, code, name));
        }
        (on && !was).then_some(name)
    }

    fn button(&self, code: u16) -> Option<&'static str> {
        Some(match code {
            BTN_SOUTH => "GamepadA",
            0x131 => "GamepadB",
            BTN_NORTH | BTN_WEST if (code == BTN_WEST) == self.placed => "GamepadX",
            BTN_NORTH | BTN_WEST => "GamepadY",
            0x136 => "GamepadLeftShoulder",
            0x137 => "GamepadRightShoulder",
            BTN_TL2 => "GamepadLeftTrigger",
            0x139 => "GamepadRightTrigger",
            0x13a => "GamepadView",
            0x13b => "GamepadMenu",
            0x13d => "GamepadLeftThumbstick",
            0x13e => "GamepadRightThumbstick",
            BTN_DPAD_UP => "GamepadDPadUp",
            0x221 => "GamepadDPadDown",
            0x222 => "GamepadDPadLeft",
            0x223 => "GamepadDPadRight",
            _ => return None,
        })
    }
}

/// The least and the greatest value of a trigger's axis.
fn range(device: &OwnedFd, axis: u16) -> Option<[i32; 2]> {
    use rustix::ioctl::{ioctl, opcode::read, Getter, Opcode};
    const fn info(axis: u16) -> Opcode {
        read::<[i32; 6]>(b'E', 0x40 + axis as u8)
    }
    fn ask<const CODE: Opcode>(device: &OwnedFd) -> Option<[i32; 2]> {
        // SAFETY: EVIOCGABS fills a `struct input_absinfo` of six i32.
        let [_, least, most, ..] =
            unsafe { ioctl(device.as_fd(), Getter::<CODE, [i32; 6]>::new()) }.ok()?;
        (least < most).then_some([least, most])
    }
    match axis {
        ABS_Z => ask::<{ info(ABS_Z) }>(device),
        ABS_RZ => ask::<{ info(ABS_RZ) }>(device),
        ABS_BRAKE => ask::<{ info(ABS_BRAKE) }>(device),
        ABS_GAS => ask::<{ info(ABS_GAS) }>(device),
        _ => None,
    }
}

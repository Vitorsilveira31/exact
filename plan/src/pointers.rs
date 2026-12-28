//! The pointers at hand, as bits of a viewport's preferences. Without either bit, the host
//! reported nothing and the platform's usual pointer answers.
/// A touch screen.
pub const FINGER: u32 = 1 << 25;
/// A mouse, a touchpad or another pointer that hovers.
pub const MOUSE: u32 = 1 << 26;
/// Both bits.
pub const ALL: u32 = FINGER | MOUSE;

/// What `exactViewport()` says of the pointers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Pointers {
    /// The main pointer is a finger, which cannot hover.
    pub touch: bool,
    /// There is a finger.
    pub coarse: bool,
    /// There is a mouse.
    pub fine: bool,
}

impl Pointers {
    /// The pointers that `bits` report. On a phone or tablet the main one is the finger, also
    /// beside a mouse. A computer with a touch screen keeps the mouse.
    pub const fn read(bits: u32, phone: bool) -> Self {
        let (coarse, fine) = match bits & ALL {
            0 => (phone, !phone),
            bits => (bits & FINGER != 0, bits & MOUSE != 0),
        };
        Self {
            touch: coarse && (phone || !fine),
            coarse,
            fine,
        }
    }
}

/// A pointer's CSS `pointer` and `hover` keywords.
pub const fn keywords(touch: bool) -> (&'static str, &'static str) {
    if touch {
        ("coarse", "none")
    } else {
        ("fine", "hover")
    }
}

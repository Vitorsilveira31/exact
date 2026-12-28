//! Screen orientation lock vocabulary (LLP 1172.008.001 D3).
/// Every word the `orientationlock` attribute takes.
pub const WORDS: [&str; 10] = [
    "portrait",
    "landscape",
    "portrait-primary",
    "portrait-secondary",
    "landscape-primary",
    "landscape-secondary",
    "natural",
    "any",
    "current",
    "none",
];
/// The four orientations as bits, in `OrientationType` order.
pub const ORIENTATIONS: [&str; 4] = [
    "portrait-primary",
    "portrait-secondary",
    "landscape-primary",
    "landscape-secondary",
];
/// All four orientations (`any`).
pub const ALL: u8 = 0b1111;
/// The orientation bitmask a word names; `None` for `natural`, `current`, `none`, or unknown.
pub fn types(word: &str) -> Option<u8> {
    Some(match word {
        "portrait" => 0b0011,
        "landscape" => 0b1100,
        "any" => ALL,
        _ => 1 << ORIENTATIONS.iter().position(|o| *o == word)?,
    })
}
/// The bits of a viewport's preferences that say how the screen is turned: an index into
/// [`ORIENTATIONS`], then the angle in quarter turns.
pub const SCREEN: u32 = 0b1111 << 21;
/// The [`SCREEN`] bits of a device after `quarters` counterclockwise turns from its natural
/// position. `wide` is a display that is naturally landscape.
pub const fn screen(quarters: u32, wide: bool) -> u32 {
    let angle = quarters % 4;
    let kind = [0, 2, 1, 3][((angle + wide as u32) % 4) as usize];
    (kind | angle << 2) << 21
}
/// `ScreenOrientation.type` for [`SCREEN`] bits.
pub const fn screen_type(bits: u32) -> &'static str {
    ORIENTATIONS[((bits >> 21) % 4) as usize]
}
/// `ScreenOrientation.angle` for [`SCREEN`] bits, in degrees.
pub const fn screen_angle(bits: u32) -> u32 {
    (bits >> 23) % 4 * 90
}

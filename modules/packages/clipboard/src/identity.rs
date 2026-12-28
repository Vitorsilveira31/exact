//! Schema identifiers shared with native plan selection without linking the adapter.
pub const PACKAGE_ID: &str = "@exact/clipboard";
pub const CORE: &str = "core";
/// The slice of `writeUrl`.
pub const LINK: &str = "link";
/// The slice of `clipboardKinds`.
pub const KINDS: &str = "kinds";
/// The slice of the call that finds an address without reading the clipboard.
pub const DETECT: &str = "detect";
pub const ITEMS: &str = "items";
/// The slice of `writeImage`.
pub const IMAGE: &str = "image";
pub const WRITE_IMAGE: &str = "writeImage";
/// The most pixels of a picture that `writeImage` copies.
pub const MAX_PIXELS: u64 = 64_000_000;
pub const WRITE_ITEMS: &str = "writeItems";
pub const READ_TEXT: &str = "readText";
pub const HAS_WEB_URL: &str = "hasProbableWebURL";
pub const WRITE_TEXT: &str = "writeText";
pub const WRITE_HTML: &str = "writeHtml";
pub const WRITE_PNG: &str = "writePng";
pub const WRITE_URL: &str = "writeUrl";
pub const CHANGES: &str = "clipboardKinds";
pub const SENSITIVE: &str = "sensitive";
pub const EXPIRES_IN: &str = "expiresIn";
pub const LOCAL_ONLY: &str = "localOnly";
/// The code of a write that Android cannot hand to the system.
pub const TOO_LARGE: &str = "TooLarge";
/// The most UTF-8 text that a native host reads from the clipboard.
pub const MAX_READ_BYTES: usize = 1 << 20;

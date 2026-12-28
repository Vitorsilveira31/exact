//! The largest text size of each control for Swift, whose scene tables have no number for it
//! (LLP 1172.023.000 §9).
use super::*;
use core::mem::{offset_of, size_of};
use exact_scene::TextSizeLimit;

/// # Safety
/// The snapshot is live. Zero follows the reader.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_text_size_limit(raw: *const c_void, node: u32) -> u32 {
    let scene = &(*raw.cast::<snapshot::Held>()).scene;
    scene
        .row::<TextSizeLimit>(node)
        .map_or(0, |(limit, _)| limit.category)
}

// `ExactTextSizeLimit` in the generated header.
const _: () = assert!(size_of::<TextSizeLimit>() == 8 && offset_of!(TextSizeLimit, node) == 0);

/// # Safety
/// Revision and count are live. The rows of the controls whose limit changed are borrowed until
/// release.
#[no_mangle]
pub unsafe extern "C" fn exact_revision_text_size_limits(
    revision: *const c_void,
    count: *mut usize,
) -> *const TextSizeLimit {
    let rows = &(*revision.cast::<Revision>()).text_size_limits;
    *count = rows.len();
    rows.as_ptr()
}

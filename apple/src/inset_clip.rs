use super::*;

/// # Safety
/// The snapshot must remain live while the caller reads the returned row.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_inset_clip(
    raw: *const c_void,
    node: u32,
) -> *const exact_scene::InsetClip {
    (*raw.cast::<snapshot::Held>())
        .scene
        .row::<exact_scene::InsetClip>(node)
        .map_or(core::ptr::null(), |(row, _)| row)
}

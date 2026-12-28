//! The borrowed name of the rotor that a list row belongs to.
use super::*;

/// # Safety
/// The snapshot and count are live. The name is borrowed until the next apply.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_list_rotor(
    raw: *const c_void,
    node: u32,
    count: *mut usize,
) -> *const u8 {
    let scene = &(*raw.cast::<snapshot::Held>()).scene;
    let name = scene
        .row::<exact_scene::ListRotor>(node)
        .map_or("", |(_, name)| name.as_str());
    *count = name.len();
    name.as_ptr()
}

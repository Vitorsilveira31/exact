//! The limits of a slider for Swift, whose scene tables have no number for them
//! (LLP 1172.023.000 §9).
use super::*;

/// # Safety
/// The snapshot is live and both outputs are writable.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_slider_limits(
    raw: *const c_void,
    node: u32,
    low: *mut f32,
    high: *mut f32,
) -> bool {
    let scene = &(*raw.cast::<snapshot::Held>()).scene;
    let Some((limits, _)) = scene.row::<exact_scene::SliderLimits>(node) else {
        return false;
    };
    *low = limits.min;
    *high = limits.max;
    true
}

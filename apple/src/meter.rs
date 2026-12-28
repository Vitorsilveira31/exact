//! The sparse table number is local to the archive.
use super::*;
use exact_scene::MeterRange;

/// # Safety
/// The snapshot is live and the three outputs are writable.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_meter(
    raw: *const c_void,
    node: u32,
    min: *mut f32,
    max: *mut f32,
    value: *mut f32,
) -> bool {
    let scene = &(*raw.cast::<snapshot::Held>()).scene;
    let Some((row, _)) = scene.row::<MeterRange>(node) else {
        return false;
    };
    *min = row.min;
    *max = row.max;
    *value = row.value;
    true
}

/// # Safety
/// The revision is live and the output is writable.
#[no_mangle]
pub unsafe extern "C" fn exact_revision_meter(
    raw: *const c_void,
    index: usize,
    node: *mut u32,
) -> bool {
    let rows = &(*raw.cast::<Revision>()).meter_ranges;
    let Some(row) = rows.get(index) else {
        return false;
    };
    *node = row.node;
    true
}

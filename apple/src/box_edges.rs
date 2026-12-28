use super::*;

/// # Safety
/// The snapshot is live. The sparse table number depends on the linked features.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_box_edges(raw: *const c_void, node: u32) -> u32 {
    (*raw.cast::<snapshot::Held>())
        .scene
        .row::<exact_scene::BoxEdges>(node)
        .map_or(0, |(row, _)| row.extend)
}

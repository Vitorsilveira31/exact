//! Node state, masks and values used in the scene delta.

use exact_scene::{flag, Node, Role};

pub(crate) const MASK_GEOM: u8 = 1 << 0;
pub(crate) const KIND_VIDEO: u8 = 7;
#[cfg(exact_vectors)]
pub(crate) const KIND_SVG: u8 = 8;
#[cfg(all(exact_native, exact_native_views))]
pub(crate) const KIND_NATIVE_VIEW: u8 = 9;
/// The switch follows as 13.
pub(crate) const KIND_CHECKBOX: u8 = 12;
pub(crate) const KIND_RANGE: u8 = 14;
pub(crate) const MASK_PAINT: u8 = 1 << 1;
pub(crate) const MASK_TEXT_STYLE: u8 = 1 << 2;
pub(crate) const MASK_CLIP: u8 = 1 << 3;
pub(crate) const MASK_SCROLL: u8 = 1 << 4;
pub(crate) const MASK_CHILDREN: u8 = 1 << 5;
pub(crate) const MASK_TEXT_STR: u8 = 1 << 6;
pub(crate) const MASK_META_STR: u8 = 1 << 7;
pub(crate) const MASK_ALL: u8 = 0xFF;

/// What `Session::sent_nodes` keeps of a node.
pub(super) fn sent_state(n: &Node) -> (u32, bool) {
    (n.generation, n.flags & flag::DISABLED != 0)
}

#[inline]
pub fn wire_role(role: Role) -> u8 {
    role as u8
}

#[inline]
pub(crate) fn rgba_to_argb(rgba: u32) -> u32 {
    rgba.rotate_right(8)
}

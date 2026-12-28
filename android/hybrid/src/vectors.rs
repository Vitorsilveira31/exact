//! Opt-in `EXVC` vector-paint delta wire tail for `android/hybrid` (`vectors.bin`, `P9`).
//!
//! Only compiled when `--cfg exact_vectors` is enabled, keeping zero vector bytes on
//! non-vector Android APKs.

use crate::{delta::rgba_to_argb, MAX_SCENE_DEPTH};
use exact_scene::{Kind, Revision, Snapshot, Table, VectorPaint};
use std::collections::{BTreeMap, BTreeSet};

/// 4-byte magic (`"EXVC"`) identifying the trailing inline-SVG vector paint table in a delta frame.
pub const VECTOR_TAIL_MAGIC: u32 = 0x4558_5643;

/// The packager checks that the library and the DEX read the same parts.
#[cfg(all(target_os = "android", exact_bound_shapes))]
#[no_mangle]
pub static EXACT_BOUND_SHAPES: u8 = 1;
#[cfg(all(target_os = "android", exact_bound_dashes))]
#[no_mangle]
pub static EXACT_BOUND_DASHES: u8 = 1;
#[cfg(all(target_os = "android", exact_vector_loops))]
#[no_mangle]
pub static EXACT_VECTOR_LOOPS: u8 = 1;

/// What a part binds of its shape. A part without these values draws no bound outline or stroke.
#[cfg(exact_bound_shapes)]
#[derive(Clone, Debug, PartialEq)]
pub struct ShapeValues {
    pub radius: f32,
    pub stroke_width: f32,
    pub stroke_opacity: f32,
    /// The base64 text of the scene row, or nothing for an outline that does not draw.
    pub outline: String,
}

#[cfg(exact_bound_shapes)]
const SHAPE_VALUES: u8 = 8;

#[cfg(exact_bound_shapes)]
impl ShapeValues {
    fn of(row: &VectorPaint, outline: &str) -> Option<Self> {
        let scalars = [row.radius, row.stroke_width, row.stroke_opacity];
        (!outline.is_empty() || scalars != [0.; 3]).then(|| Self {
            radius: row.radius,
            stroke_width: row.stroke_width,
            stroke_opacity: row.stroke_opacity,
            outline: outline.into(),
        })
    }

    fn write(&self, buf: &mut Vec<u8>) {
        for value in [self.radius, self.stroke_width, self.stroke_opacity] {
            buf.extend_from_slice(&value.to_le_bytes());
        }
        buf.extend_from_slice(&(self.outline.len() as u32).to_le_bytes());
        buf.extend_from_slice(self.outline.as_bytes());
    }
}

/// What a part binds of its dashes. No lengths are a solid stroke.
#[cfg(exact_bound_dashes)]
#[derive(Clone, Debug, PartialEq)]
pub struct DashValues {
    pub offset: f32,
    pub lengths: Vec<f32>,
}

#[cfg(exact_bound_dashes)]
const DASH_VALUES: u8 = 16;

#[cfg(exact_bound_dashes)]
impl DashValues {
    fn of(row: &VectorPaint, list: &str) -> Option<Self> {
        (!list.is_empty() || row.dash_offset != 0.).then(|| Self {
            offset: row.dash_offset,
            lengths: list.split(' ').filter_map(|n| n.parse().ok()).collect(),
        })
    }

    fn write(&self, buf: &mut Vec<u8>) {
        buf.extend_from_slice(&self.offset.to_le_bytes());
        buf.extend_from_slice(&(self.lengths.len() as u32).to_le_bytes());
        for length in &self.lengths {
            buf.extend_from_slice(&length.to_le_bytes());
        }
    }
}

/// Where a part stands in the scene. A list can have many parts of one site.
#[cfg(exact_vector_loops)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Place {
    pub node: u32,
    /// A new element can take over the id of an old one.
    pub generation: u32,
    pub parent: u32,
}

/// Set on each part in a build with loops, and on none in a build without them.
const PLACE: u8 = 32;
/// The least bytes of a part.
const PART_BYTES: usize = if cfg!(exact_vector_loops) { 29 } else { 17 };

/// Per-part dynamic paint override relative to an `<svg>` root's plan site.
#[derive(Clone, Debug, PartialEq)]
pub struct VectorPartOverride {
    pub rel_site: u32,
    /// Bit 0 = fill set, bit 1 = stroke set, bit 2 = currentColor set, bit 3 = shape values follow,
    /// bit 4 = dash values follow, bit 5 = the place in the scene follows them.
    pub flags: u8,
    pub fill_argb: u32,
    pub stroke_argb: u32,
    pub current_argb: u32,
    #[cfg(exact_bound_shapes)]
    pub shape: Option<ShapeValues>,
    #[cfg(exact_bound_dashes)]
    pub dashes: Option<DashValues>,
    #[cfg(exact_vector_loops)]
    pub place: Place,
}

/// Decoded vector root row emitted over the `EXVC` delta tail.
#[derive(Clone, Debug, PartialEq)]
pub struct VectorTailRow {
    pub node: u32,
    pub site: u32,
    /// Bit 0 = effective dark scheme, bit 1 = explicit `currentColor` set.
    pub flags: u8,
    pub current_argb: u32,
    /// In document order.
    pub overrides: Vec<VectorPartOverride>,
}

fn find_svg_root(snapshot: &Snapshot, start: u32) -> Option<u32> {
    let mut cur = Some(start);
    for _ in 0..MAX_SCENE_DEPTH {
        let id = cur?;
        if snapshot
            .item(id)
            .is_some_and(|item| item.node.kind == Kind::Svg as u32)
        {
            return Some(id);
        }
        cur = snapshot.parent(id);
    }
    None
}

fn build_svg_row(snapshot: &Snapshot, svg_id: u32, dark: bool) -> Option<VectorTailRow> {
    let (root_vp, _) = snapshot.row::<VectorPaint>(svg_id)?;
    let site = root_vp.site;
    let has_current = root_vp.current != 0;
    let current_argb = if has_current {
        rgba_to_argb(if dark { root_vp.dark } else { root_vp.light })
    } else {
        0
    };
    let flags = u8::from(dark) | (u8::from(has_current) << 1);

    let mut overrides = Vec::new();
    let mut visited: BTreeSet<u32> = BTreeSet::new();
    let mut stack: Vec<u32> = vec![svg_id];
    while let Some(nid) = stack.pop() {
        if !visited.insert(nid) {
            continue;
        }
        if let Some((vp, _outline)) = snapshot.row::<VectorPaint>(nid) {
            #[cfg(exact_bound_shapes)]
            let (_outline, _list) = _outline.split_once(';').unwrap_or((_outline, ""));
            if let Some(rel_site) = vp.site.checked_sub(site) {
                let mut pflags = 0u8;
                let fill_argb = if vp.fill != 0 {
                    pflags |= 1;
                    rgba_to_argb(if dark { vp.fill_dark } else { vp.fill_light })
                } else {
                    0
                };
                let stroke_argb = if vp.stroke != 0 {
                    pflags |= 2;
                    rgba_to_argb(if dark {
                        vp.stroke_dark
                    } else {
                        vp.stroke_light
                    })
                } else {
                    0
                };
                let cur_argb = if vp.current != 0 {
                    pflags |= 4;
                    rgba_to_argb(if dark { vp.dark } else { vp.light })
                } else {
                    0
                };
                #[cfg(exact_bound_shapes)]
                let shape = ShapeValues::of(vp, _outline);
                #[cfg(exact_bound_shapes)]
                if shape.is_some() {
                    pflags |= SHAPE_VALUES;
                }
                #[cfg(exact_bound_dashes)]
                let dashes = DashValues::of(vp, _list);
                #[cfg(exact_bound_dashes)]
                if dashes.is_some() {
                    pflags |= DASH_VALUES;
                }
                #[cfg(exact_vector_loops)]
                let place = Place {
                    node: nid,
                    generation: snapshot.item(nid)?.node.generation,
                    parent: snapshot.parent(nid).unwrap_or(u32::MAX),
                };
                #[cfg(exact_vector_loops)]
                {
                    pflags |= PLACE;
                }
                overrides.push(VectorPartOverride {
                    rel_site,
                    flags: pflags,
                    fill_argb,
                    stroke_argb,
                    current_argb: cur_argb,
                    #[cfg(exact_bound_shapes)]
                    shape,
                    #[cfg(exact_bound_dashes)]
                    dashes,
                    #[cfg(exact_vector_loops)]
                    place,
                });
            }
        }
        if let Some(item) = snapshot.item(nid) {
            for &child in item.children.iter().rev() {
                stack.push(child);
            }
        }
    }

    Some(VectorTailRow {
        node: svg_id,
        site,
        flags,
        current_argb,
        overrides,
    })
}

/// Encode incremental or whole `VectorPaint` rows for `Kind::Svg` nodes into `buf` as an `EXVC`
/// tail block. Writes 0 bytes when no vector nodes changed.
#[allow(clippy::too_many_arguments)]
pub(crate) fn encode_vector_tail(
    buf: &mut Vec<u8>,
    whole: bool,
    rev: Option<&Revision>,
    snapshot: &Snapshot,
    node_entries: &[(u32, u8)],
    host_dark: bool,
    ignore_colour_scope: bool,
    live_vectors: &mut BTreeSet<u32>,
) {
    let mut upserts: BTreeMap<u32, VectorTailRow> = BTreeMap::new();
    let mut removals: BTreeSet<u32> = BTreeSet::new();

    if whole {
        live_vectors.clear();
        for &(id, _) in node_entries {
            if snapshot
                .item(id)
                .is_some_and(|item| item.node.kind == Kind::Svg as u32)
            {
                let dark = effective_dark(snapshot, id, host_dark, ignore_colour_scope);
                if let Some(row) = build_svg_row(snapshot, id, dark) {
                    live_vectors.insert(id);
                    upserts.insert(id, row);
                }
            }
        }
        if upserts.is_empty() {
            return;
        }
    } else {
        let mut dirty: BTreeSet<u32> = BTreeSet::new();
        if let Some(rev) = rev {
            for row in &rev.vectors {
                if let Some(root_id) = find_svg_root(snapshot, row.node) {
                    dirty.insert(root_id);
                }
            }
            // An item that came, left or moved can leave all paints as they were.
            #[cfg(exact_vector_loops)]
            for node in &rev.nodes {
                if matches!(Kind::of(node.kind), Some(Kind::Svg | Kind::SvgPart)) {
                    dirty.extend(find_svg_root(snapshot, node.node));
                }
            }
            for r in &rev.removals {
                if r.table == Table::VectorPaint as u32 || r.table == Table::Node as u32 {
                    let id = r.key as u32;
                    if live_vectors.contains(&id) && snapshot.row::<VectorPaint>(id).is_none() {
                        live_vectors.remove(&id);
                        removals.insert(id);
                    } else if r.table == Table::VectorPaint as u32 {
                        if let Some(root_id) = find_svg_root(snapshot, id) {
                            dirty.insert(root_id);
                        }
                    }
                }
            }
        }
        // A scheme change marks the root's paint even if the vector rows are unchanged.
        for &(id, mask) in node_entries {
            if snapshot
                .item(id)
                .is_some_and(|item| item.node.kind == Kind::Svg as u32)
                && (mask & crate::delta::MASK_PAINT != 0 || !live_vectors.contains(&id))
            {
                dirty.insert(id);
            }
        }
        for svg_id in dirty {
            let dark = effective_dark(snapshot, svg_id, host_dark, ignore_colour_scope);
            if let Some(row) = build_svg_row(snapshot, svg_id, dark) {
                live_vectors.insert(svg_id);
                removals.remove(&svg_id);
                upserts.insert(svg_id, row);
            }
        }
        if upserts.is_empty() && removals.is_empty() {
            return;
        }
    }

    buf.extend_from_slice(&VECTOR_TAIL_MAGIC.to_le_bytes());
    buf.push(u8::from(whole));
    buf.extend_from_slice(&(removals.len() as u32).to_le_bytes());
    for id in removals {
        buf.extend_from_slice(&id.to_le_bytes());
    }
    buf.extend_from_slice(&(upserts.len() as u32).to_le_bytes());
    for row in upserts.into_values() {
        buf.extend_from_slice(&row.node.to_le_bytes());
        buf.extend_from_slice(&row.site.to_le_bytes());
        buf.push(row.flags);
        buf.extend_from_slice(&row.current_argb.to_le_bytes());
        buf.extend_from_slice(&(row.overrides.len() as u32).to_le_bytes());
        for ov in row.overrides {
            buf.extend_from_slice(&ov.rel_site.to_le_bytes());
            buf.push(ov.flags);
            buf.extend_from_slice(&ov.fill_argb.to_le_bytes());
            buf.extend_from_slice(&ov.stroke_argb.to_le_bytes());
            buf.extend_from_slice(&ov.current_argb.to_le_bytes());
            #[cfg(exact_bound_shapes)]
            if let Some(shape) = &ov.shape {
                shape.write(buf);
            }
            #[cfg(exact_bound_dashes)]
            if let Some(dashes) = &ov.dashes {
                dashes.write(buf);
            }
            #[cfg(exact_vector_loops)]
            for value in [ov.place.node, ov.place.generation, ov.place.parent] {
                buf.extend_from_slice(&value.to_le_bytes());
            }
        }
    }
}

/// Decoded `EXVC` vector delta wire tail.
#[derive(Clone, Debug, PartialEq)]
pub struct VectorTail {
    pub whole: bool,
    pub removals: Vec<u32>,
    pub upserts: Vec<VectorTailRow>,
}

/// Decode an `EXVC` tail starting at its 4-byte magic. Returns `None` on mismatch or truncation.
pub fn decode_vector_tail(bytes: &[u8]) -> Option<VectorTail> {
    let mut reader = crate::wire::tagged(bytes, VECTOR_TAIL_MAGIC)?;
    let whole = reader.u8().ok()? != 0;
    let removals = crate::wire::rows(&mut reader, 4, usize::MAX, |row| row.u32().ok())?;
    let upserts = crate::wire::rows(&mut reader, 17, usize::MAX, |row| {
        Some(VectorTailRow {
            node: row.u32().ok()?,
            site: row.u32().ok()?,
            flags: row.u8().ok()?,
            current_argb: row.u32().ok()?,
            overrides: crate::wire::rows(row, PART_BYTES, usize::MAX, |part| {
                let rel_site = part.u32().ok()?;
                let flags = part.u8().ok()?;
                if (flags & PLACE != 0) != cfg!(exact_vector_loops) {
                    return None;
                }
                Some(VectorPartOverride {
                    rel_site,
                    flags,
                    fill_argb: part.u32().ok()?,
                    stroke_argb: part.u32().ok()?,
                    current_argb: part.u32().ok()?,
                    #[cfg(exact_bound_shapes)]
                    shape: match flags & SHAPE_VALUES {
                        0 => None,
                        _ => Some(ShapeValues {
                            radius: f32::from_bits(part.u32().ok()?),
                            stroke_width: f32::from_bits(part.u32().ok()?),
                            stroke_opacity: f32::from_bits(part.u32().ok()?),
                            outline: crate::wire::string(part)?,
                        }),
                    },
                    #[cfg(exact_bound_dashes)]
                    dashes: match flags & DASH_VALUES {
                        0 => None,
                        _ => Some(DashValues {
                            offset: f32::from_bits(part.u32().ok()?),
                            lengths: crate::wire::rows(part, 4, usize::MAX, |n| {
                                n.u32().ok().map(f32::from_bits)
                            })?,
                        }),
                    },
                    #[cfg(exact_vector_loops)]
                    place: Place {
                        node: part.u32().ok()?,
                        generation: part.u32().ok()?,
                        parent: part.u32().ok()?,
                    },
                })
            })?,
        })
    })?;
    Some(VectorTail {
        whole,
        removals,
        upserts,
    })
}

fn effective_dark(
    snapshot: &Snapshot,
    node: u32,
    host_dark: bool,
    ignore_colour_scope: bool,
) -> bool {
    #[cfg(exact_native)]
    {
        crate::material::effective_dark(snapshot, node, host_dark, ignore_colour_scope)
    }
    #[cfg(not(exact_native))]
    {
        let _ = (snapshot, node, ignore_colour_scope);
        host_dark
    }
}

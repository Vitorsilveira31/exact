//! Build-time vector catalogue. Hosts receive bounded records.
pub mod lower;
pub mod record;
pub mod shapes;

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Catalogue {
    Desktop,
    Android,
    Appkit,
    Uikit,
}

impl Catalogue {
    /// Whether the host cuts the dashes of a literal shape into its outline.
    fn cuts_dashes(self) -> bool {
        matches!(self, Self::Appkit | Self::Uikit)
    }
}

/// The drawings of the GTK and Windows hosts.
pub fn bake(plan: &exact_plan::Plan) -> Result<Vec<u8>, String> {
    bake_catalogue(plan, Catalogue::Desktop)
}

/// Android reads the name and AppKit's bound shapes from the scene.
pub fn bake_android(plan: &exact_plan::Plan) -> Result<Vec<u8>, String> {
    bake_catalogue(plan, Catalogue::Android)
}

/// AppKit shares UIKit's bound shapes but cannot present clips or gradients.
pub fn bake_appkit(plan: &exact_plan::Plan) -> Result<Vec<u8>, String> {
    bake_catalogue(plan, Catalogue::Appkit)
}

pub fn bake_uikit(plan: &exact_plan::Plan) -> Result<Vec<u8>, String> {
    bake_catalogue(plan, Catalogue::Uikit)
}

/// The system colours that [`bake_uikit`] writes, each one plus its role in the schema.
pub fn uikit_system_colors(plan: &exact_plan::Plan) -> std::collections::BTreeSet<u8> {
    system_colors(plan, Catalogue::Uikit)
}

/// The one-based roles in the AppKit catalogue.
pub fn appkit_system_colors(plan: &exact_plan::Plan) -> std::collections::BTreeSet<u8> {
    system_colors(plan, Catalogue::Appkit)
}

fn system_colors(plan: &exact_plan::Plan, catalogue: Catalogue) -> std::collections::BTreeSet<u8> {
    let (records, _) = lower::lower_catalogue_inner::<false>(plan, None, catalogue);
    let shapes = records.iter().flat_map(|r| &r.record.nodes).filter_map(|n| n.shape.as_ref());
    let stops = records.iter().flat_map(|r| &r.gradients).flat_map(|g| &g.stops);
    let paints = shapes.flat_map(|s| [s.fill, s.stroke]).chain(stops.map(|s| s.paint));
    paints.filter_map(|p| if let record::Paint::System(role) = p { Some(role) } else { None }).collect()
}

/// Whether [`bake_uikit`] writes a drawing that Core Animation moves.
pub fn uikit_moves(plan: &exact_plan::Plan) -> bool {
    let (records, _) = lower::lower_catalogue_inner::<false>(plan, None, Catalogue::Uikit);
    records.iter().any(|r| !r.motions.is_empty() || !r.record.live_dashes().is_empty())
        || lower::keeps_flat_outlines(plan)
}

/// Whether a drawing of the host has bound dashes, or dashes that follow a bound outline or offset.
/// Another host can refuse the same drawing, which leaves no record to look at.
pub fn has_live_dashes(plan: &exact_plan::Plan, host: Catalogue) -> bool {
    let (records, _) = lower::lower_catalogue_inner::<false>(plan, None, host);
    records.iter().any(|r| !r.record.live_dashes().is_empty())
}

/// Whether a drawing of the host has a loop that the host repeats.
pub fn has_loops(plan: &exact_plan::Plan, host: Catalogue) -> bool {
    let (records, _) = lower::lower_catalogue_inner::<false>(plan, None, host);
    records.iter().any(|r| !r.parts.is_empty())
}

/// App-owned catalogue: entry count, then (site, byte count, bytes).
/// A zero byte count names an earlier site instead. Paint row sites are relative to the root.
/// Refusals are collected before any bytes are published.
fn bake_catalogue(plan: &exact_plan::Plan, catalogue: Catalogue) -> Result<Vec<u8>, String> {
    use std::hash::BuildHasher;
    let (records, refused) = lower::lower_catalogue_inner::<false>(plan, None, catalogue);
    if !refused.is_empty() {
        return Err(refused
            .iter()
            .map(|r| format!("svg plan node {}: {}; {}", r.site, r.what, r.fix))
            .collect::<Vec<_>>()
            .join("\n"));
    }
    let count = u32::try_from(records.len())
        .map_err(|_| "vector catalogue has more than u32::MAX records; split the app".to_owned())?;
    let mut bytes = Vec::with_capacity(4 + records.len() * 64);
    bytes.extend_from_slice(&count.to_le_bytes());
    let mut scratch = Vec::new();
    let mut chain: Vec<(usize, usize, u32, usize)> = Vec::with_capacity(records.len());
    let mut buckets = std::collections::HashMap::<u64, usize>::with_capacity(records.len());
    for mut r in records {
        for row in &mut r.record.rows {
            row.site -= r.site;
        }
        for part in &mut r.parts {
            part.site -= r.site;
        }
        record::try_encode_into(&r.record, &mut scratch)
            .and_then(|()| record::append_clips(&mut scratch, &r.clips))
            .and_then(|()| record::append_gradients(&mut scratch, &r.gradients))
            .and_then(|()| record::append_motions(&mut scratch, &r.motions))
            .and_then(|()| record::append_path_lengths(&mut scratch, &r.path_lengths))
            .and_then(|()| record::append_parts(&mut scratch, &r.parts))
            .map_err(|error| format!("svg plan node {}: {error}", r.site))?;
        bytes.extend_from_slice(&r.site.to_le_bytes());
        let hash = buckets.hasher().hash_one(&scratch);
        let mut idx = buckets.get(&hash).copied().unwrap_or(usize::MAX);
        let found = std::iter::from_fn(|| {
            let &(off, len, site, next) = chain.get(idx)?;
            idx = next;
            Some((off, len, site))
        })
        .find_map(|(off, len, site)| (&bytes[off..off + len] == scratch.as_slice()).then_some(site));
        if let Some(site) = found {
            bytes.extend_from_slice(&0u32.to_le_bytes());
            bytes.extend_from_slice(&site.to_le_bytes());
        } else {
            let len = u32::try_from(scratch.len()).map_err(|_| {
                format!("svg plan node {}: encoded record exceeds u32::MAX bytes; simplify the svg", r.site)
            })?;
            bytes.extend_from_slice(&len.to_le_bytes());
            let off = bytes.len();
            bytes.extend_from_slice(&scratch);
            chain.push((off, scratch.len(), r.site, buckets.insert(hash, chain.len()).unwrap_or(usize::MAX)));
        }
    }
    Ok(bytes)
}

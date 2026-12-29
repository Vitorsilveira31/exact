//! Read the sparse table by type. Its number depends on the other tables in the archive.
pub fn emit(companion: bool, header: &mut String, swift: &mut String) {
    let prefix = if companion { "exact_images" } else { "exact" };
    *header += &format!(
        "typedef struct {{ uint32_t node; float max; }} ExactScrollZoom;\n\
         const ExactScrollZoom *{prefix}_revision_scroll_zooms(const void *, size_t *);\n\
         float {prefix}_snapshot_scroll_zoom(const void *, uint32_t);\n"
    );
    *swift += &format!(
        r#"
func zoomLimit(_ scene: Snapshot, _ id: UInt32) -> CGFloat {{
  CGFloat({prefix}_snapshot_scroll_zoom(scene.raw, id))
}}
func zoomChild(_ scene: Snapshot, _ id: UInt32) -> Bool {{
  guard let parent = UInt32(exactly: scene.parent(id)) else {{ return false }}
  return zoomLimit(scene, parent) > 0
}}
func zoomChanges(_ revision: Revision, _ scene: Snapshot, _ changed: Set<UInt32>) -> Set<UInt32> {{
  var count = 0
  let rows = {prefix}_revision_scroll_zooms(revision.raw, &count)
  // A removed row leaves its owner in changed with a limit of zero.
  var ids = changed
  ids.formUnion(UnsafeBufferPointer(start: rows, count: count).lazy.map(\.node))
  for id in changed {{
    if let parent = UInt32(exactly: scene.parent(id)), zoomLimit(scene, parent) > 0 {{
      ids.insert(parent)
    }}
  }}
  return ids
}}
"#
    );
}

pub const DOUBLE_TAP: &str = r#"func zoomDoubleTap(_ scene: Snapshot, _ id: UInt32) -> Bool {
  let transform: ExactSceneTransform? = scene.row(id, .transform)
  return (transform?.touch_action ?? 0) & 32 == 0
}
"#;

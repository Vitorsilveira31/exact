use std::fs;
use std::path::Path;

/// The drawings and the outline that `BoundShapesTest.kt` reads.
pub fn write(dir: &Path) {
    use exact_vector::record::{RUNTIME_MAX_COORD, RUNTIME_MAX_STROKE_WIDTH};
    let plan = contract::compile(
        r#"component App:
  state outline = "M1 2L3 4"
  state n = 1
  view:
    column:
      svg width=24 height=24 viewBox="0 0 24 24":
        path d=outline fill-rule="evenodd" fill="red"
        circle cx=12 cy=8 r=n stroke="blue" stroke-width=n stroke-opacity=n fill="none"
      svg width=24 height=24 viewBox="0 0 24 24":
        circle cx=12 cy=12 r=n fill="red"
      svg width=24 height=24 stroke=(n > 1 ? "red" : "blue") transition="fill 1s, stroke 1s":
        circle cx=12 cy=12 r=5 stroke-width=n
"#,
    )
    .unwrap();
    fs::create_dir_all(dir).unwrap();
    fs::write(
        dir.join("vectors.bin"),
        exact_vector::bake_android(&plan).unwrap(),
    )
    .unwrap();
    let outline = exact_vector::lower::path_wire("M1 2L3 4").unwrap();
    fs::write(dir.join("outline.bin"), outline).unwrap();
    let limits = [RUNTIME_MAX_COORD, RUNTIME_MAX_STROKE_WIDTH];
    fs::write(
        dir.join("limits.bin"),
        limits.map(f32::to_le_bytes).concat(),
    )
    .unwrap();
}

//! Bake the authored level and model once, for both native and page builds.
#![forbid(unsafe_code)]
use exact_game_asset::model::{ModelRecord, VERTEX};
use exact_game_core::{Game, Input, Registration, World};
#[path = "src/level.rs"]
mod level;
use level::{Authored, Level};
#[path = "build/records.rs"]
mod records;

// The scene contains one typed table. Its bake needs no runtime component lists.
struct Tables;
impl Game for Tables {
    type Args = ();
    fn registration() -> Registration {
        Registration::new()
    }
    fn setup(_: &mut World, _: &()) {}
    fn tick(_: &mut World, _: &Input, _: &()) {}
}

fn main() {
    for path in [
        "art/crate.gltf",
        "content/island.scene",
        "src/level.rs",
        "build/records.rs",
        "build.rs",
    ] {
        println!("cargo:rerun-if-changed={path}");
    }
    let output = std::path::PathBuf::from(std::env::var_os("OUT_DIR").expect("build output"));
    let (model, level) = records::records::<Tables>();
    let record = ModelRecord::read(&model).expect("baked crate");
    // The unlit mesh needs only positions and vertex colours.
    let mut vertices = Vec::new();
    for row in record.vertices().as_chunks::<VERTEX>().0 {
        vertices.extend_from_slice(&row[..12]);
        vertices.extend_from_slice(&row[24..28]);
    }
    std::fs::write(output.join("crate.vertices"), vertices).expect("write crate vertices");
    std::fs::write(output.join("crate.indices"), record.indices()).expect("write crate indices");
    std::fs::write(output.join("island.level"), level).expect("write baked island");
}

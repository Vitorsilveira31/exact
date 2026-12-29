mod export;
fn main() {
    println!("cargo:rustc-check-cfg=cfg(exact_shared_labels)");
    println!("cargo:rustc-check-cfg=cfg(exact_box_edges)");
    println!("cargo:rustc-check-cfg=cfg(exact_scroll_clip)");
    println!("cargo:rustc-check-cfg=cfg(exact_scroll_zoom)");
    println!("cargo:rustc-check-cfg=cfg(exact_inset_clip)");
    let out = std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap());
    for name in [
        "snapshot",
        "revision",
        "observation",
        "inset_clip",
        "scroll_clip",
        "scroll_zoom",
        "box_edges",
        "language",
        "sliders",
        "keyboard_context",
        "list_rotors",
        "motion_transaction",
        "suggestions",
        "text_sizes",
    ] {
        let source = format!("../src/{name}.rs");
        println!("cargo:rerun-if-changed={source}");
        let text = std::fs::read_to_string(source).unwrap();
        let generated = export::exports(&text).expect("native image export generation");
        std::fs::write(out.join(format!("{name}.rs")), generated).unwrap();
    }
}

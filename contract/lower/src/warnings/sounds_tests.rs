use super::*;

fn pieces(spec: &str) -> Vec<Piece> {
    let mut out = Vec::new();
    for (i, text) in spec.split('*').enumerate() {
        if i > 0 {
            out.push(Piece::Hole);
        }
        if !text.is_empty() {
            out.push(Piece::Text(text.to_string()));
        }
    }
    out
}

#[test]
fn a_template_fits_a_path_its_holes_can_fill() {
    let kit = pieces("assets/audio/*/*.wav");
    assert!(fits(&kit, "assets/audio/808/kick.wav"));
    assert!(fits(&kit, "assets/audio/a/b/c.wav"));
    assert!(!fits(&kit, "assets/kick.wav"));
    assert!(!fits(&kit, "assets/audio/808/kick.mp3"));
    assert!(fits(&pieces("*/kick.wav"), "assets/kits/808/kick.wav"));
    assert!(!fits(&pieces("assets/*.wav"), "sounds/a.wav"));
    // The fixed text at the end is not taken twice: `x.wav` cannot be `.wav` and `x.wav` both.
    assert!(!fits(&pieces("assets/x.wav*.wav"), "assets/x.wav"));
    assert!(fits(&pieces("assets/x.wav*.wav"), "assets/x.wavy.wav"));
}

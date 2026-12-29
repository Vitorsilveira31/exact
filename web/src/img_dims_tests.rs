use super::*;

fn minimal_png(w: u32, h: u32) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(b"\x89PNG\r\n\x1a\n");
    out.extend_from_slice(&13u32.to_be_bytes());
    out.extend_from_slice(b"IHDR");
    out.extend_from_slice(&w.to_be_bytes());
    out.extend_from_slice(&h.to_be_bytes());
    out.extend_from_slice(&[8, 2, 0, 0, 0, 0, 0, 0, 0]);
    out
}

fn minimal_gif(magic: &[u8; 6], w: u16, h: u16) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(magic);
    out.extend_from_slice(&w.to_le_bytes());
    out.extend_from_slice(&h.to_le_bytes());
    out
}

fn minimal_webp(kind: &[u8; 4], payload: &[u8]) -> Vec<u8> {
    let mut out = b"RIFF\0\0\0\0WEBP".to_vec();
    out.extend_from_slice(kind);
    out.extend_from_slice(&[0; 4]);
    out.extend_from_slice(payload);
    out
}

fn minimal_webp_vp8(w: u16, h: u16) -> Vec<u8> {
    let mut data = vec![0, 0, 0, 0x9d, 0x01, 0x2a];
    data.extend_from_slice(&w.to_le_bytes());
    data.extend_from_slice(&h.to_le_bytes());
    minimal_webp(b"VP8 ", &data)
}

fn minimal_webp_vp8l(w: u32, h: u32) -> Vec<u8> {
    let mut data = vec![0x2f];
    let bits = (w - 1) | ((h - 1) << 14);
    data.extend_from_slice(&bits.to_le_bytes());
    minimal_webp(b"VP8L", &data)
}

fn minimal_webp_vp8x(w: u32, h: u32) -> Vec<u8> {
    let mut data = vec![0; 4];
    data.extend_from_slice(&(w - 1).to_le_bytes()[..3]);
    data.extend_from_slice(&(h - 1).to_le_bytes()[..3]);
    minimal_webp(b"VP8X", &data)
}

#[test]
fn seeded_tx_img_dims_decoders() {
    assert_eq!(decode(&minimal_png(1200, 800)), Some((1200, 800)));
    assert_eq!(decode(&minimal_gif(b"GIF87a", 320, 200)), Some((320, 200)));
    assert_eq!(decode(&minimal_gif(b"GIF89a", 128, 64)), Some((128, 64)));
    assert_eq!(decode(&minimal_webp_vp8(800, 600)), Some((800, 600)));
    assert_eq!(decode(&minimal_webp_vp8l(512, 384)), Some((512, 384)));
    assert_eq!(decode(&minimal_webp_vp8x(1920, 1080)), Some((1920, 1080)));
    assert_eq!(
        decode(b"<?xml version=\"1.0\"?><!-- note --><svg width=\"640\" height=\"480\" viewBox=\"0 0 100 100\"></svg>"),
        Some((640, 480))
    );
    assert_eq!(
        decode(b"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320px\" height=\"240px\"/>"),
        Some((320, 240))
    );
    // Seeded refusals: viewBox-only SVG, percentage/em SVG, zero dims, truncated bytes.
    assert_eq!(decode(b"<svg viewBox=\"0 0 800 600\"></svg>"), None);
    assert_eq!(
        decode(b"<svg width=\"100%\" height=\"100%\" viewBox=\"0 0 800 600\"></svg>"),
        None
    );
    assert_eq!(decode(b"<svg width=\"10em\" height=\"5em\"></svg>"), None);
    assert_eq!(decode(b"<svg width=\"10.5\" height=\"20\"></svg>"), None);
    assert_eq!(decode(r#"<svg width="１" height="20"/>"#.as_bytes()), None);
    assert_eq!(decode(&minimal_png(0, 800)), None);
    assert_eq!(decode(&minimal_gif(b"GIF89a", 0, 10)), None);
    assert_eq!(decode(b"\x89PNG\r\n\x1a\nshort"), None);
}

#[test]
fn seeded_tx_img_geometry_preservation_and_cache() {
    let dir = tempfile::tempdir().unwrap();
    let assets_dir = dir.path().join("assets");
    std::fs::create_dir_all(&assets_dir).unwrap();
    std::fs::write(assets_dir.join("photo.png"), minimal_png(1200, 800)).unwrap();
    std::fs::write(
        assets_dir.join("diagram.svg"),
        b"<svg viewBox=\"0 0 800 450\"></svg>",
    )
    .unwrap();
    let src = concat!(
        "component App\n",
        "  state wide: bool = false\n",
        "  action toggle\n",
        "    wide = !wide\n",
        "  view\n",
        "    column\n",
        "      button press=toggle\n",
        "        text \"Toggle\"\n",
        "      image \"/assets/photo.png\" alt=\"Square\" testId=\"img-sq\" width=\"100%\" aspect-ratio=\"1 / 1\"\n",
        "      image \"/assets/photo.png\" alt=\"FixedW\" testId=\"img-w\" width=96 object-fit=\"contain\"\n",
        "      image \"/assets/photo.png\" alt=\"FixedH\" testId=\"img-h\" height=48\n",
        "      image \"/assets/photo.png\" alt=\"Both\" testId=\"img-both\" width=200 height=100\n",
        "      image \"/assets/photo.png\" alt=\"Bare\" testId=\"img-bare\"\n",
        "      image \"/assets/photo.png\" alt=\"Dyn\" testId=\"img-dyn\" width=(wide ? \"100%\" : \"200px\")\n",
        "      image \"/assets/diagram.svg\" alt=\"Svg\" testId=\"img-svg\" width=\"100%\" aspect-ratio=\"16 / 9\"\n",
    );
    std::fs::write(
        dir.path().join("app.json"),
        r#"{"name":"Imgs","app":{"id":"test.imgs","name":"Imgs"}}"#,
    )
    .unwrap();
    std::fs::write(dir.path().join("app.contract"), src).unwrap();
    let out = dir.path().join("out");
    let html = crate::tests::publish(dir.path(), &out);
    // Five static sized/unsized raster images receive width="1200" height="800"; dynamic & viewBox-SVG omit it.
    assert_eq!(
        html.matches("width=\"1200\" height=\"800\"").count(),
        5,
        "expected exactly 5 static raster <img> elements to carry intrinsic width/height"
    );
    // Single-axis width/height CSS images receive author `height:auto` / `width:auto` rules.
    assert!(
        html.contains("height:auto"),
        "single-axis width images must emit height:auto"
    );
    assert!(
        html.contains("width:auto"),
        "single-axis height images must emit width:auto"
    );
    // VDOM JS also emits width:'1200',height:'800' for static raster <img> nodes.
    assert!(
        html.contains("width:'1200',height:'800',"),
        "VDOM JS must match SSR intrinsic width/height attributes"
    );
    // Incremental cache soundness: stamp-hit entry with `dims: None` reads once and populates `dims`.
    let compiled = contract::compile(src).unwrap();
    let plan = Plan::new(&compiled);
    let app_canon = dir.path().canonicalize().unwrap();
    let collect = |cached| {
        crate::assets::collect(
            &plan,
            &app_canon,
            None,
            &serde_json::Value::Null,
            cached,
            false,
            &mut crate::assets::Faces::new(false, Default::default()),
            &mut std::path::Path::canonicalize,
        )
        .unwrap()
    };
    let first = collect(None);
    assert_eq!(first.reads, 2);
    assert_eq!(first.dims().get("assets/photo.png"), Some(&(1200, 800)));
    assert_eq!(first.dims().get("assets/diagram.svg"), None);
    let second = collect(Some(&first.fingerprints));
    assert_eq!(
        second.reads, 0,
        "populated dims cache must hit with zero reads"
    );
    let mut stale = first.fingerprints.clone();
    stale.get_mut("assets/photo.png").unwrap().dims = None;
    let third = collect(Some(&stale));
    assert_eq!(
        third.reads, 1,
        "stale cache entry missing dims must re-read once"
    );
    assert_eq!(third.dims().get("assets/photo.png"), Some(&(1200, 800)));
}

#[test]
fn seeded_tx_authoring_shorthands_compile() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(
        dir.path().join("app.json"),
        r#"{"name":"Short","app":{"id":"test.short","name":"Short"}}"#,
    )
    .unwrap();
    std::fs::write(
        dir.path().join("views.contract"),
        concat!(
            "fn label() -> string = \"Ready\"\n",
            "component Badge\n",
            "  view\n",
            "    text label()\n",
        ),
    )
    .unwrap();
    std::fs::write(
        dir.path().join("app.contract"),
        concat!(
            "use Badge, label from \"./views.contract\"\n\n",
            "style Card\n",
            "  padding=\"10px 18px\"\n",
            "  margin=\"0 auto\"\n",
            "  border=\"1px solid #e2e8f0\"\n",
            "  border-bottom=\"1px solid #e2e8f0\"\n",
            "  border-radius=10\n",
            "  gap=12\n\n",
            "component App\n",
            "  state open: bool = false\n",
            "  state email: string = \"\"\n",
            "  action toggle\n",
            "    open = !open\n",
            "  action setEmail(v: string)\n",
            "    email = v\n",
            "  action send\n",
            "    open = true\n",
            "  view\n",
            "    column class=Card\n",
            "      Badge()\n",
            "      text label()\n",
            "      input type=\"email\" value=email input=setEmail submit=send aria-label=\"Email\"\n",
            "      button press=toggle\n",
            "        text \"Toggle\"\n",
            "      if open\n",
            "        for item in [\"One\", \"Two\"] key=item\n",
            "          text item\n",
        ),
    )
    .unwrap();
    let out = dir.path().join("out");
    crate::tests::publish(dir.path(), &out);
}

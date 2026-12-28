use super::*;

#[test]
fn seeded_image_domains_must_be_complete_and_local() {
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let sample = app("apple-images").0.join("assets/sample.png");
    let source = r#"type Photo = { id: number, asset: string }
component App:
  derive rows = [Photo(id=1, asset="assets/a.png"), Photo(id=2, asset="assets/b.png")]
  view:
    column:
      for row in rows key=row.id:
        image row.asset
"#;
    let choices = r#"component App:
  state on = false
  action swap:
    on = !on
  view:
    column:
      button "Swap" press=swap
      image (on ? "assets/a.png" : "assets/b.png")
"#;
    let guarded = r#"type Photo = { id: number, asset: string }
component App:
  state on = false
  derive rows = [Photo(id=1, asset="assets/a.png"), Photo(id=2, asset="assets/b.png")]
  action swap:
    on = !on
  view:
    column:
      button "Swap" press=swap
      for row in rows key=row.id:
        if on:
          image row.asset
"#;
    for text in [source, guarded, choices] {
        let plan = contract::compile(text).unwrap();
        std::fs::copy(&sample, assets.join("a.png")).unwrap();
        assert!(describe(root.path(), &plan, false).is_err());
        std::fs::copy(&sample, assets.join("b.png")).unwrap();
        let info = describe(root.path(), &plan, false).unwrap();
        assert_eq!(info.images.files.len(), 2);
        assert!(!info.images.remote());
        std::fs::remove_file(assets.join("b.png")).unwrap();
        let (mut loaded, plan) = decode(&encode(&info, &plan).unwrap()).unwrap();
        loaded.images.files.remove("assets/b.png");
        assert!(decode(&encode(&loaded, &plan).unwrap()).is_err());
        for invalid in [
            "assets/../a.png",
            "https://sample.invalid/a.png",
            "file:///a.png",
        ] {
            let plan = contract::compile(&text.replace("assets/b.png", invalid)).unwrap();
            assert!(describe(root.path(), &plan, false).is_err(), "{invalid}");
        }
    }
    std::fs::copy(&sample, assets.join("b.png")).unwrap();
    let dynamic = source.replace("derive rows =", "state rows: Photo[] =");
    assert!(describe(root.path(), &contract::compile(&dynamic).unwrap(), false).is_err());
}

#[test]
fn seeded_a_camera_file_keeps_the_case_of_its_name() {
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let mut jpeg = Vec::new();
    image::codecs::jpeg::JpegEncoder::new(&mut jpeg)
        .encode(&[90; 16 * 8 * 3], 16, 8, image::ExtendedColorType::Rgb8)
        .unwrap();
    jpeg.extend(b"a camera's own records");
    let png = std::fs::read(app("apple-images").0.join("assets/sample.png")).unwrap();
    let svg = br##"<svg viewBox="0 0 8 8"><path d="M0 0H8V8Z" fill="#f00"/></svg>"##;
    let heic = include_bytes!("../photos/quarters.heic");
    let files: [(&str, &[u8]); 4] = [
        ("DSC_0001.JPG", &jpeg),
        ("IMG_0002.PNG", &png),
        ("IMG_0003.HEIC", heic),
        ("Logo.SVG", svg),
    ];
    let mut source = "component App:\n  view:\n    column:\n".to_owned();
    for (name, bytes) in files {
        std::fs::write(assets.join(name), bytes).unwrap();
        source += &format!("      image \"assets/{name}\" alt=\"\"\n");
    }
    let plan = contract::compile(&source).unwrap();
    let info = describe(root.path(), &plan, false).unwrap();
    assert!(info.images.photos());
    let (loaded, _) = decode(&encode(&info, &plan).unwrap()).unwrap();
    let images = loaded.images.files;
    assert!(images
        .keys()
        .eq(files.map(|(name, _)| format!("assets/{name}")).iter()));
    let photo = exact_linux_api::png(&images["assets/DSC_0001.JPG"]).unwrap();
    assert_eq!((photo.width, photo.height), (16, 8));
    assert_eq!(images["assets/IMG_0003.HEIC"], heic);
    assert!(exact_linux_api::illustration(&images["assets/Logo.SVG"]).is_ok());
}

#[test]
fn seeded_label_images_are_known_in_a_shared_row() {
    let root = tempfile::tempdir().unwrap();
    std::fs::create_dir(root.path().join("assets")).unwrap();
    let sample = app("apple-images").0.join("assets/sample.png");
    std::fs::copy(&sample, root.path().join("assets/a.png")).unwrap();
    let path = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../contract/reference/docs/patterns/dashboard/label_images.contract");
    // Four calls are enough for the compiler to keep one row and give it each call's content.
    for (calls, shared) in [(1, false), (4, true)] {
        let calls = "      IconLabels(items=stats)\n".repeat(calls);
        let source = format!(
            r#"use IconLabel, IconLabels from "./parts.contract"

component App:
  derive stats = [IconLabel(symbol="symbol:book", title="Learned"), IconLabel(symbol="assets/a.png", title="Due")]
  view:
    column:
{calls}"#
        );
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(&path, source);
        let plan = match session.check_target(&path, Some("linux"), &mut Default::default()) {
            Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
            Ok(_) => panic!("no collection"),
            Err(errors) => panic!("{errors:?}"),
        };
        assert_eq!(!plan.component_use_frames.is_empty(), shared);
        let info = describe(root.path(), &plan, false).unwrap();
        assert!(info.images.files.contains_key("assets/a.png"));
        assert!(!info.images.remote());
    }
}

#[test]
fn seeded_viewport_stays_live_without_a_network_provider() {
    let source = r#"type Viewport = { width: number, height: number, devicePosture: string }
component App:
  resource viewport = exactViewport() as shape Viewport
  view:
    main interactive-widget="resizes-content":
      text `${viewport.width}x${viewport.height} ${viewport.devicePosture}` testId="facts"
"#;
    let plan = contract::compile(source).unwrap();
    let root = tempfile::tempdir().unwrap();

    for other in ["resizes-visual", "overlays-content"] {
        let plan = contract::compile(&source.replace("resizes-content", other)).unwrap();
        assert!(describe(root.path(), &plan, false).is_err());
    }
    let info = describe(root.path(), &plan, false).unwrap();
    assert_eq!(info.provider(&plan), Provider::Plain);
    let (_, plan) =
        exact_linux_api::decode_desktop::<false, false>(&encode(&info, &plan).unwrap()).unwrap();
    let mut host: exact_linux::Host =
        exact_linux::Host::boot(plan, "/", (), (), (600, 400)).unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("facts").as_deref(), Some("600x400 continuous"));
    host.resize((710, 502)).unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("facts").as_deref(), Some("710x502 continuous"));
}

#[test]
fn seeded_button_preserves_a_tab_symbol_and_separate_card_labels() {
    let plan = contract::compile(
        r#"component App:
  state n = 0
  action pick:
    n = n + 1
  view:
    row role="tablist" height=44:
      button role="tab" aria-selected=true press=pick testId="tab" flex=1:
        image "symbol:home"
        text "Home"
      button press=pick testId="card" display="flex" flex-direction="column" gap=3 align-items="flex-start" background-color="AccentColor" text-align="start" padding=12 border-radius=12 box-sizing="border-box":
        text "Title" font-size=16 font-weight=600 color="AccentColorText"
        text "Summary" font-size=13 color="AccentColorText"
"#,
    )
    .unwrap();
    let mut host: exact_linux::Host = exact_linux::Host::boot_product(
        plan,
        "/",
        (),
        (),
        (360, 440),
        exact_linux_api::desktop_links(),
    )
    .unwrap();
    host.frame().unwrap();
    let card = host.find("card").unwrap();
    assert_eq!(
        exact_scene::Kind::of(host.snapshot().item(card).unwrap().node.kind),
        Some(exact_scene::Kind::Pressable)
    );
    assert!(!exact_linux::paint::single_caption(host.snapshot(), card));
    let tab = host.find("tab").unwrap();
    let children = &host.snapshot().item(tab).unwrap().children;
    assert_eq!(children.len(), 2);
    assert_eq!(
        exact_linux::paint::button_symbol(host.snapshot(), host.companion(), tab),
        Some(children[0])
    );
    assert_eq!(exact_linux::paint::label(host.snapshot(), tab), "Home");
}

#[test]
fn seeded_app_owned_views_require_their_native_packages() {
    use exact_module_schema::{codegen, local, Target};
    for name in ["shop", "badge", "stocktake", "frame"] {
        let (root, plan) = app(name);
        let why = describe(&root, &plan, false).unwrap_err();
        let missing = if exact_core_plan::clipboard_writer_required(&plan) {
            "command.copyText"
        } else {
            "app-owned modules"
        };
        assert!(why.contains(missing), "{name}: {why}");
        let release = local::inspect(&root, &plan, Target::Linux).unwrap();
        for package in release.implementations.keys() {
            let schema = local::load(&root, package, Target::Linux).unwrap();
            codegen::generate_linux(&schema).unwrap();
        }
    }
}

#[test]
fn seeded_clipboard_writes_require_an_active_foreground_press() {
    use exact_module_schema::{codegen, local, Target};
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/stocktake");
    let mut schema = local::load(&root, "local/pasteboard", Target::Linux).unwrap();
    assert_eq!(
        local::linux_access(&schema).unwrap(),
        local::LinuxAccess::ClipboardWrite
    );
    codegen::generate_linux(&schema).unwrap();
    schema.operations[0].requires_foreground = false;
    assert!(codegen::generate_linux(&schema).is_err());
    schema.operations[0].requires_foreground = true;
    schema.operations[0].requires_user_activation = false;
    assert!(codegen::generate_linux(&schema).is_err());
}

#[test]
fn seeded_bundled_files_are_binary_ordered_and_bounded() {
    use serde_json::json;
    use sha2::{Digest, Sha256};

    let root = app("apple-images").0;
    let plan = contract::compile(
        "component App:\n  view:\n    row:\n      image \"symbol:bag-fill\"\n      image \"assets/sample.png\"\n",
    ).unwrap();
    let info = describe(&root, &plan, false).unwrap();
    let files = &info.images.files;
    let package = encode(&info, &plan).unwrap();
    let (copy, _) = decode(&package).unwrap();
    assert_eq!(&copy.images.files, files);
    let mut parts = package[32..].splitn(2, |&b| b == b'\n');
    let header: serde_json::Value = serde_json::from_slice(parts.next().unwrap()).unwrap();
    let body = parts.next().unwrap();
    let png = &files["assets/sample.png"];
    let glyph = &files["symbol:bag-fill"];
    let expected = json!([
        ["assets/sample.png", png.len()],
        ["symbol:bag-fill", glyph.len()]
    ]);
    assert_eq!(header["files"], expected);
    assert!(header["app"]["images"].get("files").is_none());
    assert_eq!(
        body,
        [png.as_slice(), glyph.as_slice(), &plan.encode()].concat()
    );

    let mut damaged = package.clone();
    damaged[package.len() - body.len()] ^= 1;
    assert_eq!(decode(&damaged).err().unwrap(), "damaged Linux application");

    let reject = |h: serde_json::Value, data: &[u8]| {
        let mut body = serde_json::to_vec(&h).unwrap();
        body.push(b'\n');
        body.extend_from_slice(data);
        let mut stamped = Sha256::digest(&body).to_vec();
        stamped.extend(body);
        decode(&stamped).err().unwrap()
    };
    let mut inline = header.clone();
    inline["app"]["images"]["files"] = json!({"assets/sample.png": [1]});
    reject(inline, body);
    assert!(reject(header.clone(), &body[..png.len() - 1]).contains("truncated"));
    let mut reversed = header.clone();
    reversed["files"].as_array_mut().unwrap().reverse();
    let swapped = [glyph.as_slice(), png.as_slice(), &plan.encode()].concat();
    reject(reversed, &swapped);
    let mut duplicate = header.clone();
    duplicate["files"]
        .as_array_mut()
        .unwrap()
        .insert(0, expected[0].clone());
    reject(duplicate, &[png.as_slice(), body].concat());
    let mut oversized = header.clone();
    oversized["files"][0][1] = json!(8 * 1024 * 1024 + 1);
    assert!(reject(oversized, body).contains("8 MiB"));
    let mut excessive = header;
    let limit = 8 * 1024 * 1024;
    excessive["files"] = json!([["a", limit], ["b", limit], ["c", 1]]);
    assert!(reject(excessive, body).contains("16 MiB"));
}

#[test]
fn seeded_image_admission_reads_every_row_and_the_end_of_the_file() {
    fn gray(width: u32, height: u32) -> Vec<u8> {
        let mut bytes = Vec::new();
        let encoder = png::Encoder::new(&mut bytes, width, height);
        let mut writer = encoder.write_header().unwrap();
        writer
            .write_image_data(&vec![0; (width * height) as usize])
            .unwrap();
        writer.finish().unwrap();
        bytes
    }

    let root = app("apple-images").0;
    let plan =
        contract::compile("component App:\n  view:\n    image \"assets/sample.png\"\n").unwrap();
    let mut info = describe(&root, &plan, false).unwrap();
    let mut accepts = |bytes| {
        info.images.files.insert("assets/sample.png".into(), bytes);
        decode(&encode(&info, &plan).unwrap()).is_ok()
    };
    let complete = gray(2, 2);
    assert!(accepts(complete.clone()));
    // Keep the signature, IHDR and its checksum valid but supply only one row.
    let mut short = gray(2, 1);
    short[..33].copy_from_slice(&complete[..33]);
    assert!(!accepts(short));
    assert!(!accepts(complete[..complete.len() - 12].to_vec()));
}

fn gallery(names: &[&str]) -> tempfile::TempDir {
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    for (i, name) in names.iter().enumerate() {
        let mut data = Vec::new();
        let mut writer = png::Encoder::new(&mut data, 512, 512)
            .write_header()
            .unwrap();
        writer.write_image_data(&vec![i as u8; 512 * 512]).unwrap();
        writer.finish().unwrap();
        std::fs::write(assets.join(name), data).unwrap();
    }
    root
}

#[test]
fn seeded_image_admission_finishes_both_large_readers_and_the_last_unpaired_file() {
    let names = ["a.png", "b.png", "c.png"];
    let root = gallery(&names);
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      image "assets/a.png"
      image "assets/b.png"
      image "assets/c.png"
"#,
    )
    .unwrap();
    let mut app = describe(root.path(), &plan, false).unwrap();
    let load = |app: &exact_linux_api::App| {
        exact_linux_api::open_window::<false, false>(&encode(app, &plan).unwrap())
    };
    let (mut window, _) = load(&app).unwrap();
    for (index, name) in names.iter().enumerate() {
        let path = format!("assets/{name}");
        let ready = window
            .images
            .take_initial(&path)
            .expect("first-frame pixels");
        assert_eq!((ready.width, ready.height), (512, 512));
        let v = index as u8;
        assert_eq!(ready.rgba, [v, v, v, 255].repeat(512 * 512));
        assert!(window.images.take_initial(&path).is_none());
    }
    let (mut ordinary, _) = decode(&encode(&app, &plan).unwrap()).unwrap();
    assert!(ordinary.images.take_initial("assets/a.png").is_none());
    let (mut changed, _) = load(&app).unwrap();
    changed.images.files.get_mut("assets/a.png").unwrap()[34] ^= 1;
    assert!(changed.images.take_initial("assets/a.png").is_none());
    changed.images.finish_initial();
    assert!(changed.images.take_initial("assets/b.png").is_none());
    for name in names {
        let path = format!("assets/{name}");
        let bytes = app.images.files.get_mut(&path).unwrap();
        let end = bytes.pop().unwrap();
        let error = decode(&encode(&app, &plan).unwrap()).unwrap_err();
        assert!(error.contains(&path), "{error}");
        let error = load(&app).err().expect("truncated IEND");
        assert!(error.contains(&path), "{error}");
        app.images.files.get_mut(&path).unwrap().push(end);
    }
}

#[test]
fn seeded_image_admission_keeps_conditional_and_changing_sources_lazy() {
    let root = gallery(&["a.png", "b.png", "c.png", "d.png"]);
    std::fs::copy(
        root.path().join("assets/a.png"),
        root.path().join("assets/e.png"),
    )
    .unwrap();
    let plan = contract::compile(
        r#"component App:
  state on = false
  view:
    column:
      image "assets/a.png"
      if on:
        image "assets/b.png"
      image (on ? "assets/c.png" : "assets/d.png")
      image "assets/e.png"
"#,
    )
    .unwrap();
    let app = describe(root.path(), &plan, false).unwrap();
    let bytes = encode(&app, &plan).unwrap();
    let (mut window, _) = exact_linux_api::open_window::<false, false>(&bytes).unwrap();
    assert!(window.images.take_initial("assets/a.png").is_some());
    // The two identical files share the first file's pixels.
    for path in [
        "assets/b.png",
        "assets/c.png",
        "assets/d.png",
        "assets/e.png",
    ] {
        assert!(window.images.take_initial(path).is_none(), "{path}");
    }
}

#[test]
fn seeded_image_budget_counts_pixels_even_for_an_unselected_source() {
    let dir = tempfile::tempdir().unwrap();
    let assets = dir.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let plan = contract::compile(
        r#"component App:
  state on = false
  view:
    column:
      image "assets/a.png"
      image (on ? "assets/b.png" : "assets/c.png")
"#,
    )
    .unwrap();
    let mut bytes = Vec::new();
    let mut encoder = png::Encoder::new(&mut bytes, 2048, 2048);
    encoder.set_depth(png::BitDepth::One);
    let mut writer = encoder.write_header().unwrap();
    writer.write_image_data(&vec![0; 2048 * 256]).unwrap();
    writer.finish().unwrap();
    for name in ["a.png", "b.png", "c.png"] {
        std::fs::write(assets.join(name), &bytes).unwrap();
    }
    let error = describe(dir.path(), &plan, false).unwrap_err();
    assert!(error.contains("8 megapixels"), "{error}");

    // The unselected file has the same length as the first, but a corrupt signature.
    bytes[0] ^= 1;
    std::fs::write(assets.join("b.png"), bytes).unwrap();
    let error = describe(dir.path(), &plan, false).unwrap_err();
    assert!(error.contains("assets/b.png"), "{error}");
}

#[test]
fn seeded_png_expansion_preserves_each_sample_and_alpha() {
    use png::ColorType::*;
    let colors = [1, 2, 3, 255, 4, 5, 6, 255];
    for (format, input, expected) in [
        (Rgb, &[1, 2, 3, 4, 5, 6][..], colors),
        (Rgba, &[1, 2, 3, 0, 4, 5, 6, 7], [1, 2, 3, 0, 4, 5, 6, 7]),
        (Grayscale, &[1, 5], [1, 1, 1, 255, 5, 5, 5, 255]),
        (GrayscaleAlpha, &[1, 7, 5, 0], [1, 1, 1, 7, 5, 5, 5, 0]),
    ] {
        let mut bytes = Vec::new();
        let mut encoder = png::Encoder::new(&mut bytes, 2, 1);
        encoder.set_color(format);
        let mut writer = encoder.write_header().unwrap();
        writer.write_image_data(input).unwrap();
        writer.finish().unwrap();
        let image = exact_linux_api::png(&bytes).unwrap();
        assert_eq!(image.rgba, expected, "{format:?}");
    }
}

#[test]
fn seeded_png_expansion_keeps_row_and_pass_order() {
    // Three by two grayscale pixels. The interlace passes deliver 1, 3, 2, 4, 5, 6.
    let interlaced = [
        137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 3, 0, 0, 0, 2, 8, 0,
        0, 0, 1, 207, 24, 9, 80, 0, 0, 0, 18, 73, 68, 65, 84, 120, 218, 99, 96, 100, 96, 102, 96,
        98, 96, 97, 101, 3, 0, 0, 78, 0, 22, 203, 83, 2, 208, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66,
        96, 130,
    ];
    let mut plain = Vec::new();
    let mut writer = png::Encoder::new(&mut plain, 3, 2).write_header().unwrap();
    writer.write_image_data(&[1, 2, 3, 4, 5, 6]).unwrap();
    writer.finish().unwrap();
    for file in [&plain[..], &interlaced[..]] {
        let image = exact_linux_api::png(file).unwrap();
        assert_eq!((image.width, image.height), (3, 2));
        let expected: Vec<_> = (1..=6).flat_map(|v| [v, v, v, 255]).collect();
        assert_eq!(image.rgba, expected);
        assert!(exact_linux_api::png(&file[..file.len() - 12]).is_err());
    }
}

#[test]
fn seeded_packaged_photo_keeps_its_file_and_its_limits() {
    let photos = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/photos");
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let packs = |from: &str, to: &str| {
        std::fs::copy(photos.join(from), assets.join(to)).unwrap();
        let view = format!("component App:\n  view:\n    image \"assets/{to}\"\n");
        let plan = contract::compile(&view).unwrap();
        let app = describe(root.path(), &plan, false)?;
        let (loaded, _) = decode(&encode(&app, &plan)?)?;
        assert!(loaded.images.photos());
        // The build has no decoder to rely on, so the file travels as it is.
        let kept = &loaded.images.files[&format!("assets/{to}")];
        assert!(*kept == std::fs::read(photos.join(from)).unwrap());
        Ok::<_, String>(())
    };
    packs("quarters.heic", "a.heic").unwrap();
    packs("quarters.heic", "a.heif").unwrap();
    packs("quarters.avif", "a.avif").unwrap();
    let large = packs("large.heic", "large.heic").unwrap_err();
    assert!(
        large.contains("assets/large.heic") && large.contains("6000 by 4000"),
        "{large}"
    );
    let photo = std::fs::read(photos.join("quarters.heic")).unwrap();
    let at = photo.windows(4).position(|w| w == b"ispe").unwrap();
    let mut unsized_photo = photo.clone();
    unsized_photo[at] = b'x';
    let png = app("apple-images").0.join("assets/sample.png");
    for bytes in [unsized_photo, std::fs::read(png).unwrap()] {
        std::fs::write(assets.join("b.heic"), bytes).unwrap();
        let plan = contract::compile("component App:\n  view:\n    image \"assets/b.heic\"\n");
        assert!(describe(root.path(), &plan.unwrap(), false).is_err());
    }
}

#[test]
fn seeded_photo_is_known_by_its_brands_and_sized_by_its_meta_box() {
    use exact_linux_api::{heif, heif_size};
    let photo: &[u8] = include_bytes!("../photos/quarters.heic");
    let size = Ok((128, 64));
    assert_eq!(heif_size(photo), size);
    let ispe = |version, side: u32| {
        let side = side.to_be_bytes();
        let head = [b"\0\0\0\x14ispe".as_slice(), &[version, 0, 0, 0]].concat();
        [&head[..], &side, &side].concat()
    };
    let wrapped = |kind: &[u8], data: &[u8], wide: bool| {
        let length = data.len() + if wide { 16 } else { 8 };
        let mut file = if wide { 1 } else { length as u32 }.to_be_bytes().to_vec();
        file.extend(kind);
        if wide {
            file.extend((length as u64).to_be_bytes());
        }
        file.extend(data);
        file
    };
    let brand = u32::from_be_bytes(photo[..4].try_into().unwrap()) as usize;
    let (head, rest) = photo.split_at(brand);
    // Compressed data can spell a size box, before or after the real one.
    for wide in [false, true] {
        let data = wrapped(b"mdat", &ispe(0, 9000), wide);
        assert_eq!(heif_size(&[head, &data, rest].concat()), size);
        assert_eq!(heif_size(&[photo, &data].concat()), size);
    }
    let meta = |data: &[u8]| heif_size(&[head, &wrapped(b"meta", data, false)].concat());
    assert_eq!(meta(&ispe(0, 64)), Ok((64, 64)));
    assert!(meta(&ispe(0, 9000)).is_err());
    assert!(
        meta(&ispe(1, 64)).is_err(),
        "an unknown version has no size"
    );
    for end in 0..photo.len() {
        let _ = heif_size(&photo[..end]);
    }
    for length in [0u32, 1, 2, 7, u32::MAX] {
        let _ = heif_size(&[head, &length.to_be_bytes(), b"free", &[0; 8]].concat());
        let _ = heif_size(&[head, &length.to_be_bytes(), b"free", &[255; 8]].concat());
    }

    let brands = |major: &[u8], other: &[u8]| {
        heif(&wrapped(
            b"ftyp",
            &[major, &[0; 4], b"mif1", other].concat(),
            false,
        ))
    };
    for codec in [b"heic", b"avif"] {
        assert!(brands(b"miaf", codec) && brands(b"mif1", codec));
        assert!(!brands(b"avis", codec) && !brands(b"mp42", codec));
    }
    assert!(!brands(b"miaf", b"jpeg"));
}

#[path = "../photos/large.rs"]
mod large;

#[test]
fn seeded_a_large_photo_is_packed_reduced_with_the_size_of_its_file() {
    let tmp = tempfile::tempdir().unwrap();
    std::fs::create_dir(tmp.path().join("assets")).unwrap();
    let file = tmp.path().join("assets/a.jpg");
    std::fs::write(&file, large::turned(&large::jpeg(4000, 3000), 6)).unwrap();
    let plan = contract::compile("component App:\n  view:\n    image \"assets/a.jpg\" alt=\"A\"\n")
        .unwrap();
    let info = describe(tmp.path(), &plan, false).unwrap();
    let (loaded, _) = decode(&encode(&info, &plan).unwrap()).unwrap();
    let images = &loaded.images;
    let packed = exact_linux_api::png(&images.files["assets/a.jpg"]).unwrap();
    assert_eq!((packed.width, packed.height), (1500, 2000));
    assert_eq!(images.natural["assets/a.jpg"], (3000, 4000));
    std::fs::write(&file, large::framed(&large::jpeg(64, 64), 0xc2, 4000, 3000)).unwrap();
    let error = describe(tmp.path(), &plan, false).unwrap_err();
    assert!(
        error.contains("assets/a.jpg") && error.contains("4 megapixels"),
        "{error}"
    );
}

#[test]
fn inline_symbols_have_art_even_when_a_theme_supplies_standalone_icons() {
    let star = r#"image "symbol:star-fill" width=12 height=10 aria-label="Starred""#;
    let component = format!("component Star:\n  view:\n    {star}\n");
    let arm = format!("if on:\n        text:\n          {star}");
    for (after, inside) in [("", star), (&component, "Star()"), ("", &arm)] {
        let plan = contract::compile(&format!(
            "component App:\n  state on = true\n  view:\n    text user-select=\"text\":\n      {inside}\n      text \" ready\"\n{after}"
        ))
        .unwrap();
        let root = tempfile::tempdir().unwrap();
        let app = describe(root.path(), &plan, false).unwrap();
        assert!(!app.images.files["symbol:star-fill"].is_empty(), "{inside}");
    }
}

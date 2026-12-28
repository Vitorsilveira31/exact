//! The PNG that a host takes from `icons` as the app's icon.
use contract::Manifest;
use std::fs;

/// The start of a PNG, up to the width in its first chunk.
fn png(width: u32) -> Vec<u8> {
    let start = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR".as_slice();
    [start, &width.to_be_bytes()].concat()
}

#[test]
fn a_host_takes_the_largest_png_for_its_purpose() {
    let dir = std::env::temp_dir().join(format!("contract-manifest-icons-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    let app = dir.join("app");
    fs::create_dir_all(app.join("assets")).unwrap();
    for width in [192, 512, 1024] {
        fs::write(app.join(format!("assets/{width}.png")), png(width)).unwrap();
    }
    fs::write(app.join("assets/text.png"), "text").unwrap();
    fs::write(dir.join("outside.png"), png(64)).unwrap();
    let pick = |icons: &str, purpose: &str| {
        let app_json = format!(r#"{{"app":{{"id":"test.icons","name":"Icons"}},"icons":{icons}}}"#);
        fs::write(app.join("app.json"), app_json).unwrap();
        Manifest::read(&app).unwrap().png_icon(&app, purpose)
    };

    let sizes = r#"[{"src":"assets/192.png"},{"src":"/assets/512.png"},{"src":"assets/logo.svg"},
        {"src":"assets/1024.png","purpose":"monochrome"}]"#;
    assert_eq!(pick(sizes, "any").unwrap(), Some(png(512)));
    let purposes = r#"[{"src":"assets/192.png","purpose":"maskable"},{"src":"assets/512.png","purpose":"any"}]"#;
    assert_eq!(pick(purposes, "maskable").unwrap(), Some(png(192)));
    assert_eq!(pick(purposes, "any").unwrap(), Some(png(512)));
    assert_eq!(pick(r#"[{"src":"assets/logo.svg"}]"#, "any").unwrap(), None);

    for (src, reason) in [
        ("assets/none.png", "cannot be read"),
        ("assets/text.png", "is not a PNG"),
        ("../outside.png", "is outside the app's folder"),
    ] {
        let error = pick(&format!(r#"[{{"src":"{src}"}}]"#), "any").unwrap_err();
        assert!(error.contains(src) && error.contains(reason), "{error}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn an_android_check_reads_the_tv_banner() {
    let dir = std::env::temp_dir().join(format!("contract-tv-banner-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(dir.join("assets")).unwrap();
    let draw = |name: &str, width: u32| {
        let mut bytes = Vec::new();
        let mut image = png::Encoder::new(&mut bytes, width, 180);
        image.set_color(png::ColorType::Grayscale);
        let mut image = image.write_header().unwrap();
        image
            .write_image_data(&vec![90; width as usize * 180])
            .unwrap();
        image.finish().unwrap();
        fs::write(dir.join("assets").join(name), bytes).unwrap();
    };
    draw("tv.png", 320);
    draw("wide.png", 640);
    let mut damaged = fs::read(dir.join("assets/tv.png")).unwrap();
    damaged.truncate(60);
    fs::write(dir.join("assets/damaged.png"), damaged).unwrap();
    fs::write(dir.join("assets/text.png"), "text").unwrap();
    let check = |television: &str| {
        let app_json = format!(
            r#"{{"app":{{"id":"test.tv","name":"TV"}},"host":{{"android":{television}}}}}"#
        );
        fs::write(dir.join("app.json"), app_json).unwrap();
        let manifest = Manifest::read(&dir)?;
        // Other hosts do not package the banner.
        manifest.check_files(&dir, "ios").unwrap();
        manifest.check_files(&dir, "android")?;
        Ok::<_, String>(manifest.television())
    };
    assert_eq!(check("{}"), Ok(false));
    assert_eq!(
        check(r#"{"television":{"banner":"assets/tv.png"}}"#),
        Ok(true)
    );
    for (television, reason) in [
        ("true", "television"),
        ("{}", "banner"),
        (
            r#"{"banner":"assets/tv.jpg"}"#,
            "Name a .png file under assets/",
        ),
        (r#"{"banner":"assets/none.png"}"#, "cannot be read"),
        (r#"{"banner":"assets/text.png"}"#, "is not a PNG"),
        (r#"{"banner":"assets/wide.png"}"#, "320 by 180"),
        (
            r#"{"banner":"assets/damaged.png"}"#,
            r#"the TV banner "assets/damaged.png" cannot be decoded"#,
        ),
    ] {
        let error = check(&format!(r#"{{"television":{television}}}"#)).unwrap_err();
        assert!(error.contains(reason), "{television}: {error}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_car_service_names_a_class_a_category_and_a_level() {
    let dir = std::env::temp_dir().join(format!("contract-car-{}", std::process::id()));
    fs::create_dir_all(&dir).unwrap();
    let check = |name: &str, category: &str, level: &str| {
        let text = format!(
            r#"{{"app":{{"id":"test.car","name":"Car"}},"host":{{"android":{{"carAppService":{{"name":"{name}","category":"{category}","minCarApiLevel":{level}}}}}}}}}"#
        );
        fs::write(dir.join("app.json"), text).unwrap();
        Manifest::read(&dir)
    };
    let class = "com.example.charge.ChargeCarService";
    for category in ["POI", "NAVIGATION", "WEATHER", "IOT", "MEDIA"] {
        check(class, category, "8").unwrap();
    }
    for category in ["CHARGING", "PARKING"] {
        let error = check(class, category, "1").unwrap_err();
        assert!(error.contains("Write POI"), "{error}");
    }
    for (name, category, level) in [
        ("ChargeCarService", "POI", "1"),
        (class, "poi", "1"),
        (class, "POI", "0"),
        (class, "POI", "9"),
        (class, "POI", "\"1\""),
    ] {
        assert!(
            check(name, category, level).is_err(),
            "{name} {category} {level}"
        );
    }
    fs::remove_dir_all(dir).unwrap();
}

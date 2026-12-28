#[test]
fn video_hashes_local_assets_and_wires_controlled_playback_runtime() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    std::fs::create_dir_all(app.join("assets")).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"name":"Clip","app":{"id":"dev.exact.clip","name":"Clip"}}"#,
    )
    .unwrap();
    std::fs::write(app.join("assets/clip.mp4"), b"fake-mp4-bytes").unwrap();
    std::fs::write(
        app.join("assets/poster.svg"),
        b"<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'></svg>",
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"component App
  state paused = true
  state current = 0
  action toggle
    paused = !paused
  action onTime(t: number)
    current = t
  view
    column
      video src="assets/clip.mp4" poster="assets/poster.svg" muted=true playsinline=true loop=true paused=paused timeupdate=onTime testId="player" width=320 height=180
      button press=toggle testId="toggle"
        text (paused ? "Play" : "Pause")
"#,
    )
    .unwrap();
    let out = temp.path().join("site");
    let html = crate::tests::publish(&app, &out);
    assert!(html.contains("<video"), "{html}");
    assert!(!html.contains("requestPictureInPicture"));
    assert!(!html.contains("pictureInPictureElement"));
    assert!(!html.contains("mediaSession"));
    assert!(!html.contains("mediaContinues"));
    assert!(html.contains("mediaSync("), "{html}");
    assert!(html.contains("mediaDestroyAll()"), "{html}");
    assert!(html.contains("mediaUnmount("), "{html}");
    assert!(html.contains("mediaSyncAll()"), "{html}");
    // Local video and poster assets are content-hashed and copied into out/assets/.
    let assets: Vec<_> = std::fs::read_dir(out.join("assets"))
        .unwrap()
        .map(|e| e.unwrap().file_name().to_string_lossy().into_owned())
        .collect();
    assert!(
        assets
            .iter()
            .any(|f| f.starts_with("clip.") && f.ends_with(".mp4")),
        "{assets:?}"
    );
    assert!(
        assets
            .iter()
            .any(|f| f.starts_with("poster.") && f.ends_with(".svg")),
        "{assets:?}"
    );
}

#[test]
fn a_player_keeps_the_files_of_its_sources() {
    let temp = tempfile::tempdir().unwrap();
    let page = |name: &str, view: &str| {
        let app = temp.path().join(name);
        std::fs::create_dir_all(app.join("assets")).unwrap();
        for file in ["a.mov", "a.webm", "b.webm"] {
            std::fs::write(app.join("assets").join(file), file).unwrap();
        }
        std::fs::write(
            app.join("app.json"),
            r#"{"name":"Clip","app":{"id":"dev.exact.clip","name":"Clip"}}"#,
        )
        .unwrap();
        std::fs::write(
            app.join("app.contract"),
            format!("component App:\n  state other = false\n  action swap:\n    other = !other\n  view:\n    column:\n{view}      button \"Swap\" press=swap\n"),
        )
        .unwrap();
        let out = temp.path().join(format!("{name}-site"));
        crate::tests::publish(&app, &out);
        std::fs::read_to_string(out.join("index.html")).unwrap()
    };
    let listed = page(
        "listed",
        "      video muted=true:\n        source \"assets/a.mov\" type=\"video/quicktime; codecs=hvc1\"\n        source src=(other ? \"assets/b.webm\" : \"assets/a.webm\") type=\"video/webm\"\n",
    );
    let at = |text: &str| {
        listed
            .find(text)
            .unwrap_or_else(|| panic!("{text}: {listed}"))
    };
    assert!(at("<video") < at("type=\"video/quicktime; codecs=hvc1\""));
    assert!(at("type=\"video/quicktime; codecs=hvc1\"") < at("type=\"video/webm\""));
    assert!(at("type=\"video/webm\"") < at("</video>"));
    let sources = &listed[at("<source")..at("</video>")];
    assert!(!sources.contains("</source>"), "{sources}");
    assert!(!sources.contains("display"), "{sources}");
    // Each file is a published one, also the one that no page shows yet.
    assert!(!sources.contains("\"assets/"), "{sources}");
    at("\"assets/b.webm\":\"assets/b.");
    // A player with one file carries nothing for several.
    let single = page("single", "      video \"assets/a.webm\" muted=true\n");
    for (page, several) in [(listed.as_str(), true), (single.as_str(), false)] {
        assert_eq!(page.contains("lastElementChild"), several);
        assert_eq!(page.contains("replaceChildren()"), several);
        assert_eq!(page.contains("new MutationObserver("), several);
    }
}

#[test]
fn fast_seek_needs_a_player() {
    let built = |command: &str, player: &str| {
        let source = format!(
            r#"component App:
  state other = "song"
  action start:
    {command}
  view:
    column:
      {player}
      box id="box"
      button "Start" id="run" press=start
"#
        );
        let manifest = r#"{"name":"Clip","app":{"id":"dev.exact.clip","name":"Clip"}}"#;
        let (dir, result) = crate::tests::build_app(manifest, &source, false);
        let html = std::fs::read_to_string(dir.path().join("out/index.html"));
        (html.unwrap_or_default(), format!("{:?}", result.findings))
    };
    let audio = r#"audio "https://example.com/song.mp3" id="song""#;
    let video = r#"video "https://example.com/movie.mp4" id=other"#;
    for (target, player) in [(r#""song""#, audio), ("other", audio), (r#""song""#, video)] {
        let (html, findings) = built(&format!("fastSeek({target}, 60)"), player);
        assert!(html.contains("function mediaSeek("), "{findings}");
    }
    for target in ["box", "absent"] {
        let (_, findings) = built(&format!(r#"fastSeek("{target}", 60)"#), audio);
        assert!(findings.contains("fastSeek needs a player"), "{findings}");
    }
    for command in [
        r#"fastSeek("run", 60)"#,
        r#"requestPictureInPicture("run")"#,
    ] {
        let (_, findings) = built(command, video);
        assert!(
            findings.contains("button") && findings.contains("run"),
            "{findings}"
        );
    }
    let input = r#"input type="file" id="upload" aria-label="Upload""#;
    for (command, repair) in [
        (r#"fastSeek("upload", 60)"#, "fastSeek needs a player"),
        (
            r#"requestPictureInPicture("upload")"#,
            "requestPictureInPicture needs a URL video",
        ),
    ] {
        let (_, findings) = built(command, input);
        assert!(
            findings.contains(repair) && findings.contains(crate::projection::nodes::FILE_INPUT),
            "{findings}"
        );
    }
    let (html, findings) = built(r#"other = "clip""#, audio);
    assert!(html.contains("mediaSync("), "{findings}");
    assert!(!html.contains("mediaSeek"));
}

#[test]
fn file_inputs_and_drops_report_no_failed_import() {
    let source = r#"component App:
  state problem = ""
  action failed(message: string):
    problem = message
  view:
    column:
      input type="file" error=failed aria-label="Import"
      text problem
"#;
    let manifest = r#"{"name":"Import","app":{"id":"dev.exact.import","name":"Import"}}"#;
    let drop = source
        .replace(
            "input type=\"file\"",
            "view dropAccept=\".csv\" drop=received",
        )
        .replace("  view:", "  action received:\n    problem = \"\"\n  view:");
    let files = source.replace("error=", "webkitdirectory=false error=");
    for app in [source, &drop, &files] {
        let (_dir, result) = crate::tests::build_app(manifest, app, false);
        let findings = format!("{:?}", result.findings);
        assert!(findings.contains("it reports no `error`"), "{findings}");
    }
}

#[test]
fn a_folder_input_reports_a_folder_with_too_many_files() {
    let source = r#"component App:
  state problem = ""
  action received(files: Picked[]):
    problem = ""
  action failed(message: string):
    problem = message
  view:
    column:
      input type="file" webkitdirectory=true change=received error=failed aria-label="Import"
      text problem
"#;
    let page = |source: &str| {
        let dir = tempfile::tempdir().unwrap();
        let app = dir.path();
        std::fs::create_dir_all(app.join("modules/web")).unwrap();
        for (file, text) in [
            (
                "modules/web/index.mjs",
                "export const implementation = () => ({pickFiles: () => []});",
            ),
            (
                "app.json",
                r#"{"app":{"id":"dev.exact.import","name":"Import"},"modules":["app-sources"]}"#,
            ),
            ("app.contract", source),
        ] {
            std::fs::write(app.join(file), text).unwrap();
        }
        crate::tests::publish(app, &app.join("out"))
    };
    // No script records the `error` of a player for it. The page is that of any other listener.
    let html = page(source);
    assert!(html.contains("p0=e.message;"), "{html}");
    assert!(
        !html.contains("mediaError") && !html.contains("_media"),
        "{html}"
    );
    let source = source.replace("= message", "= \"no\"");
    let cancel = source
        .replace("(message: string)", "")
        .replace("error=", "cancel=");
    let (error, cancel) = (page(&source), page(&cancel));
    let error = error
        .replace("const p0=e.message;", "")
        .replace("\"error\"", "\"cancel\"");
    assert_eq!(error, cancel);
}

#[test]
fn media_refuses_javascript_and_data_src_urls() {
    for bad in [
        "javascript:alert(1)",
        "data:video/mp4;base64,AAAA",
        "//evil.example/a.mp4",
    ] {
        assert!(
            crate::projection::props::media_url(bad).is_err(),
            "expected refusal for {bad}"
        );
    }
    assert!(crate::projection::props::media_url("https://example.com/a.mp4").is_ok());
    assert!(crate::projection::props::media_url("assets/a.mp4").is_ok());
}

#[test]
#[ignore = "invoked by web/tests/media-native-views-browser.test.mjs"]
fn export_site_for_browser_test() {
    let app = std::path::PathBuf::from(std::env::var("EXACT_BROWSER_APP").unwrap());
    let out = std::path::PathBuf::from(std::env::var("EXACT_BROWSER_OUT").unwrap());
    crate::tests::publish(&app, &out);
    if std::env::var("EXACT_BROWSER_EMBED").as_deref() == Ok("true") {
        let build = crate::tests::options(&app, &out.join("embed"));
        let result = crate::build_embed(&build, &Default::default());
        assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    }
}

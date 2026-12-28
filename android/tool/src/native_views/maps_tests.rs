//! The map's staging, and its view over doubles of MapLibre's classes.

use super::{android_plan, ran_with_kotlin, stage_package, tools};
use crate::native_views::{check_manifests, push, stage_android_native_views};
use std::collections::BTreeSet;
use std::fs;
use std::path::{Path, PathBuf};

const PACKAGE: &str = "package exact.modules.exact_maps\n";
const STYLE: &str = "https://example.com/style.json";

fn package() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/maps")
}

/// A copy of the example app with one of its sources and a style that Android accepts.
fn app(parent: &Path, source: &str, style: &str, assets: &str) -> PathBuf {
    let places = package().join("tests/places");
    let app = parent.join("app");
    fs::create_dir_all(app.join("assets")).unwrap();
    fs::copy(places.join(source), app.join("app.contract")).unwrap();
    for name in ["cafe.png", "cafe-on.png", "places.geojson"] {
        fs::copy(
            places.join("assets").join(name),
            app.join("assets").join(name),
        )
        .unwrap();
    }
    fs::write(app.join("assets/style.json"), "{}").unwrap();
    let config = fs::read_to_string(places.join("app.json")).unwrap();
    assert_eq!(config.matches("\"/style.json\"").count(), 1);
    let config = config
        .replace("\"/style.json\"", &format!("{style:?}"))
        .replacen('{', &format!("{{\"assets\": {assets},"), 1);
    fs::write(app.join("app.json"), config).unwrap();
    app
}

#[test]
fn a_map_needs_a_style_that_an_installed_app_can_read() {
    let mut records = BTreeSet::new();
    for (style, assets, expected) in [
        (STYLE, "[]", None),
        ("assets/style.json", r#"["assets/style.json"]"#, None),
        ("assets/style.json", r#"["assets"]"#, None),
        ("assets/style.json", "[]", Some("to `assets` in app.json")),
        ("/style.json", "[]", Some("the whole https:// address")),
        ("https://", "[]", Some("the whole https:// address")),
        (
            "http://example.com/style.json",
            "[]",
            Some("the whole https:// address"),
        ),
        (
            "assets/none.json",
            r#"["assets"]"#,
            Some("the whole https:// address"),
        ),
        (
            "assets/../app.json",
            r#"["assets"]"#,
            Some("without `..` in its path"),
        ),
    ] {
        let dir = tempfile::tempdir().unwrap();
        let app = app(dir.path(), "camera.contract", style, assets);
        let plan = android_plan(&app);
        assert_eq!(Vec::from_iter(push::recorded(&plan)), ["@exact/maps"]);
        let checked = check_manifests(&plan, &app, 29);
        let Some(expected) = expected else {
            checked.unwrap();
            records.insert(push::record(&app, &plan).unwrap());
            continue;
        };
        let staged = stage_android_native_views(&plan, &app, &dir.path().join("out")).map(drop);
        for error in [checked, staged].map(Result::unwrap_err) {
            assert!(error.contains(expected), "{style}: {error}");
        }
    }
    assert_eq!(records.len(), 2, "the record leaves the style out");
}

#[test]
fn a_file_of_points_has_to_be_in_the_app() {
    let dir = tempfile::tempdir().unwrap();
    let mut records = BTreeSet::new();
    for (index, (source, assets, listed)) in [
        ("points.contract", "[]", false),
        ("points.contract", r#"["assets"]"#, true),
        ("app.contract", "[]", true),
    ]
    .into_iter()
    .enumerate()
    {
        let app = app(&dir.path().join(index.to_string()), source, STYLE, assets);
        let plan = android_plan(&app);
        let checked = check_manifests(&plan, &app, 29);
        if listed {
            checked.unwrap();
            records.insert(push::record(&app, &plan).unwrap());
        } else {
            let error = checked.unwrap_err();
            assert!(
                error.contains("\"assets/places.geojson\" to `assets`"),
                "{error}"
            );
        }
    }
    assert_eq!(records.len(), 2, "the record leaves the points out");

    // A path that another native view gets is not the map's to check.
    let listed = r#"["assets/places.geojson"]"#;
    let app = app(&dir.path().join("two"), "points.contract", STYLE, listed);
    let edit = |file: &str, from: &str, to: &str| {
        let text = fs::read_to_string(app.join(file)).unwrap();
        assert_eq!(text.matches(from).count(), 1, "{file}: {from}");
        fs::write(app.join(file), text.replace(from, to)).unwrap();
    };
    fs::create_dir_all(app.join("modules/film/android")).unwrap();
    let module = "module:\n  view film-box:\n    prop src: string\n";
    fs::write(app.join("modules/film/module.contract"), module).unwrap();
    let kotlin = "package exact.local.film\n// fun exactModule(\n";
    fs::write(app.join("modules/film/android/Film.kt"), kotlin).unwrap();
    edit(
        "app.json",
        "\"@exact/maps\"]",
        "\"@exact/maps\", \"local/film\"]",
    );
    edit(
        "app.contract",
        "component App:",
        "use film-box from \"local/film\"\n\ncomponent App:",
    );
    let film = "      text selected\n      film-box src=\"assets/film.json\" height=40\n";
    edit("app.contract", "      text selected\n", film);
    check_manifests(&android_plan(&app), &app, 29).unwrap();
}

/// The paths of `src` are what the plan writes, joined or not. The map reports the others when it
/// opens them.
#[test]
fn each_file_that_a_map_can_choose_has_to_be_in_the_app() {
    const EAST: &str = r#"["assets/east.geojson"]"#;
    const BOTH: &str = r#"["assets/east.geojson", "assets/west.geojson"]"#;
    const WEST: Option<&str> = Some("Add \"assets/west.geojson\" to `assets`");
    let choice = r#"("assets/" + (kind == "" ? "east.geojson" : "west.geojson"))"#;
    let part = "`assets/${side}.geojson`";
    let twice = r#"("assets/" + (kind == "" ? "east/" : "west/") + (kind == "" ? "east" : "west") + ".geojson")"#;
    for (src, assets, missing) in [
        (choice, EAST, WEST),
        (choice, BOTH, None),
        (
            r#"("assets/" + (kind == "" ? "east.geojson" : "../app.json"))"#,
            r#"["assets"]"#,
            Some("Invalid map-points path \"assets/../app.json\""),
        ),
        (
            r#"("assets/" + "../missing.json")"#,
            r#"["assets"]"#,
            Some("Invalid map-points path \"assets/../missing.json\""),
        ),
        (
            r#"("assets/" + "./west.geojson")"#,
            r#"["assets"]"#,
            Some("Invalid map-points path \"assets/./west.geojson\""),
        ),
        (
            r#"("assets/" + "/west.geojson")"#,
            r#"["assets"]"#,
            Some("Invalid map-points path \"assets//west.geojson\""),
        ),
        (
            r#"("assets/" + "dir\\west.geojson")"#,
            r#"["assets"]"#,
            Some(r#"Invalid map-points path "assets/dir\\west.geojson""#),
        ),
        (
            r#"("assets/" + (kind == "" ? "east.geojson" : "../secret.txt"))"#,
            r#"["assets"]"#,
            Some("Invalid map-points path \"assets/../secret.txt\""),
        ),
        (r#"("assets/" + area)"#, EAST, None),
        // The condition keeps the empty start of `area` out of this path.
        (
            r#"(area == "" ? "assets/east.geojson" : `assets/${area}/west.geojson`)"#,
            r#"["assets/east.geojson", "assets/west"]"#,
            None,
        ),
        (part, EAST, WEST),
        (part, BOTH, None),
        ("(\"assets/\" + file)", EAST, WEST),
        ("(\"assets/\" + file)", BOTH, None),
        (
            r#"("assets/" + (kind == "" ? "east" : "north") + ".geojson")"#,
            r#"["assets"]"#,
            Some("no file \"assets/north.geojson\""),
        ),
        // Both choices follow `kind`, so no path mixes the two sides.
        (twice, "[\"assets/east\", \"assets/west\"]", None),
        // The condition can keep the start of `side` out of this path.
        (
            r#"(side == "east" ? "assets/east.geojson" : `assets/${side}/shops.geojson`)"#,
            EAST,
            None,
        ),
        // Nothing in the plan says which file it is.
        ("(\"assets/\" + typed)", EAST, None),
    ] {
        let dir = tempfile::tempdir().unwrap();
        let app = app(dir.path(), "points.contract", STYLE, assets);
        for side in ["east", "west"] {
            let points = app.join("assets/places.geojson");
            fs::copy(&points, app.join(format!("assets/{side}.geojson"))).unwrap();
            fs::create_dir(app.join("assets").join(side)).unwrap();
            fs::copy(&points, app.join(format!("assets/{side}/{side}.geojson"))).unwrap();
        }
        let entry = app.join("app.contract");
        let mut source = fs::read_to_string(&entry).unwrap();
        for (from, to) in [
            ("src=\"assets/places.geojson\"", &*format!("src={src}")),
            (
                "  state kind = \"\"\n",
                "  state kind = \"\"\n  state side = \"east\"\n  state area = \"\"\n  state typed = \"\"\n  derive file = (kind == \"\" ? \"east.geojson\" : \"west.geojson\")\n  action turn:\n    side = \"west\"\n    area = \"west\"\n",
            ),
            (
                "      text selected\n",
                "      text selected\n      input bind=typed aria-label=\"File\"\n      button \"Turn\" press=turn\n",
            ),
        ] {
            assert_eq!(source.matches(from).count(), 1, "{from}");
            source = source.replace(from, to);
        }
        fs::write(&entry, source).unwrap();
        let checked = check_manifests(&android_plan(&app), &app, 29);
        match missing {
            Some(expected) => {
                let error = checked.unwrap_err();
                assert!(error.contains(expected), "{src} {assets}: {error}");
            }
            None => checked.unwrap_or_else(|error| panic!("{src} {assets}: {error}")),
        }
    }
}

/// Each edit removes one rule of the view. The test refuses it with the message.
const SEEDS: &[(&str, &str, &str, &str)] = &[
    (
        "MapProvider.kt",
        "if (requested == null) throw error",
        "",
        "an invalid first center opened a map",
    ),
    (
        "MapProvider.kt",
        ".textureMode(true)",
        "",
        "the map ignores the clip of its parents",
    ),
    (
        "MapProvider.kt",
        "if (size.first == 0 || size.second == 0) return",
        "",
        "the map opened without a size",
    ),
    (
        "MapProvider.kt",
        "version >= 0x30000",
        "version > 0",
        "the map opened without OpenGL ES 3",
    ),
    (
        "MapProvider.kt",
        "== Configuration.UI_MODE_NIGHT_YES",
        "== 0",
        "another color in mode 33",
    ),
    (
        "MapProvider.kt",
        "0xfff8fafc",
        "0L",
        "another color in mode 17",
    ),
    (
        "MapProvider.kt",
        "this.map === map && !MapLibre",
        "!MapLibre",
        "the map reported [",
    ),
    (
        "MapProvider.kt",
        "this.map === map && !MapLibre.isConnected()",
        "false",
        "no single unavailable arrived",
    ),
    (
        "MapProvider.kt",
        "this.map === map && !MapLibre.isConnected()",
        "true",
        "the map reported [",
    ),
    (
        "MapProvider.kt",
        "isRotateGesturesEnabled = false",
        "",
        "a gesture can turn the map",
    ),
    (
        "MapProvider.kt",
        "512 * 2.0.pow(camera.zoom)",
        "256 * 2.0.pow(camera.zoom)",
        "the edge on the antimeridian is not 180",
    ),
    (
        "MapProvider.kt",
        "if (full || east == -180.0) 180.0 else east",
        "if (full) 180.0 else east",
        "the edge on the antimeridian is not 180",
    ),
    (
        "MapProvider.kt",
        "(1 - 2 * y.coerceIn(0.0, 1.0))",
        "(1 - 2 * y)",
        "the edges lie past the world",
    ),
    (
        "MapProvider.kt",
        "(size.second - insets.top - insets.bottom) / density",
        "size.second / density",
        "the bounds are wrong",
    ),
    (
        "MapProvider.kt",
        "below + insets.bottom",
        "below",
        "the bar covers the logo",
    ),
    (
        "MapProvider.kt",
        "safe.bottom + bottom)",
        "safe.bottom)",
        "no region arrived",
    ),
    (
        "MapProvider.kt",
        "pending = echo < 0 && !current",
        "pending = !current",
        "a late echo moved the map",
    ),
    (
        "MapProvider.kt",
        "repeat(echo + 1) { echoes.removeFirst() }",
        "{}",
        "a return to an earlier place did not move the map",
    ),
    (
        "MapProvider.kt",
        "last?.camera?.takeIf { !pending } ?: camera",
        "camera",
        "the card undid a pan",
    ),
    (
        "MapProvider.kt",
        "events.event(\"unavailable\", error.message)",
        "",
        "no single unavailable arrived",
    ),
    (
        "MapProvider.kt",
        "if (abs(longitude) > 180) wrapped(longitude) else longitude",
        "longitude",
        "the longitude is past 180",
    ),
    (
        "MapProvider.kt",
        "if (!unstyled && map?.style == null)",
        "if (map?.style == null)",
        "no single unavailable arrived",
    ),
    (
        "MapProvider.kt",
        "owner.place()\n",
        "",
        "the map did not open",
    ),
    (
        "MapProvider.kt",
        "?.requestDisallowInterceptTouchEvent(true)",
        "",
        "the page took the pan",
    ),
    (
        "MapProvider.kt",
        "if (inside < -1) 0 else",
        "",
        "a map past the window kept its inset",
    ),
    (
        "MapProvider.kt",
        "Insets.max(insets.stableInsets, cut)",
        "cut",
        "API 29 lost the inset",
    ),
    (
        "MapProvider.kt",
        " or WindowInsets.Type.displayCutout()",
        "",
        "Check failed",
    ),
    (
        "MapProvider.kt",
        "owner.show(visible)",
        "if (visible) owner.show(true)",
        "a hidden map went on",
    ),
    (
        "MapProvider.kt",
        "surface?.onDestroy()",
        "",
        "the surface stayed",
    ),
    (
        "MapProvider.kt",
        "        show(false)\n        requested",
        "        requested",
        "the surface stayed",
    ),
    (
        "MapProvider.kt",
        "if (surface == null) return\n        this.map",
        "this.map",
        "the map came back after its end",
    ),
    (
        "MapLayers.kt",
        ".sortedBy { it.getDouble(\"zIndex\") }",
        "",
        "the paths have the wrong order",
    ),
    (
        "MapLayers.kt",
        "if (line.first() == line.last()) line else line + line.first()",
        "line",
        "the area is not closed",
    ),
    (
        "MapLayers.kt",
        "reorder = reorder || before.getOrNull(index) != path.key",
        "",
        "a new order did not arrive",
    ),
    (
        "MapLayers.kt",
        "if (was.points != path.points) old",
        "old",
        "a new order sent the points again",
    ),
    (
        "MapLayers.kt",
        "if (was != path) old.paint()",
        "",
        "a new color did not arrive",
    ),
    (
        "MapLayers.kt",
        "points.distinct().size >= if (area) 3 else 2",
        "true",
        "no single unavailable arrived",
    ),
    (
        "MapLayers.kt",
        "taps.onTouchEvent(event)",
        "false",
        "no single markerpress arrived",
    ),
    (
        "MapLayers.kt",
        "marker.image != null && marker.bottom",
        "false",
        "the picture does not stand on its place",
    ),
    (
        "MapLayers.kt",
        "(marker.offsetX * density).toFloat()",
        "marker.offsetX.toFloat()",
        "the picture does not stand on its place",
    ),
    (
        "MapLayers.kt",
        "pins.values.lastOrNull",
        "pins.values.firstOrNull",
        "the lower marker took the tap",
    ),
    (
        "MapLayers.kt",
        "visibility == View.VISIBLE &&",
        "",
        "a hidden marker took a tap",
    ),
    (
        "MapLayers.kt",
        "pin.marker.priority.isFinite() && kept",
        "kept",
        "the lower marker took the tap",
    ),
    (
        "MapLayers.kt",
        "view.postOnAnimation {",
        "if (false) {",
        "the marker did not follow the map",
    ),
    (
        "MapLayers.kt",
        "require(overlays.all { it.optDouble(\"zIndex\").isFinite() }) { \"Use a finite zIndex.\" }",
        "",
        "JSONException",
    ),
    (
        "MapLayers.kt",
        "if (has(name)) optDouble(name) else null",
        "if (isNull(name)) null else getDouble(name)",
        "no single unavailable arrived",
    ),
    (
        "MapLayers.kt",
        " && offsetX.isFinite() && offsetY.isFinite()",
        "",
        "no single unavailable arrived",
    ),
    (
        "MapLayers.kt",
        "drawn.values.removeAll { style.getSource(it.path.key) == null }",
        "",
        "a new style lost the paths",
    ),
    (
        "MapLayers.kt",
        "pin.bringToFront()",
        "",
        "the markers are drawn in an old order",
    ),
    (
        "MapLayers.kt",
        "pins.remove(marker.id)!!",
        "pins.getValue(marker.id)",
        "the markers take taps in an old order",
    ),
    (
        "MapLayers.kt",
        "setOnDoubleTapListener(null)",
        "",
        "a quick press was lost",
    ),
    (
        "MapProvider.kt",
        "if (owner.touched(event)) event.action = MotionEvent.ACTION_CANCEL",
        "owner.touched(event)",
        "a press on a marker reached the map",
    ),
];

/// The same for the points of a file.
const POINT_SEEDS: &[(&str, &str, &str, &str)] = &[
    (
        "MapPoints.kt",
        "id != null && ids.add(id)",
        "id != null",
        "one id twice",
    ),
    ("MapPoints.kt", "id.ifBlank { null }", "id", "blank id"),
    (
        "MapPoints.kt",
        "it % 1 == 0.0 && ",
        "",
        "id with a fraction",
    ),
    (
        "MapPoints.kt",
        "Place(degrees[1], degrees[0]).valid",
        "true",
        "latitude first",
    ),
    (
        "MapPoints.kt",
        ".takeIf { file.opt(\"type\") == \"FeatureCollection\" }",
        "",
        "another type",
    ),
    (
        "MapPoints.kt",
        "it.properties?.opt(filter.property) in filter.values",
        "true",
        "the filter shows",
    ),
    (
        "MapPoints.kt",
        "drawn.filter != set.filter",
        "true",
        "the same filter sent the points again",
    ),
    (
        "MapPoints.kt",
        ".withCluster(set.cluster)",
        "",
        "the points are not in clusters",
    ),
    (
        "MapPoints.kt",
        "if (dark) night else light",
        "light",
        "the dark color is",
    ),
    (
        "MapPoints.kt",
        "((value and 255) shl 24)",
        "(255L shl 24)",
        "the dark color is",
    ),
    (
        "MapPoints.kt",
        "if (bright) \"black\" else \"white\"",
        "\"white\"",
        "the dark color is",
    ),
    (
        "MapPoints.kt",
        "Build.VERSION.SDK_INT >= 31",
        "true",
        "the accent of an old device is",
    ),
    (
        "MapPoints.kt",
        "?: accent ?: systemAccent()",
        "?: systemAccent()",
        "the accent of the page is",
    ),
    (
        "MapPoints.kt",
        "if (id.startsWith(COUNT)) ",
        "",
        "Exception",
    ),
    (
        "MapPoints.kt",
        "bitmap.density = context.resources.displayMetrics.densityDpi",
        "",
        "the number has the wrong size",
    ),
    (
        "MapPoints.kt",
        ".minByOrNull {",
        ".maxByOrNull {",
        "a press found another point",
    ),
    (
        "MapPoints.kt",
        "zoom(min(zoom, 22).toDouble())",
        "zoom(map.cameraPosition.zoom)",
        "the cluster did not open",
    ),
    (
        "MapPoints.kt",
        "takeLast(layers.size).map { it.id } != layers.map { it.id }",
        "isEmpty()",
        "a line lies above the points",
    ),
    (
        "MapPoints.kt",
        "set.drawn.takeIf { style.getSource(set.key) != null }",
        "set.drawn",
        "Style.removeLayer",
    ),
    (
        "MapPoints.kt",
        "                map?.style?.let { remove(old, it) }\n",
        "",
        "a file that left stayed",
    ),
    (
        "MapPoints.kt",
        "it.spots = same?.spots",
        "",
        "another grouping reads the file again",
    ),
    (
        "MapPoints.kt",
        "events.event(\"unavailable\", \"${set.src}: ${it.message}\")",
        "",
        "no single unavailable arrived",
    ),
    (
        "MapPoints.kt",
        "next.distinctBy { it.first.first }.size == next.size",
        "true",
        "no single unavailable arrived",
    ),
    (
        "MapPoints.kt",
        "if (set.gone) return@post",
        "",
        "the map did something after its end",
    ),
];

#[test]
#[ignore = "requires the Android SDK, Gradle, Kotlin and Java 17 or newer"]
fn the_view_follows_the_app_and_frees_its_surface() {
    if ran_with_kotlin("native_views_tests::maps::the_view_follows_the_app_and_frees_its_surface") {
        return;
    }
    let dir = tempfile::tempdir().unwrap();
    // A map without markers and paths leaves their code out.
    let camera = staged(dir.path(), "camera.contract", "[]");
    assert!(!camera.join("MapLayers.kt").exists());
    let places = staged(dir.path(), "app.contract", "[]");
    assert!(!places.join("MapPoints.kt").exists());
    let layers = |dir: &Path| fs::read_to_string(dir.join("MapLayers.kt")).unwrap();
    assert_eq!(layers(&places), layers(&package().join("android")));
    let manifest = fs::read_to_string(places.join("AndroidManifest.xml")).unwrap();
    assert!(manifest.contains("android.permission.INTERNET"));
    for absent in ["_LOCATION", "WIFI", "wifi"] {
        assert!(!manifest.contains(absent), "{absent}\n{manifest}");
    }
    assert!(places.join("jni/libmaplibre.so").is_file());
    let app = dir.path().join("app.contract.app/app");
    let record = crate::inspect(&app, &android_plan(&app)).unwrap();
    assert!(record.implementations.contains_key("@exact/maps"));
    assert_eq!(
        fs::read(places.join("ExactModules.json")).unwrap(),
        serde_json::to_vec_pretty(&record).unwrap()
    );
    run_seeds(
        dir.path(),
        &places,
        "tests/android/MapTest.kt",
        SEEDS,
        &[&camera],
    );
}

#[test]
#[ignore = "requires the Android SDK, Gradle, Kotlin and Java 17 or newer"]
fn the_points_of_a_file_follow_the_filter_and_take_presses() {
    if ran_with_kotlin(
        "native_views_tests::maps::the_points_of_a_file_follow_the_filter_and_take_presses",
    ) {
        return;
    }
    let dir = tempfile::tempdir().unwrap();
    let points = staged(
        dir.path(),
        "points.contract",
        r#"["assets/places.geojson"]"#,
    );
    run_seeds(dir.path(), &points, "tests/PointsTest.kt", POINT_SEEDS, &[]);
}

#[test]
#[ignore = "requires the Android SDK, Gradle, Kotlin and Java 17 or newer"]
fn map_user_moves_independently() {
    if ran_with_kotlin("native_views_tests::maps::map_user_moves_independently") {
        return;
    }
    let dir = tempfile::tempdir().unwrap();
    let user = staged(dir.path(), "user.contract", "[]");
    let both = staged(
        dir.path(),
        "position.contract",
        r#"["assets/places.geojson"]"#,
    );
    let places = staged(dir.path(), "app.contract", "[]");
    assert!(!places.join("MapUser.kt").exists());
    assert!(!user.join("MapPoints.kt").exists());
    for source in ["MapProvider.kt", "MapLayers.kt"] {
        assert_eq!(
            fs::read(places.join(source)).unwrap(),
            fs::read(package().join("android").join(source)).unwrap()
        );
    }
    for stage in [&user, &both] {
        let manifest = fs::read_to_string(stage.join("AndroidManifest.xml")).unwrap();
        assert!(!manifest.contains("_LOCATION"), "{manifest}");
    }
    run_seeds(
        dir.path(),
        &both,
        "tests/UserTest.kt",
        &[
            (
                "MapUser.kt",
                "heading in 0.0..360.0",
                "heading in 0.0..361.0",
                "invalid position changed the map",
            ),
            (
                "MapUser.kt",
                "point.x - 20",
                "400f - 20",
                "position did not move independently",
            ),
            (
                "MapUser.kt",
                ", Gravity.LEFT or Gravity.TOP",
                "",
                "a right-to-left window mirrors the position",
            ),
            (
                "MapUser.kt",
                "iconRotate(Expression.get(\"heading\")),",
                "",
                "the cone does not turn",
            ),
            (
                "MapUser.kt",
                "iconImage(CONE), ",
                "",
                "the position has no cone",
            ),
            (
                "MapUser.kt",
                "setFilter(Expression.has(\"heading\"))",
                "",
                "a position without a heading has a cone",
            ),
            (
                "MapUser.kt",
                "iconRotationAlignment(\"map\"), ",
                "",
                "the cone does not turn with the map",
            ),
            (
                "MapUser.kt",
                "setFilter(Expression.neq(Expression.geometryType(), Expression.literal(\"Point\")))",
                "",
                "the area takes the dot",
            ),
            (
                "MapUser.kt",
                "setFilter(Expression.eq(Expression.geometryType(), Expression.literal(\"Point\")))",
                "",
                "the circle is a ring of dots",
            ),
            (
                "MapUser.kt",
                "accent and 0xffffff, ",
                "accent, ",
                "the cone does not fade",
            ),
            (
                "MapUser.kt",
                "while (labels.size > positions.size)",
                "while (map?.style != null && labels.size > positions.size)",
                "IndexOutOfBoundsException",
            ),
            (
                "MapUser.kt",
                "240f, 60f",
                "330f, 60f",
                "the cone does not point north",
            ),
            (
                "MapUser.kt",
                "private var accent: Int? = null",
                "private var accent: Int? = null\n    init { context.registerComponentCallbacks(object : android.content.ComponentCallbacks {\n        override fun onConfigurationChanged(next: Configuration) = Unit\n        override fun onLowMemory() = Unit\n    }) }",
                "a refused position left a callback",
            ),
            (
                "MapUser.kt",
                "this.accent = accent",
                "",
                "the dot ignores the accent of the page",
            ),
            (
                "MapUser.kt",
                "this.dark = dark",
                "",
                "the dot ignores the dark scheme",
            ),
            (
                "MapPoints.kt",
                ".filter { it.id !in POSITION }",
                "",
                "an update of the same order moved layers",
            ),
            (
                "MapUser.kt",
                "if (style.layers.takeLast(layers.size).map { it.id } != layers.map { it.id }) for",
                "for",
                "an update of the same order moved layers",
            ),
        ],
        &[&user],
    );
}

/// The Kotlin sources and libraries of an example app.
fn staged(dir: &Path, source: &str, assets: &str) -> PathBuf {
    let out = dir.join(source);
    let parent = dir.join(format!("{source}.app"));
    stage_package(&app(&parent, source, STYLE, assets), &out);
    out
}

/// Runs a test of the staged view, and once more for each seed, which the test has to refuse.
fn run_seeds(
    dir: &Path,
    staged: &Path,
    test: &str,
    seeds: &[(&str, &str, &str, &str)],
    beside: &[&Path],
) {
    let jdk = tools::Jdk::resolve(&["java"]);
    let test = package().join(test);
    let class = test.file_stem().unwrap().to_str().unwrap().to_owned() + "Kt";
    // Doubles take the place of the library's view. Each seed is a copy in a package of its own.
    let doubles = package().join("tests/android");
    let mut runs = vec![(String::from("exact.modules.exact_maps"), None)];
    for (index, (file, from, to, message)) in seeds.iter().enumerate() {
        let name = format!("seed{index}");
        let copy = dir.join("seeds").join(&name);
        fs::create_dir_all(&copy).unwrap();
        let names = [
            "MapProvider.kt",
            "MapLayers.kt",
            "MapPoints.kt",
            "MapUser.kt",
            "MapStyle.kt",
        ];
        let sources = names.map(|name| staged.join(name)).into_iter();
        for source in sources.filter(|path| path.exists()).chain([test.clone()]) {
            let mut text = fs::read_to_string(&source).unwrap();
            assert!(text.starts_with(PACKAGE), "{}", source.display());
            if source.ends_with(file) {
                assert_eq!(text.matches(from).count(), 1, "{from}");
                text = text.replace(from, to);
            }
            text = text.replacen(PACKAGE, &format!("package {name}\n"), 1);
            fs::write(copy.join(source.file_name().unwrap()), text).unwrap();
        }
        runs.push((name, Some(*message)));
    }

    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let mut libraries: Vec<_> = fs::read_dir(staged)
        .unwrap()
        .map(|entry| entry.unwrap().path())
        .filter(|path| path.extension().is_some_and(|ext| ext == "jar"))
        .collect();
    libraries.extend([stdlib, tools::android_jar(36, true)]);
    let host = package().join("../../../android/hybrid/app/src/main/java/exact/android");
    let api = host.join("nativeviews/ExactNativeApi.kt");
    let alias = package().join("../../../android/hybrid/tests/jvm/supabase/Host.kt");
    let compile = |sources: &[&Path], classes: &Path| {
        let output = kotlinc()
            .args(["-nowarn", "-jvm-target", "17", "-no-stdlib", "-no-reflect"])
            .arg("-cp")
            .arg(std::env::join_paths(&libraries).unwrap())
            .arg("-d")
            .arg(classes)
            .args(sources)
            .arg(&api)
            .output()
            .unwrap();
        assert!(
            output.status.success(),
            "{}",
            tools::diagnostic(&output.stderr)
        );
    };
    // First against the library itself.
    let classes = dir.join("classes");
    let seeds = dir.join("seeds");
    let others = fs::read_dir(&doubles).unwrap().map(|e| e.unwrap().path());
    let mut tested: Vec<_> = others
        .filter(|path| !path.ends_with("MapTest.kt"))
        .collect();
    tested.extend([staged.into(), alias.clone(), seeds, test]);
    let tested: Vec<_> = tested.iter().map(PathBuf::as_path).collect();
    std::thread::scope(|threads| {
        for (index, sources) in beside.iter().chain([&staged]).enumerate() {
            let out = dir.join(format!("alone{index}"));
            let (compile, alias) = (&compile, &alias);
            threads.spawn(move || compile(&[sources, alias], &out));
        }
        threads.spawn(|| compile(&tested, &classes));
    });
    libraries.insert(0, classes);
    let classpath = std::env::join_paths(&libraries).unwrap();
    let points = package().join("tests/points.json");
    let run = |(name, message): &(String, Option<&str>)| {
        let mut java = jdk.command("java");
        java.arg("-cp")
            .arg(&classpath)
            .arg(format!("-Dpoints={}", points.display()))
            .arg(format!("{name}.{class}"));
        let output = java.output().unwrap();
        let text = tools::diagnostic(&output.stderr);
        let expected = match message {
            None => output.stdout == b"passed\n",
            Some(message) => text.contains(message),
        };
        (!expected).then(|| format!("{name}: {message:?}\n{text}"))
    };
    let mut wrong = Vec::new();
    for some in runs.chunks(8) {
        std::thread::scope(|threads| {
            let started: Vec<_> = some.iter().map(|it| threads.spawn(|| run(it))).collect();
            wrong.extend(started.into_iter().filter_map(|it| it.join().unwrap()));
        });
    }
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

use crate::hybrid_fixture::zip;
use crate::native_views::{sdk_tests::resource_app, stage_android_native_views};
use sha2::Digest;
use std::fs;
use std::path::Path;

fn archive(module: &Path, name: &str, files: &[(&str, &[u8])]) {
    let mut entries = vec![("AndroidManifest.xml", b"<manifest/>".as_slice(), 0)];
    entries.extend(files.iter().map(|&(name, data)| (name, data, 0)));
    fs::write(module.join(name), zip(&entries, false, None)).unwrap();
}

#[test]
fn seeded_the_assets_of_libraries_go_into_the_app_unchanged() {
    let (tmp, plan) = resource_app();
    let app = tmp.path().join("app");
    let [one, two] = ["one", "two"].map(|m| app.join("modules").join(m).join("android"));
    // The license has the text of an asset, but the notices add the name of the library to it.
    let map: [(&str, &[u8]); 5] = [
        ("assets/map/style.json", b"{}"),
        ("assets/terms.txt", b"Terms"),
        ("assets/empty", b""),
        ("LICENSE.txt", b"Terms"),
        // Android's own packager leaves this one out.
        ("assets/map/.keep", b"1"),
    ];
    archive(&one, "map.aar", &map);
    archive(&two, "map.aar", &map[..1]);
    crate::check_manifests(&plan, &app, 29).unwrap();
    let out = tmp.path().join("stage");
    stage_android_native_views(&plan, &app, &out).unwrap();
    let receipt = crate::native_views::receipt(&fs::read(out.join("ExactKeep.json")).unwrap());
    let files = receipt.unwrap().3;
    assert_eq!(files.len(), 3);
    for (name, data) in &map[..3] {
        assert_eq!(fs::read(out.join(name)).unwrap(), *data, "{name}");
        assert_eq!(files[*name], format!("{:x}", sha2::Sha256::digest(data)));
    }

    let first = "local/one -> map.aar!/assets/map/style.json";
    for (entry, data, want) in [
        ("assets/map/style.json", "[]", ["differs from", first]),
        ("assets/map/Style.json", "{}", ["differs from", first]),
        ("assets/map", "{}", ["a file here and a folder in", first]),
        (
            "assets/App.plan",
            "plan",
            ["local/two -> map.aar!/assets/App.plan", "file of its own"],
        ),
        (
            "assets/../lib.so",
            "code",
            [
                "local/two -> map.aar!/assets/../lib.so",
                "unsupported asset path",
            ],
        ),
    ] {
        archive(&two, "map.aar", &[(entry, data.as_bytes())]);
        for error in [
            crate::check_manifests(&plan, &app, 29).unwrap_err(),
            stage_android_native_views(&plan, &app, &tmp.path().join("refused")).unwrap_err(),
        ] {
            assert!(want.iter().all(|text| error.contains(text)), "{error}");
        }
    }
}

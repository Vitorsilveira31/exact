use super::{App, Command, Path, Value};
use std::fs;

#[test]
fn executable_version() {
    if std::env::var_os("EXACT_TEST_WINDOWS_BAKE").is_some() {
        println!();
        exact_bake::host::bake(
            "windows",
            "",
            &exact_bake::host::Shape::APP,
            (),
            false,
            "()",
            "()",
            |_| None,
        );
        return;
    }

    let app = App::new("windows-version");
    app.write(
        "app.json",
        r#"{"app":{"id":"com.exact.version","name":"Version"},"rust":false,"deploy":{"store":{"windows":"0"}}}"#,
    );
    app.write("app.contract", "component App\n  view\n    text \"ok\"\n");
    let out = app.0.join("out");
    fs::create_dir_all(&out).unwrap();
    let icon = app.write("icon.res", "");
    let bake = |version: Option<&str>, numbers: [u32; 2]| {
        let mut command = Command::new(std::env::current_exe().unwrap());
        command
            .args(["--exact", "windows::executable_version", "--nocapture"])
            .env("EXACT_TEST_WINDOWS_BAKE", "1")
            .env("CARGO_MANIFEST_DIR", &app.0)
            .env("OUT_DIR", &out)
            .env("TARGET", "x86_64-pc-windows-msvc")
            .env("CARGO_CFG_TARGET_OS", "windows")
            .env("CARGO_CFG_TARGET_ENV", "msvc")
            .env("EXACT_UPDATE_TRUST", "production")
            .env("EXACT_BUILD_NUMBER", "42")
            .env_remove("EXACT_BAKE_OUTPUT")
            .env_remove("EXACT_RUST_BUNDLE")
            .env_remove("EXACT_WINDOWS_ICON_RES")
            .env_remove("EXACT_VERSION");
        if let Some(version) = version {
            command
                .env("EXACT_WINDOWS_ICON_RES", &icon)
                .env("EXACT_VERSION", version);
        }
        let result = command.output().unwrap();
        assert!(result.status.success(), "{result:?}");
        let compat: Value =
            serde_json::from_slice(&fs::read(out.join("compat.json")).unwrap()).unwrap();
        let expected = version.unwrap_or("0.1.0");
        assert_eq!(compat["embedded"]["version"], expected);
        let stdout = String::from_utf8(result.stdout).unwrap();
        assert!(stdout.contains("cargo:rerun-if-env-changed=EXACT_VERSION"));
        let resources: Vec<_> = stdout
            .lines()
            .filter_map(|line| line.strip_prefix("cargo:rustc-link-arg-bins="))
            .filter(|path| path.ends_with(".res"))
            .map(Path::new)
            .collect();
        assert_eq!(resources.contains(&icon.as_path()), version.is_some());
        let mut versions = resources.into_iter().filter(|p| *p != icon);
        let path = versions.next().expect("link VERSIONINFO");
        assert!(versions.next().is_none());
        check_version(&fs::read(path).unwrap(), expected, numbers);
    };
    bake(Some("1.0.0"), [0x00010000, 0]);
    bake(Some("2.3.4.5-β1"), [0x00020003, 0x00040005]);
    bake(None, [1, 0]);
}

fn check_version(res: &[u8], version: &str, numbers: [u32; 2]) {
    // Skip the .res null entry and check RT_VERSION, ID 1 and the language.
    let word = |at| u16::from_le_bytes(res[at..at + 2].try_into().unwrap());
    assert_eq!((word(42), word(46), word(54)), (16, 1, 0x0409));
    let data = &res[64..];
    assert_eq!(word(64) as usize, data.len());
    let dword = |at| u32::from_le_bytes(data[at..at + 4].try_into().unwrap());
    assert_eq!(dword(40), 0xfeef04bd);
    assert_eq!([dword(48), dword(52)], numbers);
    assert_eq!([dword(56), dword(60)], numbers);
    let text = |s: &str| {
        s.encode_utf16()
            .flat_map(u16::to_le_bytes)
            .collect::<Vec<_>>()
    };
    let table = text("040904B0\0");
    assert!(data.windows(table.len()).any(|w| w == table));
    let expected = text(&format!("{version}\0"));
    for key in ["FileVersion", "ProductVersion"] {
        let name = text(&format!("{key}\0"));
        let at = data.windows(name.len()).position(|w| w == name).unwrap();
        let value = (at + name.len()).next_multiple_of(4);
        assert_eq!(word(64 + at - 4) as usize, expected.len() / 2);
        assert_eq!(&data[value..value + expected.len()], expected);
    }
    assert_eq!(data[data.len() - 4..], [9, 4, 0xb0, 4]);
}

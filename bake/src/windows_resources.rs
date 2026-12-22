//! The icon, common-controls manifest and version of a Windows executable.

use std::path::Path;

/// Link the app's icon for Explorer and the taskbar. MSVC also embeds the
/// activation manifest that enables themed common controls.
pub fn link_windows_resources() {
    println!("cargo:rerun-if-env-changed=EXACT_WINDOWS_ICON_RES");
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    if let Some(res) = std::env::var_os("EXACT_WINDOWS_ICON_RES").filter(|path| !path.is_empty()) {
        let res = Path::new(&res);
        println!("cargo:rerun-if-changed={}", res.display());
        println!("cargo:rustc-link-arg-bins={}", res.display());
    }
    // These are link.exe's flags: a GNU target, which only the cross-target check builds, gets no manifest.
    if std::env::var("CARGO_CFG_TARGET_ENV").as_deref() == Ok("msvc") {
        println!("cargo:rustc-link-arg-bins=/MANIFEST:EMBED");
        println!("cargo:rustc-link-arg-bins=/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'");
    }
}

// Cargo already watches EXACT_VERSION for the bake. Keep the version in OUT_DIR
// so the icon cache depends only on the selected PNGs (LLP 1163 D6).
pub(crate) fn link_version(out: &Path, compat: &crate::compat::Compat) -> Result<(), String> {
    let version = compat.embedded["version"]
        .as_str()
        .ok_or("missing embedded app version")?;
    let path = out.join("version.res");
    std::fs::write(&path, version_resource(version)?)
        .map_err(|error| format!("{}: {error}", path.display()))?;
    crate::cargo_line!("cargo:rustc-link-arg-bins={}", path.display());
    Ok(())
}

// Preserve the whole label in the strings. Windows can represent only four
// 16-bit numbers, so omit suffixes and leave unrepresentable labels at zero.
fn version_numbers(version: &str) -> Option<[u16; 4]> {
    let mut numbers = [0; 4];
    for (index, part) in version.split(['-', '+']).next()?.split('.').enumerate() {
        *numbers.get_mut(index)? = part.parse().ok()?;
    }
    Some(numbers)
}

fn wide(text: &str) -> Vec<u8> {
    text.encode_utf16()
        .chain([0])
        .flat_map(u16::to_le_bytes)
        .collect()
}

// VS_VERSIONINFO counts text in UTF-16 words and binary data in bytes.
// Each child's length excludes the padding before its next sibling.
// https://learn.microsoft.com/windows/win32/menurc/vs-versioninfo
fn block(key: &str, text: bool, value: &[u8], children: &[Vec<u8>]) -> Result<Vec<u8>, String> {
    let mut bytes = vec![0; 6];
    bytes.extend(wide(key));
    bytes.resize(bytes.len().next_multiple_of(4), 0);
    bytes.extend(value);
    for child in children {
        bytes.resize(bytes.len().next_multiple_of(4), 0);
        bytes.extend(child);
    }
    let length = u16::try_from(bytes.len())
        .map_err(|_| "EXACT_VERSION is too long for Windows VERSIONINFO. Use a shorter version.")?;
    let units = if text { value.len() / 2 } else { value.len() };
    bytes[..2].copy_from_slice(&length.to_le_bytes());
    bytes[2..4].copy_from_slice(&(units as u16).to_le_bytes());
    bytes[4] = u8::from(text);
    Ok(bytes)
}

fn version_resource(version: &str) -> Result<Vec<u8>, String> {
    let [major, minor, patch, revision] =
        version_numbers(version).unwrap_or_default().map(u32::from);
    let high = major << 16 | minor;
    let low = patch << 16 | revision;
    // VS_FIXEDFILEINFO for a Windows NT application.
    let fixed: Vec<_> = [
        0xfeef04bd, 0x00010000, high, low, high, low, 0x3f, 0, 0x00040004, 1, 0, 0, 0,
    ]
    .into_iter()
    .flat_map(u32::to_le_bytes)
    .collect();
    let label = wide(version);
    let fields = [
        block("FileVersion", true, &label, &[])?,
        block("ProductVersion", true, &label, &[])?,
    ];
    // The translation names the string table by language and Unicode code page.
    const LANGUAGE: u16 = 0x0409;
    const CODE_PAGE: u16 = 1200;
    let key = format!("{LANGUAGE:04X}{CODE_PAGE:04X}");
    let table = block(&key, true, &[], &fields)?;
    let pair = [LANGUAGE.to_le_bytes(), CODE_PAGE.to_le_bytes()].concat();
    let translation = block("Translation", false, &pair, &[])?;
    let groups = [
        block("StringFileInfo", true, &[], &[table])?,
        block("VarFileInfo", true, &[], &[translation])?,
    ];
    let info = block("VS_VERSION_INFO", false, &fixed, &groups)?;

    // A .res file starts with a null record, then RT_VERSION (16), ID 1.
    let mut res = Vec::new();
    for (size, kind, id, flags, language) in
        [(0, 0, 0, 0, 0), (info.len() as u16, 16, 1, 0x30, LANGUAGE)]
    {
        let header = [
            size, 0, 32, 0, 0xffff, kind, 0xffff, id, 0, 0, flags, language, 0, 0, 0, 0,
        ];
        res.extend(header.into_iter().flat_map(u16::to_le_bytes));
    }
    res.extend(info);
    Ok(res)
}

#[test]
fn version_limits() {
    assert_eq!(version_numbers("65535.0+build"), Some([65535, 0, 0, 0]));
    for label in ["", "nightly", "1.65536.3", "1.2.3.4.5"] {
        assert_eq!(version_numbers(label), None);
    }
    // Each string fits on its own, but together they exceed the block length.
    let error = version_resource(&"x".repeat(16384)).unwrap_err();
    assert!(error.contains("EXACT_VERSION"));
}

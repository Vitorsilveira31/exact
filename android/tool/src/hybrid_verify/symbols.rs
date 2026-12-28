//! What the symbols and bytes of a library may hold.
use super::*;

pub(super) fn parse_nm_symbol_line(line: &str) -> Option<(char, &str)> {
    let mut parts = line.split_whitespace();
    let (addr, ty, name, extra) = (parts.next()?, parts.next()?, parts.next()?, parts.next());
    if extra.is_some() || !addr.bytes().all(|b| b.is_ascii_hexdigit()) {
        return None;
    }
    let [ch] = ty.as_bytes() else {
        return None;
    };
    (ch.is_ascii_alphabetic() && !matches!(ch, b'U' | b'u')).then_some((*ch as char, name))
}

pub(super) fn exports(required: &str) -> impl Fn((char, &str)) -> bool + '_ {
    move |(ty, name)| name == required && matches!(ty, 'T' | 'W')
}

pub(super) fn check_dynamic_colour_symbols(
    expect_dynamic_colours: bool,
    symbols: &str,
) -> Result<()> {
    let mut parsed = symbols.lines().filter_map(parse_nm_symbol_line).peekable();
    reject_if!(parsed.peek().is_none() =>
        "{HYBRID_LIB} dynamic symbol table contains zero parseable symbols; verify packaged JNI exports");
    if expect_dynamic_colours {
        reject_if!(!parsed.any(exports(DYNAMIC_PALETTE_SYMBOL)) =>
            "{HYBRID_LIB} is missing exported {DYNAMIC_PALETTE_SYMBOL}; build with --cfg exact_dynamic_colours and JNI version script");
    } else {
        let prefix = "Java_exact_android_DynamicPaletteNative_";
        reject_if!(parsed.any(|(_, name)| name.starts_with(prefix)) =>
            "{HYBRID_LIB} leaked {DYNAMIC_PALETTE_SYMBOL} into a non-dynamic-colour build (violates P9)");
    }
    Ok(())
}

/// Refuse any `naga` translator symbol in demangled or mangled `llvm-nm` output (`LLP 1224.000` D3).
pub(crate) fn no_naga_symbols(symbols: &str) -> Result<()> {
    reject_if!(symbols.trim().is_empty() =>
        "surface symbol table is empty; build libexact_surface.so with strip=false before stripping");
    let markers = ["naga::", "4naga", "libnaga"];
    for line in symbols.lines() {
        let lower = line.to_ascii_lowercase();
        reject_if!(markers.iter().any(|needle| lower.contains(needle)) =>
            "surface library linked forbidden shader translator symbol {line}; build with --cfg exact_baked_shaders");
    }
    Ok(())
}

/// Refuse raw WGSL shader fragments in the stripped `libexact_surface.so` bytes.
pub(crate) fn no_wgsl_payload(bytes: &[u8]) -> Result<()> {
    for needle in [
        b"@vertex" as &[u8],
        b"@fragment",
        b"@compute",
        b"@workgroup_size",
        b"fn vs_main",
        b"fn fs_main",
        b"@group(",
        b"@binding(",
        b"var<uniform>",
        b"var<storage",
        b"fn exact_cloud_transmittance",
        b"fn fx_translucency",
        b"fn exact_road_elevation",
        b"fn particle_picture",
        b"fn sdf_box",
        b"lit_payloads[",
    ] {
        if bytes.windows(needle.len()).any(|w| w == needle) {
            let text = String::from_utf8_lossy(needle);
            bail!(
                "{SURFACE_LIB} contains raw WGSL marker `{text}`; build with --cfg exact_baked_shaders"
            );
        }
    }
    Ok(())
}

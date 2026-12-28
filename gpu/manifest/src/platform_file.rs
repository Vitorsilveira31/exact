//! One sealed record per module key, framed as the Vulkan file is, under the package's ABI.
use super::*;
use crate::platform::BakedPlatformShader;

const PLATFORM_MAGIC: [u8; 8] = *b"EXPLMNF1";
fields!(BakedPlatformShader {
    manifest_sha256,
    reflection,
    vertex_layouts,
    artifacts
});

fn ordered(entries: &[BakedPlatformShader], abi: &str) -> Result<(), String> {
    if entries
        .windows(2)
        .any(|p| p[0].reflection.key >= p[1].reflection.key)
    {
        return Err("duplicate or reordered platform shader key; fix: rebuild the bundle".into());
    }
    entries.iter().try_for_each(|entry| entry.verify(abi))
}

/// Writes a platform package's shaders. `abi` names everything an artifact depends on: the
/// target, the compiler and its flags, the binding rules, the capabilities and the pixel format.
pub fn encode_platform_manifest(
    abi: &str,
    entries: &[BakedPlatformShader],
) -> Result<Vec<u8>, String> {
    if abi.is_empty() {
        return Err("empty platform shader ABI; fix: name the target and its compiler".into());
    }
    ordered(entries, abi)?;
    let mut w = Writer::default();
    PLATFORM_MAGIC.put(&mut w);
    w.blob(abi.as_bytes());
    w.elements(entries);
    Ok(w.bytes)
}

/// Verifies framing, target, order and seals before returning any shader.
pub fn decode_platform_manifest(
    bytes: &[u8],
    abi: &str,
) -> Result<Vec<BakedPlatformShader>, String> {
    let named = |e: &str| e.replace("Metal manifest", "platform manifest");
    let mut r = Reader(bytes);
    if <[u8; 8]>::get(&mut r).map_err(named)? != PLATFORM_MAGIC {
        return Err(
            "invalid platform manifest magic; fix: load a bundle baked for this platform".into(),
        );
    }
    let baked = r.blob().map_err(named)?;
    if baked != abi.as_bytes() {
        return Err(format!(
            "the shader bundle is baked for `{}`, not `{abi}`; fix: rebake it for this platform",
            String::from_utf8_lossy(baked)
        ));
    }
    let entries: Vec<_> = r.list().map_err(named)?;
    if !r.0.is_empty() {
        return Err("extended platform manifest file".into());
    }
    ordered(&entries, abi)?;
    Ok(entries)
}

#[cfg(test)]
#[path = "platform_tests.rs"]
mod tests;

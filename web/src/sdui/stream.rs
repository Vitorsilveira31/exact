//! Strict-CSP Web streaming `<head>` emitter (`LLP 1210.000` D5.1, S4).
//!
//! Emits:
//! 1. One build-closed `<script type="importmap">` first (`sha256` listed in `script-src`,
//!    carrying SRI `integrity` entries for every reachable island/leaf chunk).
//! 2. One static external `<script type="module" async src="..." integrity="sha256-...">`
//!    (`exact-stream.mjs`, `<= 512 B Br`) second.
//! 3. Deferred async chunks flushed as inert `<template data-exact-swap="id">...</template>`
//!    elements (zero inline swap scripts, zero nonces, zero `'unsafe-inline'`, zero `'unsafe-eval'`).

pub use crate::chunk_api::inline_digest as sha256_b64;
use crate::chunk_api::{build_document_csp_v2, ChunkCapabilities, CspError, DocumentCspPolicy};
use crate::sdui::{brotli_size, emit_module_js};
pub use exact_web_sdui::EXACT_STREAM_MJS;
use std::collections::BTreeMap;

pub const EXACT_STREAM_MAX_BROTLI: usize = 512;

/// Build-closed configuration for a strict-CSP streaming `FirstParty` HTML route.
#[derive(Clone, Debug)]
pub struct StreamingHeadConfig {
    /// Bare module specifier -> `(resolved_url, sha256_b64_digest)`.
    pub import_map: BTreeMap<String, (String, String)>,
    /// Public URL path to `exact-stream.mjs` (e.g. `"/regions/exact-stream.mjs"`).
    pub stream_script_src: String,
    /// Optional static `<head><style>` CSS hashed into `style-src`.
    pub inline_css: Option<String>,
    /// Optional strict HTTPS sandbox iframe origins for `frame-src`.
    pub frame_origins: Vec<String>,
}

/// Emitted `<head>` HTML fragment, HTTP `Content-Security-Policy` header, and SRI metadata.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct StreamingHeadOutput {
    pub head_html: String,
    pub csp_header: String,
    pub import_map_sha256: String,
    pub stream_script_sri: String,
}

pub(super) struct Scripts {
    pub html: String,
    pub map_hash: String,
    pub stream_sri: String,
}

pub(super) fn scripts(
    modules: &BTreeMap<String, (String, String)>,
    src: &str,
    stream: &str,
) -> Scripts {
    let mut imports = serde_json::Map::new();
    let mut integrity = serde_json::Map::new();
    for (spec, (url, digest)) in modules {
        imports.insert(spec.clone(), url.clone().into());
        integrity.insert(url.clone(), format!("sha256-{digest}").into());
    }
    let map = serde_json::json!({ "imports": imports, "integrity": integrity });
    let map = crate::sanitize::escape_inline_script(&map.to_string());
    let stream_sri = format!("sha256-{}", sha256_b64(stream.as_bytes()));
    // The import map must precede the async module (LLP 1210.000 D5.1).
    let src = escape_attr(src);
    let html = format!(
        r#"<script type="importmap">{map}</script><script type="module" async src="{src}" integrity="{stream_sri}"></script>"#
    );
    Scripts {
        html,
        map_hash: sha256_b64(map.as_bytes()),
        stream_sri,
    }
}

/// Emit the build-closed `<head>` tags and matching strict hash-only HTTP CSP header.
pub fn emit_streaming_document_head(
    cfg: &StreamingHeadConfig,
) -> Result<StreamingHeadOutput, CspError> {
    let scripts = scripts(
        &cfg.import_map,
        &cfg.stream_script_src,
        &emit_module_js(EXACT_STREAM_MJS),
    );
    let mut head_html = scripts.html;
    let style_hash = cfg.inline_css.as_ref().map(|css| {
        let css = crate::sanitize::escape_inline_style(css);
        head_html.insert_str(0, &format!("<style>{css}</style>"));
        sha256_b64(css.as_bytes())
    });
    let style_digests: Vec<&str> = style_hash.iter().map(String::as_str).collect();
    let frame_refs: Vec<&str> = cfg.frame_origins.iter().map(String::as_str).collect();

    let csp_header = build_document_csp_v2(&DocumentCspPolicy {
        inline_script_digests: &[&scripts.map_hash],
        inline_style_digests: &style_digests,
        frame_origins: &frame_refs,
        allow_self_scripts: true,
        caps: ChunkCapabilities::default(),
    })?;

    Ok(StreamingHeadOutput {
        head_html,
        csp_header,
        import_map_sha256: scripts.map_hash,
        stream_script_sri: scripts.stream_sri,
    })
}

/// Emit an inert deferred async slot swap chunk (`<template data-exact-swap="id">...</template>`)
/// carrying zero inline `<script>` elements.
pub fn emit_deferred_slot_template(
    slot_id: &str,
    inner_html: &str,
) -> Result<String, &'static str> {
    if slot_id.is_empty()
        || !slot_id
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b == b'-' || b == b'_')
    {
        return Err("invalid slot_id");
    }
    let lower = inner_html.to_ascii_lowercase();
    if lower.contains("<script") {
        return Err("deferred template must never contain inline <script>");
    }
    if lower.contains("</template") {
        return Err("deferred template must never contain closing </template>");
    }
    Ok(format!(
        "<template data-exact-swap=\"{slot_id}\">{inner_html}</template>"
    ))
}

fn escape_attr(s: &str) -> String {
    s.replace('&', "&amp;").replace('"', "&quot;")
}

/// Verify `exact-stream.mjs` Brotli size against the strict 512 B ceiling.
pub fn exact_stream_brotli_bytes() -> usize {
    brotli_size(EXACT_STREAM_MJS)
}

#[cfg(test)]
#[path = "stream_tests.rs"]
mod tests;

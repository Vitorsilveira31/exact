use super::*;
use std::process::Command;

#[test]
fn seeded_exact_stream_fits_512b_brotli_and_strict_csp_head_ordering() {
    let br = exact_stream_brotli_bytes();
    assert!(
        br <= EXACT_STREAM_MAX_BROTLI,
        "exact-stream.mjs is {br} B Br, ceiling {EXACT_STREAM_MAX_BROTLI} B"
    );
    let island_code = "export function mount(el){el.textContent='ready';}";
    let mut import_map = BTreeMap::new();
    import_map.insert(
        "exact-island/counter".into(),
        (
            "/regions/counter.mjs".into(),
            sha256_b64(island_code.as_bytes()),
        ),
    );
    let out = emit_streaming_document_head(&StreamingHeadConfig {
        import_map,
        stream_script_src: "/regions/exact-stream.mjs".into(),
        inline_css: Some("exact-slot{display:block}".into()),
        frame_origins: Vec::new(),
    })
    .unwrap();

    let map_pos = out.head_html.find("<script type=\"importmap\">").unwrap();
    let mod_pos = out
        .head_html
        .find("<script type=\"module\" async src=\"/regions/exact-stream.mjs\"")
        .unwrap();
    assert!(
        map_pos < mod_pos,
        "importmap must strictly precede async module script"
    );
    assert!(out
        .csp_header
        .contains(&format!("'sha256-{}'", out.import_map_sha256)));
    assert!(!out.csp_header.contains("unsafe-inline"));
    assert!(!out.csp_header.contains("unsafe-eval"));
    assert!(!out.csp_header.contains("nonce-"));

    // Seeded inline <script> inside deferred template chunk must fail closed.
    assert!(emit_deferred_slot_template("s1", "<script>alert(1)</script>").is_err());
    let tpl = emit_deferred_slot_template(
        "s1",
        "<div data-exact-island=\"exact-island/counter\"></div>",
    )
    .unwrap();
    assert!(tpl.starts_with("<template data-exact-swap=\"s1\">"));
}

#[test]
fn strict_csp_chunked_streaming_swaps_and_mounts_island_in_headless_chromium() {
    let chrome = std::env::var("CHROME")
        .ok()
        .filter(|p| std::path::Path::new(p).exists())
        .or_else(|| {
            let p = "/usr/bin/google-chrome";
            std::path::Path::new(p).exists().then(|| p.to_string())
        });
    let Some(chrome_path) = chrome else {
        return;
    };
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("..");
    if !root.join("node_modules/playwright-core").exists() {
        return;
    }
    let island_js = "export function mount(el){el.setAttribute('data-exact-mounted','yes');el.textContent='IslandReady';}";
    let mut import_map = BTreeMap::new();
    import_map.insert(
        "exact-island/counter".into(),
        (
            "/regions/counter.mjs".into(),
            sha256_b64(island_js.as_bytes()),
        ),
    );
    let head = emit_streaming_document_head(&StreamingHeadConfig {
        import_map,
        stream_script_src: "/regions/exact-stream.mjs".into(),
        inline_css: Some("exact-slot{display:block}".into()),
        frame_origins: Vec::new(),
    })
    .unwrap();
    let stream_js = emit_module_js(EXACT_STREAM_MJS);
    let deferred_chunk = emit_deferred_slot_template(
        "feed",
        "<div id=\"island-root\" data-exact-island=\"exact-island/counter\">Swapped</div>",
    )
    .unwrap();

    let script = r##"
import http from "node:http";
import { chromium } from "playwright-core";

const { chromePath, csp, headHtml, streamJs, islandJs, deferredChunk } = JSON.parse(process.env.EXACT_TEST_CFG);
let finishStream = null;
let streamClosed = false;

const server = http.createServer((req, res) => {
  if (req.url === "/regions/exact-stream.mjs") {
    res.writeHead(200, { "content-type": "text/javascript; charset=utf-8" });
    res.end(streamJs);
    return;
  }
  if (req.url === "/regions/counter.mjs") {
    res.writeHead(200, { "content-type": "text/javascript; charset=utf-8" });
    res.end(islandJs);
    return;
  }
  res.writeHead(200, {
    "content-type": "text/html; charset=utf-8",
    "content-security-policy": csp,
    "transfer-encoding": "chunked",
  });
  res.write(`<!doctype html><html><head>${headHtml}</head><body><exact-slot data-exact-slot="feed">Pending...</exact-slot>`);
  setTimeout(() => {
    res.write(deferredChunk);
  }, 60);
  finishStream = () => {
    if (!streamClosed) {
      streamClosed = true;
      res.end("</body></html>");
    }
  };
});

await new Promise((r) => server.listen(0, "127.0.0.1", r));
const port = server.address().port;
const browser = await chromium.launch({ executablePath: chromePath, headless: true, args: ["--no-sandbox"] });
try {
  const page = await browser.newPage();
  const cspErrors = [];
  page.on("pageerror", (e) => cspErrors.push(String(e)));
  page.on("console", (msg) => {
    if (msg.type() === "error" || msg.text().includes("Content Security Policy")) {
      cspErrors.push(msg.text());
    }
  });
  const nav = page.goto(`http://127.0.0.1:${port}/`, { waitUntil: "commit" });
  await nav;
  // Wait for deferred swap + SRI island mount WHILE the HTTP response is STILL open!
  await page.waitForFunction(() => {
    const el = document.querySelector("#island-root");
    return el && el.getAttribute("data-exact-mounted") === "yes" && el.textContent === "IslandReady";
  }, { timeout: 5000 });
  if (streamClosed) throw new Error("Stream closed before early swap/island mount completed!");
  finishStream();
  await page.waitForLoadState("domcontentloaded");
  if (cspErrors.length) throw new Error(`CSP/page errors: ${cspErrors.join("; ")}`);
  console.log("CHROMIUM_OK");
} finally {
  if (finishStream) finishStream();
  await browser.close();
  server.close();
}
"##;
    let cfg = serde_json::json!({
        "chromePath": chrome_path,
        "csp": head.csp_header,
        "headHtml": head.head_html,
        "streamJs": stream_js,
        "islandJs": island_js,
        "deferredChunk": deferred_chunk,
    })
    .to_string();
    let out = Command::new("node")
        .args(["--input-type=module", "-e", script])
        .env("EXACT_TEST_CFG", cfg)
        .current_dir(&root)
        .output()
        .expect("node must launch Chromium strict-CSP test");
    assert!(
        out.status.success(),
        "Chromium strict-CSP streaming test failed:\nstdout: {}\nstderr: {}",
        String::from_utf8_lossy(&out.stdout),
        String::from_utf8_lossy(&out.stderr)
    );
    assert!(String::from_utf8_lossy(&out.stdout).contains("CHROMIUM_OK"));
}

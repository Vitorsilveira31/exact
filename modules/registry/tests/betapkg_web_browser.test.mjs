// The Beta packages' Web adapters in real browsers (LLP 1172.008 E7).
//
// A loopback server serves each adapter as written, under `script-src 'self'` with no
// `unsafe-eval`, to a page whose driver (`betapkg_web_browser/driver.mjs`) loads every adapter,
// exercises it against the browser's own APIs (WebCrypto, popups, the clipboard, network and
// viewport events, notifications, sandboxed frames, file choosers, the microphone) and posts
// each check back. The test performs the trusted clicks, network changes, resizes and
// permission grants the driver asks for. Each seed edits one served adapter and the check
// written for its guard fails.
import { afterAll, expect, test } from "bun:test";
import { createHash, createPublicKey, verify } from "node:crypto";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { runInNewContext } from "node:vm";
import { tool } from "../../../tools/browser/paths.mjs";
import { suiteBrowser } from "../../../tools/browser/launch.mjs";
import { staticPublication } from "../../../web/serve/static-publication.mjs";
import { withStaticHandler } from "../../../web/tests/route-loading/publication-host.mjs";
import { scriptIn } from "../../../web/tests/support/browser.mjs";

const ROOT = resolve(import.meta.dir, "../../..");
const HERE = resolve(import.meta.dir, "betapkg_web_browser");
const PACKAGES = ["auth-session", "background", "clipboard", "contacts", "device", "in-app-browser", "keyboard", "local-auth", "local-server", "location", "media", "notifications", "oauth", "passkeys", "photos", "sign-in", "webview"];
const FRAME_ORIGIN = "https://frame.exact.test";
const CSP = `default-src 'self'; script-src 'self'; connect-src 'self' blob: http://localhost:*; frame-src ${FRAME_ORIGIN}; img-src 'self' blob:; media-src 'self' blob:`;
const PAGE = `<!doctype html><meta charset="utf-8"><title>Beta packages</title>
<button id="gesture">gesture</button>
<div id="root-a"><input id="input-a"></div><div id="root-b"><input id="input-b"></div>
<div id="frames"></div>
<script type="module" src="/driver.mjs"></script>`;
const FRAME = `<!doctype html><script>
let topNavigation = "allowed";
try { top.location.href = "https://evil.example/"; } catch { topNavigation = "blocked"; }
parent.postMessage({ frame: true, origin: self.origin, topNavigation }, "*");
</script>`;

/** Per engine: launch options, the permissions its context starts with, and the checks it
 * cannot run with the reason the driver gives. */
const ENGINES = {
  chromium: {
    launch: { args: ["--use-fake-device-for-media-stream", "--use-fake-ui-for-media-stream"] },
    permissions: ["clipboard-read", "clipboard-write", "microphone", "camera"],
    // The headless shell denies notifications even when the context grants them.
    skips: [
      "notifications: a granted reminder is shown",
      "notifications: destroy cancels a pending reminder",
      "notifications: a repeating reminder that fires after a revoke stops and a later grant shows nothing",
    ],
  },
  firefox: {
    launch: {
      firefoxUserPrefs: {
        "media.navigator.streams.fake": true,
        "media.navigator.permission.disabled": true,
        "dom.events.testing.asyncClipboard": true,
      },
    },
    permissions: [],
    skips: ["clipboard: a read inside a click returns what was written", "clipboard: HTML pastes as plain text", "clipboard: an address pastes as text and as a named link", "clipboard: a copied photo is an upright PNG", "clipboard: a copied photo names no place", "clipboard: a copied PNG is upright"],
  },
};

const html = (body, headers = {}) => new Response(body, { headers: { "content-type": "text/html", ...headers } });
const js = (body) => new Response(body, { headers: { "content-type": "text/javascript" } });
const base64Url = (bytes) => Buffer.from(bytes).toString("base64").replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");

/** `source` with each anchor, present exactly once, replaced. */
function mutated(source, edits, file) {
  for (const [anchor, replacement] of edits) {
    const count = source.split(anchor).length - 1;
    if (count !== 1) throw new Error(`seed anchor in ${file} matches ${count} times: ${anchor}`);
    source = source.replace(anchor, replacement);
  }
  return source;
}

const state = { page: null, context: null, seed: null, report: null, idp: null, choosers: 0 };
const server = Bun.serve({
  hostname: "127.0.0.1",
  port: 0,
  async fetch(request) {
    const url = new URL(request.url);
    const path = url.pathname;
    if (path === "/") return html(PAGE, { "content-security-policy": CSP });
    const picture = { "/photo.jpg": "assets/photo.jpg", "/turned.png": "assets/turned.png", "/damaged.png": "damaged.png" }[path];
    if (picture) return new Response(Bun.file(resolve(ROOT, "modules/packages/clipboard/tests/image", picture)));
    if (path === "/driver.mjs") return js(readFileSync(resolve(HERE, "driver.mjs")));
    if (path === "/callback.mjs") return js(readFileSync(resolve(HERE, "callback.mjs")));
    if (path === "/callback.html") return html('<!doctype html><script type="module" src="/callback.mjs"></script>', { "content-security-policy": "script-src 'self'" });
    const adapter = /^\/modules\/packages\/([a-z-]+)\/web\/([a-z-]+\.mjs)$/.exec(path);
    if (adapter && PACKAGES.includes(adapter[1]) && !adapter[2].endsWith(".test.mjs")) {
      const rel = `${adapter[1]}/web/${adapter[2]}`;
      let source = readFileSync(resolve(ROOT, "modules/packages", rel), "utf8");
      if (state.seed?.file === rel) source = mutated(source, state.seed.edits, rel);
      return js(source);
    }
    if (path === "/idp/authorize") {
      state.idp.challenge = url.searchParams.get("code_challenge");
      state.idp.stateLength = (url.searchParams.get("state") ?? "").length;
      const returned = url.searchParams.get("mode") === "wrong-state" ? "other" : url.searchParams.get("state");
      return Response.redirect(`${url.origin}/callback.html?code=code-1&state=${encodeURIComponent(returned)}`, 302);
    }
    if (path === "/idp/token" && request.method === "POST") {
      const form = new URLSearchParams(await request.text());
      state.idp.tokenCalls += 1;
      const challenge = base64Url(createHash("sha256").update(form.get("code_verifier") ?? "").digest());
      if (form.get("code") !== "code-1" || challenge !== state.idp.challenge) return new Response("bad verifier", { status: 400 });
      state.idp.verified = true;
      return Response.json({ access_token: "at-1", refresh_token: "rt-1", expires_in: 3600 });
    }
    if (path === "/idp/last") return Response.json(state.idp);
    if (path === "/idp/auth-session") return Response.redirect(`${url.origin}/callback.html?state=${encodeURIComponent(url.searchParams.get("state"))}`, 302);
    if (path === "/idp/hold") return html("<!doctype html><p>waiting</p>");
    if (path === "/action") return Response.json(await act(url.searchParams.get("name"), url.searchParams.get("arg")));
    if (path === "/report" && request.method === "POST") {
      state.report(JSON.parse(await request.text()));
      return new Response("ok");
    }
    return new Response("not found", { status: 404 });
  },
});

/** The trusted input and browser changes the driver asks for. */
async function act(name, arg) {
  try {
    if (name === "click") await state.page.click(arg);
    else if (name === "offline-blip") {
      // Answered first: an offline page cannot read the answer. Offline for 200 ms, then back.
      const context = state.context;
      setTimeout(async () => {
        await context.setOffline(true);
        await Bun.sleep(200);
        await context.setOffline(false);
      }, 50);
    }
    else if (name === "resize") {
      const [width, height] = arg.split("x").map(Number);
      await state.page.setViewportSize({ width, height });
    } else if (name === "grant") await state.context.grantPermissions([arg], { origin: server.url.origin });
    else if (name === "revoke") await state.context.clearPermissions();
    else return { ok: false, error: `unknown action ${name}` };
    return { ok: true };
  } catch (error) {
    return { ok: false, error: String(error?.message ?? error) };
  }
}

const browsers = {};
afterAll(async () => {
  for (const b of Object.values(browsers)) await b.close();
  server.stop(true);
});

/** Loads the driver in a fresh context of `engine` (only `only`'s checks when given) and
 * returns its checks. */
async function run(engine, { only = null, seed = null } = {}) {
  const spec = ENGINES[engine];
  browsers[engine] ??= await suiteBrowser(engine, spec.launch);
  const context = await browsers[engine].newContext({ permissions: spec.permissions, viewport: { width: 1000, height: 700 } });
  await context.route(`${FRAME_ORIGIN}/**`, (route) => route.fulfill({ status: 200, contentType: "text/html", body: FRAME }));
  const page = await context.newPage();
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  state.choosers = 0;
  page.on("filechooser", async (chooser) => {
    state.choosers += 1;
    // The first chooser picks a PNG; a later one stays open until the session ends it.
    if (state.choosers === 1) {
      await chooser.setFiles({ name: "a.png", mimeType: "image/png", buffer: Buffer.from([137, 80, 78, 71, 13, 10, 26, 10, 0]) });
    }
  });
  Object.assign(state, { page, context, seed, idp: { tokenCalls: 0, verified: false } });
  const report = new Promise((resolve) => (state.report = resolve));
  const query = new URLSearchParams({ engine, ...(only ? { only } : {}) });
  await page.goto(`${server.url.origin}/?${query}`);
  const results = await Promise.race([report, Bun.sleep(90_000).then(() => null)]);
  await context.close();
  if (!results) throw new Error(`${engine}: the driver never reported; page errors: ${errors.join("; ")}`);
  return results;
}

const name = (r) => `${r.pkg}: ${r.name}`;

for (const engine of Object.keys(ENGINES)) {
  test(`every Beta package's Web adapter passes in ${engine}`, async () => {
    const results = await run(engine);
    const failed = results.filter((r) => !r.ok).map((r) => `${name(r)}: ${r.detail}`);
    const skipped = results.filter((r) => r.skipped).map(name).sort();
    const packages = new Set(results.map((r) => r.pkg));
    console.log(`${engine}: ${results.length - skipped.length} checks passed, ${skipped.length} skipped, ${failed.length} failed`);
    for (const r of results.filter((r) => r.skipped)) console.log(`  skipped ${name(r)}: ${r.skipped}`);
    expect(failed).toEqual([]);
    expect(skipped).toEqual([...ENGINES[engine].skips].sort());
    for (const pkg of PACKAGES) expect(packages.has(pkg)).toBe(true);
    expect(results.length).toBe(EXPECTED_CHECKS);
  }, 180_000);
}

const EXPECTED_CHECKS = 187;

/** One guard removed from a served adapter, and the check written for it. */
const SEEDS = [
  { tag: "browser-opener", file: "in-app-browser/web/in-app-browser.mjs", edits: [["tab.opener = null;", ""]], fails: "in-app-browser: the tab has no opener" },
  { tag: "browser-listener", file: "in-app-browser/web/in-app-browser.mjs", edits: [['signal?.removeEventListener("abort", cancel);', ""]], fails: "in-app-browser: destroy leaves no listener or interval" },
  { tag: "contacts-cause", file: "contacts/web/contacts.mjs", edits: [["if (!contacts?.select)", "if (false)"]], fails: "contacts: a browser without a picker says so" },
  { tag: "contacts-lacks", file: "contacts/web/contacts.mjs", edits: [[".catch(error => explain(contacts, properties, error))", ""]], fails: "contacts: a picker without addresses is named" },
  { tag: "contacts-abort", file: "contacts/web/contacts.mjs", edits: [['signal?.addEventListener("abort", cancel, {once: true});', ""]], fails: "contacts: an abort ends a waiting call" },
  { tag: "location-denied", file: "location/web/location.mjs", edits: [['1: "denied"', '1: "unavailable"']], fails: "location: error 1 answers denied without a position" },
  { tag: "location-abort", file: "location/web/location.mjs", edits: [['signal?.addEventListener("abort", cancel, {once: true});', ""]], fails: "location: an abort cancels a waiting request" },
  { tag: "passkeys-derived", file: "passkeys/web/passkeys.mjs", edits: [["extensions.prf = {enabled: extensions.prf.enabled};", ";"]], fails: "passkeys: the JSON for the server has no derived value" },
  { tag: "passkeys-cancelled", file: "passkeys/web/passkeys.mjs", edits: [['NotAllowedError: "cancelled"', 'NotAllowedError: "refused"']], fails: "passkeys: NotAllowedError answers cancelled" },
  { tag: "passkeys-press", file: "passkeys/web/passkeys.mjs", edits: [["doc.hidden || win.navigator.userActivation?.isActive === false", "false"]], fails: "passkeys: a request without a press opens nothing" },
  { tag: "passkeys-busy", file: "passkeys/web/passkeys.mjs", edits: [['if (open) throw failure("busy", "Another passkey request is open.");', ""]], fails: "passkeys: a second request answers busy" },
  { tag: "passkeys-abort", file: "passkeys/web/passkeys.mjs", edits: [['signal?.addEventListener("abort", cancel, {once: true});', ""]], fails: "passkeys: an abort ends a waiting request" },
  { tag: "passkeys-wait", file: "passkeys/web/passkeys.mjs", edits: [["made = await win.navigator.credentials[method]", "await 0; made = await win.navigator.credentials[method]"]], fails: "passkeys: an immediate request leaves in the task of the press" },
  { tag: "oauth-state", file: "oauth/web/oauth.mjs", edits: [["if (!constantTimeEqual(returnedState, state)) {", "if (false) {"]], fails: "oauth: a callback with another state is refused before the token exchange" },
  { tag: "oauth-s256", file: "oauth/web/oauth.mjs", edits: [["return base64UrlEncode(new Uint8Array(digest));", "return base64UrlEncode(new Uint8Array(digest).reverse());"]], fails: "oauth: WebCrypto S256 challenge matches RFC 7636" },
  { tag: "auth-session-destroy", file: "auth-session/web/auth-session.mjs", edits: [['activeCleanup(makeError("SESSION_DESTROYED"', 'void (makeError("SESSION_DESTROYED"']], fails: "auth-session: destroy ends an open sheet" },
  { tag: "clipboard-photo", file: "clipboard/web/clipboard.mjs", edits: [["return new Uint8Array(await png.arrayBuffer());", "return PNG_SIGNATURE;"]], fails: "clipboard: a photo of the app reaches the clipboard" },
  { tag: "clipboard-turned", file: "clipboard/web/clipboard.mjs", edits: [["if (isPng && !chunksOf(bytes, 0x65584966).length)", "if (isPng)"]], fails: "clipboard: a copied PNG is upright" },
  { tag: "clipboard-damaged", engine: "firefox", file: "clipboard/web/clipboard.mjs", edits: [['throw makeError("INVALID_IMAGE", "the pixels of the picture are damaged");', ""]], fails: "clipboard: a damaged PNG names its reason" },
  { tag: "clipboard-activation", file: "clipboard/web/clipboard.mjs", edits: [["if (needsActivation && call.userActivation !== true) {", "if (false) {"]], fails: "clipboard: a read without user activation is refused" },
  { tag: "device-listener", file: "device/web/device.mjs", edits: [['win.removeEventListener("online", onNetworkSignal);', ""]], fails: "device: destroy leaves no listener or interval" },
  { tag: "device-global", file: "device/web/device.mjs", edits: [['export const PACKAGE_ID = "@exact/device";', 'export const PACKAGE_ID = "@exact/device";\nglobalThis.exactDeviceLeak = 1;']], fails: "device: device.mjs loads with no global added" },
  { tag: "keyboard-root", file: "keyboard/web/keyboard.mjs", edits: [["        root.contains(active);", "        true;"]], fails: "keyboard: another session's dismiss leaves the focus" },
  { tag: "webview-sandbox", file: "webview/web/webview.mjs", edits: [['export const DEFAULT_SANDBOX = "allow-scripts allow-forms";', 'export const DEFAULT_SANDBOX = "allow-scripts allow-forms allow-same-origin";']], fails: "webview: the framed page runs in an opaque origin and cannot navigate the top" },
  { tag: "webview-partition", file: "webview/web/webview.mjs", edits: [['    if (partition !== null) {\n      throw new DeclaredRefusalError("attachPartition");\n    }\n', ""]], fails: "webview: a partitioned mount is refused" },
  { tag: "photos-revoke", file: "photos/web/photos.mjs", edits: [["    for (const url of objectUrls) {\n      revokeObjectURL(url);\n    }\n", ""]], fails: "photos: destroy revokes the staged object URLs" },
  { tag: "local-server-refusal", file: "local-server/web/local-server.mjs", edits: [['throw new DeclaredRefusalError("bindLoopback");', "return { listenerId: 1 };"]], fails: "local-server: bindLoopback is the declared Web refusal" },
  { tag: "notifications-permission", file: "notifications/web/notifications.mjs", edits: [["    requireGranted();\n    clearTimer(reminder.id);", "    clearTimer(reminder.id);"]], fails: "notifications: a reminder without the permission is refused and leaves no record" },
  { tag: "sign-in-apple-destroy", file: "sign-in/web/apple.mjs", edits: [['      attempt?.abort(makeError("SESSION_DESTROYED"', '      void (makeError("SESSION_DESTROYED"']], fails: "sign-in: destroy ends an Apple sign-in the provider never answers" },
  { tag: "media-fragmented-by-type", file: "media/web/audio.mjs", edits: [["fragmentedMp4 = await hasMovieFragment(blob);", 'fragmentedMp4 = /mp4/i.test(String(rec?.mimeType ?? ""));']], fails: "media: an MP4 recording with one moov and no moof is not fragmented MP4" },
  { tag: "media-moof", file: "media/web/audio.mjs", edits: [['if (type === "moof") return true;', 'if (type === "moof") return false;']], fails: "media: an MP4 recording with a moof box is fragmented MP4" },
  { tag: "media-camera-revoke", file: "media/web/camera.mjs", edits: [["          URLObj.revokeObjectURL(url);\n", ""]], fails: "media: destroy revokes the photo's object URL" },
  { tag: "sign-in-apple-digest-race", file: "sign-in/web/apple.mjs", edits: [["        if (controller.signal.aborted) throw controller.signal.reason;\n        // A `destroy()` after the digest settled but before this line opens no sheet.\n        ensureAlive();\n", ""]], fails: "sign-in: an Apple destroy after the nonce digest settles opens no sheet" },
  { tag: "sign-in-google-destroy", file: "sign-in/web/google.mjs", edits: [['      attempt?.abort(makeError("SESSION_DESTROYED"', '      void (makeError("SESSION_DESTROYED"']], fails: "sign-in: destroy ends a Google sign-in the prompt never answers" },
  { tag: "once-listener-kept", file: "sign-in/web/google.mjs", edits: [['      controller.signal.removeEventListener("abort", onAbort);\n', ""]], fails: "sign-in: destroy leaves no listener or interval" },
  { tag: "import-listener", file: "device/web/device.mjs", edits: [['export const PACKAGE_ID = "@exact/device";', 'export const PACKAGE_ID = "@exact/device";\nglobalThis.addEventListener("online", () => {});']], fails: "device: destroy leaves no listener or interval" },
  { tag: "notifications-unavailable", file: "notifications/web/notifications.mjs", edits: [["    requireShowable();\n", ""]], fails: "notifications: a page with neither the Notification API nor a service worker refuses a reminder" },
  // The headless Chromium shell keeps notifications denied, so the revoke-and-grant check runs in Firefox.
  { tag: "notifications-revoked-interval", engine: "firefox", file: "notifications/web/notifications.mjs", edits: [["      clearTimer(reminder.id);\n      active.delete(reminder.id);\n", "      active.delete(reminder.id);\n"]], fails: "notifications: a repeating reminder that fires after a revoke stops and a later grant shows nothing" },
  { tag: "background-eval", file: "background/web/background.mjs", edits: [['export const PACKAGE_ID = "@exact/background";', 'export const PACKAGE_ID = "@exact/background";\ntry { eval("1"); } catch {}']], fails: "page: no script was refused by the page's policy (no eval)" },
];

test("each seeded adapter guard fails the check written for it, in chromium unless the seed names an engine", async () => {
  const refused = [];
  for (const seed of SEEDS) {
    const pkg = seed.file.split("/")[0];
    const results = await run(seed.engine ?? "chromium", { only: pkg, seed });
    const failed = results.filter((r) => !r.ok).map(name);
    expect({ seed: seed.tag, failed: failed.includes(seed.fails) }).toEqual({ seed: seed.tag, failed: true });
    refused.push(seed.tag);
    console.log(`${seed.tag}: refused by "${seed.fails}"`);
  }
  expect(refused.length).toBe(SEEDS.length);
}, 600_000);

test("published package commands send named options after an accepted turn on a nested route", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-published-clipboard-"));
  const browser = await suiteBrowser();
  const manifest = {app: {id: "dev.exact.packagecopy", name: "Clipboard"}, packages: ["@exact/clipboard"]};
  const source = `use writeText from "@exact/clipboard"
routes nav:
  home "/":
    entry "/entries/:id"

component App:
  state draft = ""
  state count = 1
  state divisor = 0
  action edit(value: string):
    draft = value
  action refuse:
    writeText(text="refused")
    count = 1 / divisor
  action copy:
    writeText(text=draft)
    writeText(text="finished")
  view:
    column:
      input value=draft input=edit aria-label="Text to copy" testId="draft"
      text top(nav).name testId="active-route"
      text count.toString() testId="count"
      button press=refuse testId="refuse":
        text "Refuse"
      button press=copy testId="copy":
        text "Copy"
`;
  try {
    writeFileSync(join(app, "app.contract"), source);
    function publish(grants, out, development) {
      writeFileSync(join(app, "app.json"), JSON.stringify({...manifest, grants}));
      const args = [exact, "--static-web", "build", app, "--out", out, "--json"];
      if (development) args.push("--dev");
      const result = Bun.spawnSync(args, {cwd: ROOT});
      return JSON.parse(result.stdout.toString());
    }
    const denied = publish([], join(app, "denied"), false);
    expect(denied.findings.map(f => f.message).join(" ")).toContain("clipboard.write");
    for (const dev of [false, true]) {
      const site = join(app, dev ? "dev" : "release");
      const result = publish(["clipboard.write"], site, dev);
      expect(result.verdict, JSON.stringify(result.findings)).toBe("pass");
      writeFileSync(site + ".json", JSON.stringify(result));
      await withStaticHandler(site, async origin => {
        const page = await browser.newPage();
        try {
          await page.addInitScript(() => {
            globalThis.writes = [];
            Object.defineProperty(navigator, "clipboard", {value: {writeText: async text => { writes.push(text); }}});
          });
          await page.goto(new URL("/entries/42", origin).href);
          expect(await page.getByTestId("active-route").textContent()).toBe("entry");
          await page.getByTestId("draft").fill("Field notes 📝");
          await page.getByTestId("refuse").click();
          await page.getByTestId("copy").click();
          await page.waitForFunction(() => writes.includes("finished"), null, {timeout: 3000});
          expect(await page.evaluate(() => writes)).toEqual(["Field notes 📝", "finished"]);
          expect(await page.getByTestId("count").textContent()).toBe("1");
        } finally {
          await page.close();
        }
      });
    }
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

for (const engine of ["chromium", "firefox", "webkit"]) test(`a published app signs in again after its window was closed or cancelled in ${engine}`, async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-sign-in-window-"));
  const browser = await suiteBrowser(engine);
  const callback = "https://app.example/callback", idp = `${server.url.origin}/idp/hold`;
  const source = `use openAuthSession, AuthResult from "@exact/auth-session"
use getInfo, DeviceInfo from "@exact/device"
component App:
  mutation signed as shape AuthResult
  mutation other as shape AuthResult
  mutation info as shape DeviceInfo
  action sign:
    send signed = openAuthSession(url="${idp}", callback="${callback}", state="one")
  action again:
    send other = openAuthSession(url="${idp}", callback="${callback}", state="other")
  action stop:
    signed = none
  action read:
    send info = getInfo()
  view:
    column:
      button "Sign in" press=sign
      button "Other" press=again
      button "Cancel" press=stop
      button "Read" press=read
      text (match failure(signed) { case some(why) => why.code, case none => pending(signed) ? "waiting" : "idle" }) testId="signed"
      text (match failure(other) { case some(why) => why.message, case none => pending(other) ? "waiting" : "idle" }) testId="other"
      text (match info { case some(_) => "read", case none => "none" }) testId="info"
`;
  try {
    writeFileSync(join(app, "app.contract"), source);
    writeFileSync(join(app, "app.json"), JSON.stringify({
      app: {id: "dev.exact.signin", name: "Sign in"}, packages: ["@exact/auth-session", "@exact/device"],
      grants: ["auth.callback", "auth.callback " + callback],
    }));
    const site = join(app, "site");
    const built = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
    expect(built.exitCode, built.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", built.stdout);
    await withStaticHandler(site, async origin => {
      const context = await browser.newContext();
      try {
        const page = await context.newPage();
        await page.goto(origin);
        const press = name => page.getByRole("button", {name, exact: true}).click();
        const shows = (id, text) => page.getByTestId(id).filter({hasText: text}).waitFor({timeout: 5000});
        const opened = async name => {
          const [window] = await Promise.all([context.waitForEvent("page", {timeout: 5000}), press(name)]);
          await window.getByText("waiting").waitFor();
          return window;
        };
        let window = await opened("Sign in");
        // The other packages answer while a person signs in.
        await press("Read");
        await shows("info", "read");
        await press("Other");
        await shows("other", "a sign-in window is already open");
        await window.close();
        window = await opened("Other");
        await shows("signed", "Cancelled");
        await window.close();
        window = await opened("Sign in");
        await shows("signed", "waiting");
        await Promise.all([window.waitForEvent("close", {timeout: 5000}), press("Cancel")]);
        await shows("signed", "idle");
        // A second press replaces the call, and with it the window.
        window = await opened("Sign in");
        const next = await opened("Sign in");
        expect(window.isClosed()).toBe(true);
        await shows("signed", "waiting");
        expect(next.isClosed()).toBe(false);
      } finally {
        await context.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 60000);

for (const engine of ["chromium", "firefox", "webkit"]) test(`a package call that waits for a person holds no other package's call in ${engine}`, async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-waiting-calls-"));
  const browser = await suiteBrowser(engine);
  try {
    writeFileSync(join(app, "app.json"), JSON.stringify({
      app: {id: "dev.exact.waiting", name: "Waiting"},
      packages: ["clipboard", "device", "media", "notifications", "photos"].map(name => "@exact/" + name),
      grants: ["clipboard.read", "clipboard.write", "media.camera", "media.microphone", "notifications.deliver"],
    }));
    writeFileSync(join(app, "app.contract"), `use readText, writeText, ClipboardText from "@exact/clipboard"
use getInfo, DeviceInfo from "@exact/device"
use startAudioRecording, stopAudioRecording, takePhoto, RecordingOutput from "@exact/media"
use scheduleLocal from "@exact/notifications"
use pickMedia, PhotoAsset from "@exact/photos"
component App:
  mutation info as shape DeviceInfo
  mutation pasted as shape ClipboardText
  mutation clip as shape RecordingOutput
  mutation photo as shape string
  mutation picked as shape PhotoAsset[]
  action read:
    send info = getInfo()
  action clear:
    info = none
  action paste:
    writeText(text="copied")
    send pasted = readText()
  action record:
    startAudioRecording()
  action stop:
    send clip = stopAudioRecording()
  action shoot:
    send photo = takePhoto()
  action pick:
    send picked = pickMedia()
  action remind:
    scheduleLocal(id="review", title="Read", requestPermission=true)
  view:
    column:
      button "Read" press=read
      button "Clear" press=clear
      button "clipboard" press=paste
      button "microphone" press=record
      button "Stop" press=stop
      button "camera" press=shoot
      button "picker" press=pick
      button "notifications" press=remind
      text (match info { case some(_) => "read", case none => "none" }) testId="info"
      text (match clip { case some(c) => \`clip \${c.durationMs}\`, case none => "none" }) testId="clip"
      text (failed(photo) || failed(picked) ? "failed" : "well") testId="calls"
`);
    const site = join(app, "site");
    const built = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
    expect(built.exitCode, built.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", built.stdout);
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage();
      await page.addInitScript(() => {
        // Nobody answers what the browser asks.
        window.asked = [];
        const ask = what => { window.asked.push(what); return new Promise(() => {}); };
        const set = (name, value) => Object.defineProperty(navigator, name, {value, configurable: true});
        set("clipboard", {
          readText: () => ask("clipboard"),
          writeText: () => new Promise(done => setTimeout(done, 50)).then(() => { window.asked.push("copy"); }),
        });
        set("mediaDevices", {getUserMedia: ({video}) => ask(video ? "camera" : "microphone")});
        window.MediaRecorder ??= class {};
        window.Notification = class {
          static permission = "default";
          static requestPermission() { return ask("notifications"); }
        };
        HTMLInputElement.prototype.showPicker = () => { ask("picker"); };
      });
      await page.goto(origin);
      const press = name => page.getByRole("button", {name, exact: true}).click();
      const shows = (id, text) => page.getByTestId(id).filter({hasText: text}).waitFor({timeout: 5000});
      const asked = list => page.waitForFunction(list => window.asked.join() === list, list.join(), {timeout: 5000});
      const waiting = ["clipboard", "microphone", "camera", "picker", "notifications"];
      for (const [i, name] of waiting.entries()) {
        await press("Clear");
        await shows("info", "none");
        await press(name);
        await asked(["copy", ...waiting.slice(0, i + 1)]);
        await press("Read");
        await shows("info", "read");
      }
      // A second press replaces the call and asks again.
      for (const name of ["camera", "picker"]) {
        await press(name);
        await asked(["copy", ...waiting, ...(name === "camera" ? ["camera"] : ["camera", "picker"])]);
      }
      await shows("calls", "well");
      // A recording that has not opened the microphone ends without a file, and the next one can start.
      await press("Stop");
      await shows("clip", "clip 0");
      await press("microphone");
      await asked(["copy", ...waiting, "camera", "picker", "microphone"]);
      await page.close();
    });
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 60000);

test("a published app makes a passkey, signs in with it and keeps the derived value from its server", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-passkeys-"));
  const browser = await suiteBrowser();
  const challenge = base64Url(Buffer.alloc(32, 0xfb));
  const prf = { eval: { first: base64Url("notes-key-v1") } };
  const creation = JSON.stringify({
    challenge, rp: { name: "Notes" }, user: { id: "AQ", name: "ada", displayName: "Ada" },
    pubKeyCredParams: [{ type: "public-key", alg: -7 }],
    authenticatorSelection: { residentKey: "required", userVerification: "required" }, extensions: { prf },
  });
  const request = JSON.stringify({ challenge, userVerification: "required", extensions: { prf } });
  const source = `use getClientCapabilities, PasskeyCapabilities, create, get, isSupported, PasskeyResult, signalCurrentUserDetails, PasskeyUpdate from "@exact/passkeys"
component App:
  mutation update as shape PasskeyUpdate
  mutation immediate as shape PasskeyResult
  action nearby:
    send immediate = get(options=request, preferImmediatelyAvailableCredentials=true)
  action rename:
    send update = signalCurrentUserDetails(rpId="localhost", userId="AQ", name="new-login", displayName="New name")
  mutation capabilities as shape PasskeyCapabilities
  action inspectDevice:
    send capabilities = getClientCapabilities()
  state creation = ""
  state request = ""
  mutation made as shape PasskeyResult
  mutation signed as shape PasskeyResult
  mutation ready as shape bool
  action setCreation(value: string):
    creation = value
  action setRequest(value: string):
    request = value
  action look:
    send ready = isSupported()
  action register:
    send made = create(options=creation)
  action enter:
    send signed = get(options=request)
  view:
    column:
      text (match made { case some(r) => match r.failure { case some(f) => f.code, case none => "" }, case none => "" }) testId="code"
      button "Nearby" press=nearby
      text (match immediate { case some(i) => i.status, case none => "" }) testId="nearby"
      button "Rename" press=rename
      text (match update { case some(u) => u.status, case none => "" }) testId="update"
      button "Inspect" press=inspectDevice
      if match capabilities { case some(c) => c.userVerifyingPlatformAuthenticator ?? false, case none => false }:
        text "Authenticator available"
      input value=creation input=setCreation aria-label="Creation options"
      input value=request input=setRequest aria-label="Request options"
      button "Register" press=register
      button "Sign in" press=enter
      button "Check" press=look
      if match ready { case some(works) => works, case none => false }:
        text "Passkeys work here"
${["made", "signed"].map((id) => `      text (match ${id} { case some(r) => \`\${r.status} \${match r.prf { case some(p) => p.first ?? "", case none => "" }} \${r.credential ?? ""}\`, case none => "" }) testId="${id}"\n`).join("")}`;
  try {
    writeFileSync(join(app, "app.contract"), source);
    const publish = (grants) => {
      writeFileSync(join(app, "app.json"), JSON.stringify({ app: { id: "dev.exact.passkeys", name: "Notes" }, packages: ["@exact/passkeys"], grants }));
      const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", join(app, "site"), "--json"], { cwd: ROOT });
      return JSON.parse(build.stdout.toString());
    };
    expect(publish([]).findings.map((f) => f.message).join(" ")).toContain("passkeys");
    // A page belongs to its own domain, so app.json names none.
    const result = publish(["passkeys"]);
    expect(result.verdict, JSON.stringify(result.findings)).toBe("pass");
    writeFileSync(join(app, "site.json"), JSON.stringify(result));
    await withStaticHandler(join(app, "site"), async (address) => {
      // An IP address cannot own a passkey.
      const origin = address.replace("127.0.0.1", "localhost");
      const page = await browser.newPage();
      try {
        const cdp = await page.context().newCDPSession(page);
        await cdp.send("WebAuthn.enable");
        const { authenticatorId } = await cdp.send("WebAuthn.addVirtualAuthenticator", { options: {
          protocol: "ctap2", ctap2Version: "ctap2_1", transport: "internal", hasResidentKey: true,
          hasUserVerification: true, isUserVerified: true, hasPrf: true, automaticPresenceSimulation: true,
        } });
        await page.goto(origin);
        await page.getByRole("button", { name: "Inspect" }).click();
        await page.getByText("Authenticator available").waitFor({ timeout: 5000 });
        await page.getByLabel("Creation options").fill(creation);
        await page.getByLabel("Request options").fill(request);
        const ceremony = async (button, id) => {
          await page.getByRole("button", { name: button }).click();
          await page.waitForFunction((id) => document.querySelector(`[data-testid=${id}]`).textContent, id, { timeout: 5000 });
          const [status, derived, ...json] = (await page.getByTestId(id).textContent()).split(" ");
          expect(status).toBe("completed");
          expect(json.join(" ")).not.toContain(derived || "results");
          return { derived, ...JSON.parse(json.join(" ")) };
        };
        const made = await ceremony("Register", "made");
        const signed = await ceremony("Sign in", "signed");
        expect(made.clientExtensionResults.prf).toEqual({ enabled: true });
        expect(signed.clientExtensionResults.prf).toEqual({});
        expect(Buffer.from(signed.derived, "base64url").length).toBe(32);
        // The server's half: the key of the registration verifies the sign-in.
        const bytes = (text) => Buffer.from(text, "base64url");
        const { authenticatorData, clientDataJSON, signature } = signed.response;
        expect(JSON.parse(bytes(clientDataJSON))).toMatchObject({ type: "webauthn.get", challenge, origin: new URL(origin).origin });
        const key = createPublicKey({ key: bytes(made.response.publicKey), format: "der", type: "spki" });
        const covered = Buffer.concat([bytes(authenticatorData), createHash("sha256").update(bytes(clientDataJSON)).digest()]);
        expect(signed.id).toBe(made.id);
        expect(verify("sha256", covered, key, bytes(signature))).toBe(true);
        await page.getByRole("button", {name: "Rename"}).click();
        await page.getByText("submitted", {exact: true}).waitFor({timeout: 5000});
        // Chrome also refuses immediate requests in private browser contexts.
        const supports = await page.evaluate(async () => (await PublicKeyCredential.getClientCapabilities()).immediateGet);
        await page.getByRole("button", {name: "Nearby"}).click();
        await page.waitForFunction(() => document.querySelector("[data-testid=nearby]").textContent, null, {timeout: 5000});
        const status = await page.getByTestId("nearby").textContent();
        expect(supports ? ["completed", "cancelled"] : ["unsupported"]).toContain(status);
        // A second registration that excludes the new key gives a real DOMException.
        await page.getByLabel("Creation options").fill(JSON.stringify({
          ...JSON.parse(creation), excludeCredentials: [{ type: "public-key", id: made.id }],
        }));
        await page.getByRole("button", { name: "Register" }).click();
        await page.getByText("InvalidStateError", { exact: true }).waitFor({ timeout: 5000 });
        expect(await page.getByTestId("made").textContent()).toMatch(/^exists /);
        // The app's first press finds the answer that the page asked for when it opened.
        const first = await browser.newPage();
        try {
          await first.addInitScript(() => {
            PublicKeyCredential.getClientCapabilities = async () => ({ immediateGet: true });
            CredentialsContainer.prototype.get = async ({ uiMode }) => {
              window.asked = [uiMode, navigator.userActivation.isActive];
              throw new DOMException("", "NotAllowedError");
            };
          });
          await first.goto(origin);
          await first.getByLabel("Request options").fill(request);
          await first.getByRole("button", { name: "Nearby" }).click();
          await first.getByText("cancelled", { exact: true }).waitFor({ timeout: 5000 });
          expect(await first.evaluate(() => window.asked)).toEqual(["immediate", true]);
        } finally {
          await first.close();
        }
        // Nobody answers the next request. Another call still gets its reply.
        await cdp.send("WebAuthn.setAutomaticPresenceSimulation", { authenticatorId, enabled: false });
        await page.getByRole("button", { name: "Sign in" }).click();
        await page.getByRole("button", { name: "Check" }).click();
        await page.getByText("Passkeys work here").waitFor({ timeout: 5000 });
      } finally {
        await page.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(app, { recursive: true, force: true });
  }
}, 30000);

test("a published app opens the contact picker from a press, and a newer choice ends the wait for the first", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const dir = mkdtempSync(join(tmpdir(), "exact-contacts-"));
  const site = join(dir, "site");
  const browser = await suiteBrowser();
  try {
    const build = Bun.spawnSync([exact, "--static-web", "build", "modules/packages/contacts/tests/invite", "--out", site, "--json"], {cwd: ROOT});
    const result = JSON.parse(build.stdout.toString());
    expect(result.verdict, JSON.stringify(result.findings)).toBe("pass");
    writeFileSync(site + ".json", JSON.stringify(result));
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage();
      try {
        await page.addInitScript(() => {
          window.calls = [];
          // The provider listens on the signal of its call just before it opens the picker.
          let signal;
          AbortSignal.prototype.addEventListener = function (...args) {
            signal = this;
            return EventTarget.prototype.addEventListener.apply(this, args);
          };
          Object.defineProperty(navigator, "contacts", {value: {select: (properties, options) => new Promise(answer => {
            calls.push({asked: [properties, options.multiple, navigator.userActivation.isActive], answer, signal});
            signal = undefined;
          })}});
        });
        await page.goto(origin);
        const press = async (id, count) => {
          await page.getByTestId(id).click({timeout: 5000});
          await page.waitForFunction(count => calls.length === count, count, {timeout: 5000});
        };
        const shows = text => page.getByTestId("status").and(page.getByText(text, {exact: true})).waitFor({timeout: 5000});
        await press("invite", 1);
        await press("write", 2);
        expect(await page.evaluate(() => calls.map(call => call.asked))).toEqual([[["name", "tel"], true, true], [["email"], false, true]]);
        expect(await page.evaluate(() => calls.map(call => call.signal?.aborted))).toEqual([true, false]);
        await page.evaluate(() => {
          calls[0].answer([{name: ["Ada"], tel: ["555-0100"]}, {name: ["Grace"], tel: []}]);
          calls[1].answer([{email: ["ada@example.com"]}]);
        });
        await shows("1 chosen");
        await page.getByText("ada@example.com", {exact: true}).waitFor({timeout: 5000});
        await press("invite", 3);
        await page.evaluate(() => calls[2].answer([]));
        await shows("0 chosen");
      } finally {
        await page.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(dir, {recursive: true, force: true});
  }
}, 30000);

test("a local provider can retry a stopped recording and discard it", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-voice-"));
  const site = join(app, "release");
  const browser = await suiteBrowser("chromium", ENGINES.chromium.launch);
  try {
    writeFileSync(join(app, "app.contract"), `use startAudioRecording, stopAudioRecording, RecordingOutput from "@exact/media"
use recognize from "local/voice"
component App:
  mutation stopped as shape RecordingOutput
  mutation transcript as shape string
  action record:
    startAudioRecording()
  action finish:
    send stopped = stopAudioRecording()
  action attempt(file: string):
    send transcript = recognize(path=file)
  view:
    column:
      button "Record" press=record
      button "Stop" press=finish
      match stopped:
        some(result):
          match result.path:
            some(file):
              button "Recognize" press=attempt(file)
            none:
              text "No clip"
        none:
          text "Waiting"
      text (failed(transcript) ? "Retry" : "Ready")
`);
    const provider = join(app, "modules/voice");
    mkdirSync(join(provider, "web"), {recursive: true});
    writeFileSync(join(provider, "module.contract"), `module:
  requires fs.read
  requires fs.write
  async recognize(path: string) -> string
`);
    writeFileSync(join(provider, "web/index.mjs"), `
export function implementation({storage}) {
  const reads = [];
  return {async recognize({path}) {
    const bytes = new Uint8Array(await storage.fs.readFile(path));
    reads.push([path, [...bytes]]);
    bytes.fill(0);
    if (reads.length === 1) throw Error("recognizer unavailable");
    await storage.fs.rm(path);
    try { await storage.fs.readFile(path); }
    catch (error) { window.result = [reads, error.code]; }
    return "recognized";
  }};
}`);
    function publish(scope) {
      writeFileSync(join(app, "app.json"), JSON.stringify({
        app: {id: "dev.exact.voice", name: "Voice"},
        packages: ["@exact/media", "local/voice"],
        grants: ["media.microphone", "fs.read " + scope, "fs.write " + scope],
      }));
      const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
      return JSON.parse(build.stdout.toString());
    }
    const denied = publish("app:/tmp2").findings.map(f => f.message).join(" ");
    expect(denied).toContain("fs.read app:/tmp");
    expect(denied).toContain("fs.write app:/tmp");
    const result = publish("app:/tmp");
    expect(result.verdict, JSON.stringify(result.findings)).toBe("pass");
    expect(readFileSync(scriptIn(site, "exact-pkg/media/*/audio.mjs"), "utf8")).not.toContain("AudioContext");
    writeFileSync(site + ".json", JSON.stringify(result));
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage({permissions: ["microphone"]});
      try {
        await page.addInitScript(() => {
          window.chunks = [];
          window.MediaRecorder = class extends MediaRecorder {
            start() {
              this.addEventListener("dataavailable", e => chunks.push(e.data));
              super.start(100);
            }
          };
        });
        await page.goto(origin);
        const click = name => page.getByRole("button", {name}).click({timeout: 5000});
        await click("Record");
        await page.waitForFunction(() => chunks.filter(chunk => chunk.size).length >= 2, null, {timeout: 5000});
        await click("Stop");
        await click("Recognize");
        await page.getByText("Retry", {exact: true}).waitFor({timeout: 5000});
        await click("Recognize");
        await page.waitForFunction(() => window.result, null, {timeout: 5000});
        const [reads, code] = await page.evaluate(() => window.result);
        const bytes = await page.evaluate(async () => [...new Uint8Array(await new Blob(chunks).arrayBuffer())]);
        expect(reads[0][0]).toMatch(/^app:\/tmp\//);
        expect(reads[0][1]).toEqual(bytes);
        expect(reads[1]).toEqual(reads[0]);
        expect(code).toBe("ENOENT");
      } finally {
        await page.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

for (const engine of ["chromium", "firefox", "webkit"]) test(`published sign-in passes each configured client ID to its browser SDK in ${engine}`, async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const browser = await suiteBrowser(engine);
  const app = mkdtempSync(join(tmpdir(), "exact-published-sign-in-"));
  const site = join(app, "site");
  const apple = "dev.example.notes", google = "notes.apps.googleusercontent.com";
  try {
    writeFileSync(join(app, "app.json"), JSON.stringify({
      app: {id: "dev.exact.notes", name: "Notes"},
      packages: ["@exact/sign-in", "@exact/device"],
      grants: ["signin.apple", "signin.google"],
      config: {"@exact/sign-in": {"apple.clientId": apple, "google.serverClientId": google}},
    }));
    writeFileSync(join(app, "app.contract"), `use signInWithApple, signInWithGoogle, SignInCredential from "@exact/sign-in"
use getInfo, DeviceInfo from "@exact/device"
component App:
  mutation info as shape DeviceInfo
  mutation apple as shape SignInCredential
  mutation google as shape SignInCredential
  action openApple:
    send apple = signInWithApple(nonce="apple-test-12345678")
  action openGoogle:
    send google = signInWithGoogle(nonce="google-test-12345678")
  action stop:
    google = none
  action read:
    send info = getInfo()
  view:
    column:
      button "Stop" press=stop
      button "Read" press=read
      text (match info { case some(_) => "read", case none => "" }) testId="info"
      button "Apple" press=openApple
      text (match apple { case some(x) => x.userId, case none => match failure(apple) { case some(e) => e.code, case none => "" } }) testId="Apple"
      button "Google" press=openGoogle
      text (match google { case some(x) => x.userId, case none => match failure(google) { case some(e) => e.code, case none => "" } }) testId="Google"
`);
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage();
      await page.addInitScript(() => {
        // Echo the ID from the SDK request in the subject the app displays.
        const token = (sub, nonce) => "e30." + btoa(JSON.stringify({sub, nonce})) + ".sig";
        window.AppleID = {auth: {
          signIn: ({clientId, nonce}) => ({authorization: {id_token: token(clientId, nonce)}}),
        }};
        let request;
        window.google = {accounts: {id: {
          initialize(options) { request = options; },
          prompt() { if (window.held) window.shown = true; else request.callback({credential: token(request.client_id, request.nonce)}); },
          cancel() { window.held = false; },
        }}};
      });
      await page.goto(origin);
      const replies = [];
      for (const provider of ["Apple", "Google"]) {
        await page.getByRole("button", {name: provider}).click();
        replies.push(await page.getByTestId(provider).filter({hasText: /\S/}).textContent());
      }
      expect(replies).toEqual([apple, google]);
      // A prompt that nobody answers holds no other package, and a cancelled one makes room.
      const hold = async () => {
        await page.evaluate(() => { window.held = true; window.shown = false; });
        await page.getByRole("button", {name: "Google"}).click();
        await page.waitForFunction(() => window.shown, null, {timeout: 5000});
      };
      await hold();
      await page.getByRole("button", {name: "Read"}).click();
      await page.getByTestId("info").filter({hasText: "read"}).waitFor({timeout: 5000});
      await page.getByRole("button", {name: "Stop"}).click();
      await page.waitForFunction(() => !window.held, null, {timeout: 5000});
      await page.getByTestId("Google").filter({hasNotText: /\S/}).waitFor({state: "attached", timeout: 5000});
      await hold();
      await page.getByRole("button", {name: "Google"}).click();
      await page.getByTestId("Google").filter({hasText: google}).waitFor({timeout: 5000});
      await page.close();
    });
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

test("published source links isolate the tab and answer when it closes", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-reader-"));
  const site = join(app, "site");
  const browser = await suiteBrowser();
  try {
    writeFileSync(join(app, "app.json"), JSON.stringify({
      app: {id: "dev.exact.reader", name: "Reader"}, packages: ["@exact/in-app-browser"],
    }));
    writeFileSync(join(app, "app.contract"), `use openBrowser, BrowserResult from "@exact/in-app-browser"
component App:
  mutation reader as shape BrowserResult
  derive done = match reader { case some(r) => r.dismissed, case none => false }
  action read(link: string):
    send reader = openBrowser(url=link)
  view:
    column:
      button "Invalid" press=read("file:///private")
      button "Source" press=read("https://example.org/article")
      text (done ? "Dismissed" : failed(reader) ? "Failed" : "Ready")
`);
    const result = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"]);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", result.stdout);
    expect(scriptIn(site, "exact-modules.*.mjs")).toBeUndefined();
    expect(readFileSync(join(site, "index.html"), "utf8")).not.toContain("$modReady");
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage();
      await page.context().route("https://example.org/article", route => route.fulfill({body: "Source"}));
      await page.goto(origin);
      // Simulate a browser that accepts popups only in the press handler.
      await page.getByRole("button", {name: "Source"}).evaluate(button => {
        const press = button.onclick;
        let active = false;
        button.onclick = event => {
          active = event.isTrusted && navigator.userActivation.isActive;
          try { return press.call(button, event); }
          finally { active = false; }
        };
        window.open = () => {
          window.openedFromPress = active;
          return null;
        };
      });
      await page.getByText("Source").click();
      await page.getByText("Failed").waitFor();
      expect(await page.evaluate(() => window.openedFromPress)).toBe(true);
      await page.reload();
      await page.getByText("Invalid").click();
      await page.getByText("Failed").waitFor();
      expect(page.context().pages()).toHaveLength(1);
      const popup = page.waitForEvent("popup");
      await page.getByText("Source").click();
      const tab = await popup;
      await tab.waitForURL("https://example.org/article");
      expect(await tab.evaluate(() => window.opener === null)).toBe(true);
      expect(await page.getByText("Dismissed").count()).toBe(0);
      await tab.close();
      await page.getByText("Dismissed").waitFor();
      // Browsers allow closing a detached tab that returned to the app's origin.
      await page.context().route("https://example.org/article", route =>
        route.fulfill({status: 302, headers: {location: origin}}));
      const next = page.waitForEvent("popup");
      await page.getByText("Source").click();
      const pending = await next;
      await pending.waitForURL(origin);
      const closed = pending.waitForEvent("close");
      await page.reload();
      await closed;
      await page.close();
    });
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

test("a routed page owns the inline reader even after the other adapters load", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = mkdtempSync(join(tmpdir(), "exact-reader-host-"));
  const site = join(app, "site");
  const browser = await suiteBrowser();
  try {
    writeFileSync(join(app, "app.json"), JSON.stringify({
      app: { id: "dev.exact.reader", name: "Reader" },
      packages: ["@exact/in-app-browser", "@exact/keyboard"],
    }));
    writeFileSync(join(app, "app.contract"), `use dismiss from "@exact/keyboard"
use openBrowser, BrowserResult from "@exact/in-app-browser"
routes nav:
  home "/" render=build
component App:
  mutation reader as shape BrowserResult
  action read:
    dismiss()
    send reader = openBrowser(url="https://example.org/")
  view:
    button "Source" press=read
`);
    const result = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"]);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    const page = await browser.newPage();
    // Count calls to destroy, including a second call after the tab has already closed.
    const html = readFileSync(join(site, "index.html"), "utf8")
      .replace("destroyed = true;", "window.destroyCount++;destroyed = true;")
      .replace("$modHost(r);", "$modHost(r);window.mounted=true;");
    await page.route("https://reader.test/**", route => {
      const path = new URL(route.request().url()).pathname;
      return path === "/" ? route.fulfill({body: html, contentType: "text/html"})
        : route.fulfill({path: join(site, path), contentType: "text/javascript"});
    });
    await page.goto("https://reader.test/");
    await page.waitForFunction(() => window.mounted);
    await page.evaluate(() => {
      window.openCount = 0;
      window.open = () => { window.openCount++; return null; };
    });
    await page.getByRole("button", {name: "Source"}).click();
    expect(await page.evaluate(() => {
      window.destroyCount = 0;
      dispatchEvent(new PageTransitionEvent("pagehide", {persisted: true}));
      const cached = window.destroyCount;
      dispatchEvent(new PageTransitionEvent("pagehide"));
      return [window.openCount, cached, window.destroyCount];
    })).toEqual([1, 0, 1]);
  } finally {
    await browser.close();
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

test("the published meter shows 28 bars from one microphone and resets on stop", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = join(ROOT, "modules/packages/media/tests/meter");
  const dir = mkdtempSync(join(tmpdir(), "exact-meter-"));
  const site = join(dir, "release");
  const browser = await suiteBrowser("chromium", ENGINES.chromium.launch);
  try {
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage({permissions: ["microphone"]});
      try {
        await page.addInitScript(() => {
          const devices = navigator.mediaDevices;
          const open = devices.getUserMedia.bind(devices);
          window.opens = 0;
          devices.getUserMedia = async options => {
            window.opens++;
            const stream = await open(options);
            window.track = stream.getAudioTracks()[0];
            return stream;
          };
        });
        await page.goto(origin);
        const record = page.getByRole("button", {name: "Record"});
        for (let take = 1; take <= 2; take++) {
          await record.click();
          if (take === 2) await page.waitForFunction(() =>
            document.querySelector('[data-testid="bars"]').children.length < 28);
          await page.waitForFunction(() => {
            const bars = document.querySelector('[data-testid="bars"]')?.children;
            return bars?.length === 28 && [...bars].some(bar => bar.getBoundingClientRect().height > 2);
          });
          expect(await page.evaluate(() => window.opens)).toBe(take);
          await page.getByRole("button", {name: "Stop"}).click();
          await page.getByText("Level 0", {exact: true}).waitFor();
        }

        // Subscribe before the host has a root, then retire just the observer.
        const scripts = ["exact-modules.*.mjs", "exact-pkg/media/*/audio.mjs"]
          .map(name => scriptIn(site, name).slice(site.length));
        const result = await page.evaluate(async ([runtime, audio]) => {
          const {modules} = await import(runtime);
          const host = modules({}, {media: () => import(audio)});
          const controller = new AbortController();
          try {
            const levels = host.call("media", "audioLevel", [], controller.signal, null, value => {
              if (value > 0) controller.abort();
            }).catch(error => error.message);
            await host.call("media", "startAudioRecording");
            const dropped = await host.call("media", "stopAudioRecording", [], AbortSignal.abort()).catch(error => error.message);
            const ended = await levels;
            const live = window.track.readyState;
            await host.call("media", "stopAudioRecording");
            return [dropped, ended, live, window.track.readyState];
          } finally {
            host.destroy();
          }
        }, scripts);
        expect(result).toEqual(["Cancelled", "module-cancelled", "live", "ended"]);
        const runtime = readFileSync(scriptIn(site, "exact-modules.*.mjs"), "utf8");
        for (const helper of ["function pinned", "function $href", "function mapFields", "unknown view command"])
          expect(runtime).not.toContain(helper);
      } finally {
        await page.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(dir, {recursive: true, force: true});
  }
}, 30000);

test("a published app asks its server again when the browser is back online", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = join(ROOT, "modules/packages/device/tests/reconnect");
  const dir = mkdtempSync(join(tmpdir(), "exact-reconnect-"));
  const site = join(dir, "release");
  const browser = await suiteBrowser("chromium", ENGINES.chromium.launch);
  try {
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"], {cwd: ROOT});
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage();
      try {
        let saved = false;
        await page.route("https://notes.example/**", route => saved
          ? route.fulfill({json: {saved}, headers: {"access-control-allow-origin": "*"}})
          : route.abort());
        await page.goto(origin);
        const shows = (id, text) => page.waitForFunction(([id, text]) =>
          document.querySelector(`[data-testid="${id}"]`)?.textContent === text, [id, text]);
        await shows("revision", "1");
        await shows("edit", "Not confirmed");
        await page.context().setOffline(true);
        await shows("connection", "none");
        saved = true;
        await page.context().setOffline(false);
        await shows("revision", "3");
        await shows("edit", "Saved");
      } finally {
        await page.close();
      }
    });
  } finally {
    await browser.close();
    rmSync(dir, {recursive: true, force: true});
  }
}, 30000);

test("web push clicks open only destinations under the publication root", async () => {
  const root = "https://example.org/app/";
  const opened = [], events = [];
  let shown;
  const self = {
    location: new URL("exact-pkg/notifications/push-worker.js", root),
    registration: {async showNotification(title, options) { shown = {title, ...options, close() {}}; }},
    clients: {matchAll: async () => [], openWindow: async url => opened.push(url)},
    addEventListener(name, fn) { this[name] = fn; },
  };
  const source = readFileSync(join(ROOT, "modules/packages/notifications/web/push-worker.js"), "utf8");
  class Channel {
    postMessage({kind, navigate}) { events.push([kind, navigate]); }
    close() {}
  }
  runInNewContext(source, {self, URL, BroadcastChannel: Channel});
  let done;
  const waitUntil = job => { done = job; };
  for (const navigate of [undefined, "", "https://other.example/", "../outside", "notes/3"]) {
    self.push({data: {json: () => ({notification: {title: "Review", navigate}})}, waitUntil});
    await done;
    self.notificationclick({notification: shown, waitUntil});
    await done;
    const target = navigate === "notes/3" ? root + navigate : "";
    expect(events.splice(0)).toEqual([["push", target], ["notificationclick", target]]);
  }
  expect(opened).toEqual([root, root, root, root, root + "notes/3"]);
  shown.data.navigate = "../outside";
  self.notificationclick({notification: shown, waitUntil});
  await done;
  expect(opened.at(-1)).toBe(root);
});

test("web push policy allows the published worker on a live Markdown page", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const alerts = join(ROOT, "modules/packages/notifications/tests/alerts");
  const app = mkdtempSync(join(tmpdir(), "exact-alerts-reader-"));
  const site = join(app, "site");
  try {
    const manifest = JSON.parse(readFileSync(join(alerts, "app.json")));
    const source = readFileSync(join(alerts, "app.contract"), "utf8");
    writeFileSync(join(app, "app.json"), JSON.stringify({...manifest, web_live_markdown: true}));
    writeFileSync(join(app, "app.contract"), source + '      text alert.body markup="markdown"\n');
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"]);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    const {found} = await staticPublication(site)("/");
    expect(found.policy).toContain("; worker-src 'self';");
    const record = JSON.parse(build.stdout);
    record.result.reader_policies["index.html"] = found.policy.replace("worker-src 'self'", "worker-src 'none'");
    writeFileSync(site + ".json", JSON.stringify(record));
    expect(() => staticPublication(site)).toThrow("Invalid recorded policy");
  } finally {
    rmSync(app, {recursive: true, force: true});
  }
}, 60_000);

test("the web refuses a badge count that other hosts refuse", async () => {
  const {implementation} = await import("../../packages/notifications/web/badge.mjs");
  for (const count of [1.5, -1, 2 ** 31, undefined]) {
    await expect(implementation().setAppBadge({count})).rejects.toThrow("invalidArgument");
  }
});

test("the icon of an installed web app shows and clears its number", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = join(ROOT, "modules/packages/notifications/tests/badge");
  const dir = mkdtempSync(join(tmpdir(), "exact-badge-"));
  const site = join(dir, "site");
  const browser = await suiteBrowser();
  try {
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"]);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    await withStaticHandler(site, async origin => {
      const open = async setup => {
        const page = await browser.newPage();
        await page.addInitScript(() => {
          window.badges = [];
          for (const name of ["setAppBadge", "clearAppBadge"]) {
            const own = Navigator.prototype[name];
            Navigator.prototype[name] = function (...args) {
              window.badges.push([name, ...args]);
              return own.apply(this, args);
            };
          }
        });
        if (setup) await page.addInitScript(setup);
        await page.goto(origin);
        return page;
      };
      const page = await open();
      await page.getByText("Three", {exact: true}).click();
      await page.getByText("Clear", {exact: true}).click();
      await page.getByText("Twelve", {exact: true}).click();
      await page.getByText("Shown 12").waitFor();
      expect(await page.evaluate(() => window.badges)).toEqual([["setAppBadge", 3], ["clearAppBadge"], ["setAppBadge", 12]]);
      const refused = await open(() => {
        Navigator.prototype.setAppBadge = async () => { throw new DOMException("Off", "NotAllowedError"); };
      });
      await refused.getByText("Twelve", {exact: true}).click();
      await refused.getByText("PermissionDenied").waitFor();
      const missing = await open(() => { delete Navigator.prototype.setAppBadge; });
      const logged = [];
      missing.on("console", message => logged.push(message.text()));
      await missing.getByText("Three", {exact: true}).click();
      await missing.getByText("Twelve", {exact: true}).click();
      await missing.getByText("Unavailable").waitFor();
      expect(logged).toEqual([]);
    });
  } finally {
    await browser.close();
    rmSync(dir, {recursive: true, force: true});
  }
}, 60_000);

test("published web push registers on demand and forwards receipt and click", async () => {
  const exact = tool(ROOT, "exact", ["-p", "exact-cli", "--bin", "exact"]);
  const app = join(ROOT, "modules/packages/notifications/tests/alerts");
  const dir = mkdtempSync(join(tmpdir(), "exact-alerts-"));
  const site = join(dir, "site");
  const browser = await suiteBrowser();
  try {
    const build = Bun.spawnSync([exact, "--static-web", "build", app, "--out", site, "--json"]);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    writeFileSync(site + ".json", build.stdout);
    await withStaticHandler(site, async origin => {
      const page = await browser.newPage({permissions: ["notifications"]});
      const cdp = await page.context().newCDPSession(page);
      const registered = new Promise(resolve => cdp.on("ServiceWorker.workerRegistrationUpdated", event => {
        if (event.registrations.length) resolve(event.registrations[0].registrationId);
      }));
      await cdp.send("ServiceWorker.enable");
      await page.addInitScript(() => {
        // Some engines expose ReadableStream without its async iterator.
        delete ReadableStream.prototype[Symbol.asyncIterator];
        Object.defineProperty(Notification, "permission", {get: () => window.permission ?? "default"});
        Notification.requestPermission = async () => {
          window.prompted = navigator.userActivation.isActive;
          return "denied";
        };
        const sub = {
          endpoint: "https://push.example/alerts", keys: {auth: "auth", p256dh: "key"},
          async unsubscribe() { window.calls.push("off"); return true; },
        };
        window.calls = [];
        PushManager.prototype.subscribe = async function (options) {
          window.calls.push("on");
          window.subscriptionOptions = options;
          return sub;
        };
        PushManager.prototype.getSubscription = async () => sub;
      });
      await page.goto(origin);
      const enable = page.getByText("Enable alerts");
      await enable.click();
      await page.getByText("Failed").waitFor();
      expect(await page.evaluate(async () =>
        [window.prompted, (await navigator.serviceWorker.getRegistrations()).length])).toEqual([true, 0]);
      await page.evaluate(() => { window.permission = "granted"; });
      const activated = page.context().waitForEvent("serviceworker");
      await enable.click();
      const worker = await activated;
      await page.getByText("Token received").waitFor();
      const key = JSON.parse(readFileSync(join(app, "app.json"))).config["@exact/notifications"]["web.vapidPublicKey"];
      expect(await page.evaluate(() => window.subscriptionOptions)).toEqual({userVisibleOnly: true, applicationServerKey: key});

      await worker.evaluate(() => {
        // The headless shell denies system notifications even with the grant.
        if (Notification.permission !== "granted") {
          self.registration.showNotification = async (title, options) => { self.shown = {title, ...options}; };
        }
      });
      const notification = {title: "Review", body: "Chapter 3", tag: "note", data: {id: 3}, navigate: origin};
      await cdp.send("ServiceWorker.deliverPushMessage", {
        origin: new URL(origin).origin, registrationId: await registered,
        data: JSON.stringify({web_push: 8030, notification}),
      });
      await page.getByText("push Review", {exact: true}).waitFor();
      const shown = await worker.evaluate(async () => {
        const note = self.shown ?? (await self.registration.getNotifications())[0];
        // A synthetic click has no user activation to focus a window.
        WindowClient.prototype.focus = async function () { self.focused = this.url; };
        let done;
        const click = Object.assign(new Event("notificationclick"), {
          notification: self.shown ? {...note, close() {}} : note,
          waitUntil(job) { done = job; },
        });
        self.dispatchEvent(click);
        await done;
        return {title: note.title, body: note.body, tag: note.tag, data: note.data.data, navigate: self.focused};
      });
      expect(shown).toEqual(notification);
      await page.getByText("notificationclick Review", {exact: true}).waitFor();
      const runtime = readFileSync(scriptIn(site, "exact-modules.*.mjs"), "utf8");
      expect(runtime).not.toContain('"types":{"PushEvent"');
      await page.getByText("Stop alerts").click();
      await page.waitForFunction(() => window.calls.join() === "on,off");
      // Push stays off when the person turns it off while the browser still asks.
      await page.evaluate(() => {
        window.permission = "default";
        window.calls = [];
        Notification.requestPermission = () => new Promise(resolve => { window.answer = resolve; });
      });
      await enable.click();
      await page.waitForFunction(() => window.answer);
      await page.getByText("Stop alerts").click();
      await page.evaluate(async () => {
        // A call that did not wait for its turn would be done after its own look at the workers.
        await navigator.serviceWorker.getRegistrations();
        window.permission = "granted";
        window.answer("granted");
      });
      await page.waitForFunction(() => window.calls.length === 2);
      expect(await page.evaluate(() => window.calls)).toEqual(["on", "off"]);
      const push = scriptIn(site, "exact-pkg/notifications/*/push.mjs").slice(site.length);
      expect(await page.evaluate(async ([key, push]) => {
        const {implementation} = await import(push);
        const adapter = implementation({config: {"web.vapidPublicKey": key}});
        const token = JSON.parse((await adapter.subscribePush()).token);
        // One call is cancelled while the browser asks, the other while it waits for its turn.
        window.permission = "default";
        window.calls = [];
        Object.defineProperty(navigator, "userActivation", {value: {isActive: true}});
        let prompts = 0;
        const calls = new AbortController(), asked = new Promise(started => {
          Notification.requestPermission = () => prompts++ ? "default" : new Promise(started);
        });
        const cancelled = [0, 1].map(() => adapter.subscribePush({}, calls.signal).catch(error => error.code));
        const answer = await asked;
        calls.abort();
        // The person dismisses the question. Nothing may ask it again.
        answer("default");
        const ended = [...await Promise.all(cancelled), prompts, window.calls.length];
        window.permission = "denied";
        const refused = await adapter.subscribePush().catch(error => error.code);
        window.permission = "granted";
        const workers = navigator.serviceWorker;
        const [own] = await workers.getRegistrations();
        workers.getRegistrations = async () => [
          {scope: own.scope, installing: {scriptURL: new URL("other.js", own.scope).href}},
        ];
        const occupied = await adapter.subscribePush().catch(error => error.code);
        delete workers.getRegistrations;
        window.PushManager = undefined;
        const unavailable = await adapter.subscribePush().catch(error => error.code);
        const read = adapter.pushEvents({signal: new AbortController().signal}).next();
        adapter.destroy();
        const sender = new BroadcastChannel(own.active.scriptURL);
        sender.postMessage("after destroy");
        sender.close();
        return {token, ended, refused, occupied, unavailable, done: (await read).done};
      }, [key, push])).toEqual({
        token: {endpoint: "https://push.example/alerts", keys: {auth: "auth", p256dh: "key"}},
        ended: ["Cancelled", "Cancelled", 1, 0],
        refused: "PermissionDenied", occupied: "Unavailable", unavailable: "Unavailable", done: true,
      });
      await page.close();
    });
  } finally {
    await browser.close();
    rmSync(dir, {recursive: true, force: true});
  }
}, 30000);

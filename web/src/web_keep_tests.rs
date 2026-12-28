use crate::tests::options;
use std::path::Path;
use std::process::Command;

#[test]
fn web_keep_and_serve_immutable_assets_verified_in_bun_1240_006() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).parent().unwrap();
    let temp = tempfile::tempdir().unwrap();

    // Notes exercises hydration during adoption. The split publication test covers Shop.
    let notes_out = temp.path().join("notes");
    let notes_res = crate::build_unmeasured(&options(&root.join("apps/notes"), &notes_out));
    assert_eq!(notes_res.exit_code, 0, "{:?}", notes_res.findings);

    // Embedding Notes must omit the kept runtime.
    let embed_out = temp.path().join("notes-embed");
    let embed_res = crate::build_embed(
        &options(&root.join("apps/notes"), &embed_out),
        &crate::EmbedBuild {
            history: crate::route_embed::HistoryMode::Memory,
            custom_element: None,
        },
    );
    assert_eq!(embed_res.exit_code, 0, "{:?}", embed_res.findings);
    let embed_js = std::fs::read_to_string(embed_out.join("index.js")).unwrap();
    assert!(
        !embed_js.contains("keptPersist") && !embed_js.contains("exact:kept:v1:"),
        "--embed build must emit 0 B of localStorage kept JS"
    );

    // The Bun check covers
    //    - web/serve/serve.mjs webCacheControl SHA-256 verification (matching hash -> immutable,
    //      tampered bytes W1 seed -> no-cache, base64url digest fast path, .avif/.gif MIME types)
    //    - Web keep runtime: 128-bit non-truncating hash (>1 KiB GraphQL queries with identical prefix),
    //      no-store & Vary: * refusal + stale scrubbing, 256 KiB entry / 512 KiB total quota pruning
    //      + stale plan prefix eviction, corrupt JSON fail-closed via row.decode, and full cold->warm
    //      coldPatch hydration check.
    let serve_mjs = root.join("web/serve/serve.mjs");
    let comp_mjs = root.join("web/serve/compression.mjs");
    let (plan_notes, _) =
        contract::compile_path_mapped(&root.join("apps/notes/app.contract")).unwrap();
    let notes_plan = crate::plan::Plan::new(&plan_notes);
    let kept_js = super::runtime(&notes_plan, &[0], true);
    let script_path = temp.path().join("check_1240_006.mjs");
    let script = format!(
        r#"
import {{ createHash }} from 'node:crypto';
import {{ webCacheControl, webContentType }} from {serve};
import {{ bodyDigest }} from {comp};

// Part A: serve.mjs immutable asset verification & MIME types.
if (webContentType('/assets/photo.avif') !== 'image/avif') throw Error('missing .avif MIME');
if (webContentType('/assets/anim.gif') !== 'image/gif') throw Error('missing .gif MIME');

const body = Buffer.from('<svg><rect/></svg>');
const hex12 = createHash('sha256').update(body).digest('hex').slice(0, 12);
const b64url = bodyDigest(body);
const route = `/assets/hero.${{hex12}}.svg`;
const imm = 'public, max-age=31536000, immutable';
if (webCacheControl({{ route, body, immutable: false }}, body, b64url) !== imm) {{
  throw Error('valid hashed asset with base64url digest did not get immutable');
}}
if (webCacheControl({{ route, body, immutable: false }}, body) !== imm) {{
  throw Error('valid hashed asset with 2-arg call did not get immutable');
}}
// W1 tamper seed: altered bytes under same hashed filename must fail closed to no-cache.
const tampered = Buffer.from('<svg><circle/></svg>');
const tamperedDigest = bodyDigest(tampered);
if (webCacheControl({{ route, body: tampered, immutable: false }}, tampered, tamperedDigest) !== 'no-cache') {{
  throw Error('tampered hashed asset escaped to immutable');
}}
if (webCacheControl({{ route: '/assets/unhashed.svg', body, immutable: false }}, body, b64url) !== 'no-cache') {{
  throw Error('unhashed asset escaped to immutable');
}}

// Part B: Web keep runtime semantics.
const store = new Map();
globalThis.localStorage = {{
  get length() {{ return store.size; }},
  key(i) {{ return Array.from(store.keys())[i] ?? null; }},
  getItem(k) {{ return store.has(k) ? store.get(k) : null; }},
  setItem(k, v) {{ store.set(k, String(v)); }},
  removeItem(k) {{ store.delete(k); }},
}};

{kept_js}
const stored = keptPersist;
keptPersist = (i, req, reply) => {{ keptHeard(i, req, reply); stored(i, req, reply); }};

// B1: Non-truncating 128-bit hash on >1 KiB GraphQL bodies with identical prefixes.
const bigPrefix = 'query CollectionProducts($handle:String!){{collection(handle:$handle){{' + 'a '.repeat(600) + '}}}}';
const req1 = {{ method: 'POST', url: 'https://shop.example/graphql', headers: [['Content-Type', 'application/json']], body: JSON.stringify({{ query: bigPrefix, variables: {{ handle: 'mens' }} }}) }};
const req2 = {{ method: 'POST', url: 'https://shop.example/graphql', headers: [['content-type', 'application/json']], body: JSON.stringify({{ query: bigPrefix, variables: {{ handle: 'womens' }} }}) }};
const req1DiffCase = {{ method: 'POST', url: 'https://shop.example/graphql', headers: [['content-type', 'application/json']], body: req1.body }};
if (keptKey(0, req1) === keptKey(0, req2)) throw Error('128-bit hash collided on >1 KiB GraphQL trailing variables');
if (keptKey(0, req1) !== keptKey(0, req1DiffCase)) throw Error('header casing broke canonical key');

// B2: Cold persist -> repeat hydrate -> decode fail-closed on corrupt JSON.
keptPersist(1, req1, {{ body: '{{}}' }});
if (keptHasAny()) throw Error('saved a reply for an excluded resource');
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'Mens' }}), cc: 'max-age=60', vary: 'Accept-Encoding' }});
if (!keptHasAny()) throw Error('keptHasAny false after persist');
const row = {{ value: null, decode: (v) => {{ if (typeof v?.title !== 'string') throw Error('bad'); return [v.title]; }} }};
keptHydrate(0, row, req1);
if (JSON.stringify(row.value) !== '["Mens"]') throw Error('hydrate failed: ' + JSON.stringify(row.value));

// Corrupt stored payload fails closed without throwing.
store.set(keptKey(0, req1), JSON.stringify({{ t: Date.now(), b: '{{"wrong":123}}' }}));
const rowBad = {{ value: ['fallback'], decode: (v) => {{ if (typeof v?.title !== 'string') throw Error('bad'); return [v.title]; }} }};
keptHydrate(0, rowBad, req1);
if (JSON.stringify(rowBad.value) !== '["fallback"]') throw Error('corrupt payload mutated row.value');

// B3: no-store and Vary: * scrub pre-existing entry and refuse storage.
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'A' }}), cc: '', vary: '' }});
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'Secret' }}), cc: 'private, No-Store', vary: '' }});
if (store.has(keptKey(0, req1))) throw Error('no-store failed to scrub stale entry');
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'A' }}), cc: '', vary: '' }});
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'Star' }}), cc: 'max-age=60', vary: 'Accept, *' }});
if (store.has(keptKey(0, req1))) throw Error('Vary: * failed to scrub stale entry');

// A refusal removes every entry and shows the first value again.
keptPersist(0, req1, {{ status: 200, body: JSON.stringify({{ title: 'Mens' }}), cc: '', vary: '' }});
keptPersist(0, req2, {{ status: 200, body: JSON.stringify({{ title: 'Womens' }}), cc: '', vary: '' }});
const refused = {{ value: ['first'], answered: 'mens', decode: v => [v.title] }};
keptHydrate(0, refused, req1);
keptHeard(0, req1, {{ status: 401 }});
keptRefuse(0, refused);
if (refused.value[0] !== 'first' || refused.answered !== null) throw Error('a refused answer still shows');
if (store.has(keptKey(0, req1)) || store.has(keptKey(0, req2))) throw Error('a refusal must remove every entry');
const excluded = {{ value: ['other'] }};
keptHydrate(1, excluded, req1);
keptRefuse(1, excluded);
if (excluded.value[0] !== 'other') throw Error('a refusal changed an excluded resource');

// B4: Stale plan digest eviction & 512 KiB total quota cap + 256 KiB single-entry cap.
store.set('exact:kept:v1:000000000000:0:deadbeef', JSON.stringify({{ t: 1, b: '{{}}' }}));
keptPersist(0, req1, {{ status: 200, body: 'x'.repeat(262145), cc: '', vary: '' }});
if (store.has(keptKey(0, req1))) throw Error('>256 KiB entry was stored');
keptPersist(0, req1, {{ status: 200, body: '{{}}', cc: '', vary: '' }});
keptPersist(0, req1, {{ status: 200, body: 'x'.repeat(262145), cc: '', vary: '' }});
if (store.has(keptKey(0, req1))) throw Error('an answer that was replaced stayed');
for (let i = 0; i < 6; i++) {{
  const r = {{ method: 'GET', url: 'https://api.example/' + i, headers: [], body: '' }};
  keptPersist(0, r, {{ status: 200, body: JSON.stringify({{ d: 'a'.repeat(150000), i }}), cc: '', vary: '' }});
}}
if (store.has('exact:kept:v1:000000000000:0:deadbeef')) throw Error('stale plan digest was not pruned');
let totalChars = 0;
for (const [k, v] of store.entries()) if (k.startsWith('exact:kept:v1:')) totalChars += v.length;
if (totalChars > 524288) throw Error('total kept storage exceeded 512 KiB: ' + totalChars);

console.log('OK_1240_006');
"#,
        serve = serde_json::to_string(serve_mjs.to_str().unwrap()).unwrap(),
        comp = serde_json::to_string(comp_mjs.to_str().unwrap()).unwrap(),
        kept_js = kept_js,
    );
    std::fs::write(&script_path, script).unwrap();
    let output = Command::new("bun")
        .arg(&script_path)
        .output()
        .expect("invoke bun for 1240.006 check");
    assert!(
        output.status.success() && String::from_utf8_lossy(&output.stdout).contains("OK_1240_006"),
        "1240.006 bun verification failed:\nstdout={}\nstderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );
}

/// The key covers each header as it is sent, so a token from a parameter can be in one. A
/// kept secret never is.
#[test]
fn a_request_with_a_token_parameter_finds_only_its_own_answer() {
    let source = r#"routes nav:
  home "/"
type Job = { title: string }
api jobs:
  url "https://api.example"
  body json
  header "Authorization" "Bearer {token}"
  source list(token: string) -> Job:
    post "/jobs"
    readonly
component App:
  state token = "" persist
  resource job = jobs.list(token) when token != "" keep
  view:
    text job.title
"#;
    let compiled = contract::compile(source).unwrap();
    let mut plan = crate::plan::Plan::new(&compiled);
    plan.facts.route_options.fresh = Some(String::new());
    let census = crate::census::Census::default();
    assert_eq!(super::eligible_indices(&plan, &census), [0]);
    let key = super::runtime(&plan, &[0], false);
    let script = format!(
        "let g = '9', routeFenceNext = null;
const routeAfRead = () => ({{ g }});
{key}
const asked = token => ({{ method: 'POST', url: '/jobs', headers: [['Authorization', 'Bearer ' + token]], body: '{{}}' }});
const store = new Map();
let full = false;
globalThis.localStorage = {{ get length() {{ return store.size; }}, key: i => [...store.keys()][i] ?? null,
  getItem: k => store.get(k) ?? null, removeItem: k => store.delete(k),
  setItem: (k, v) => {{ if (full) throw Error('full'); store.set(k, v); }} }};
const ask = token => {{ const req = asked(token); keptNote(req); return req; }};
const reply = (req, body) => keptPersist(0, req, {{ status: 200, body: JSON.stringify(body) }});
const shows = (want, token, why) => {{
  const row = {{ value: 'none', decode: v => v }};
  keptHydrate(0, row, asked(token));
  if (row.value !== want) throw Error(why + ': ' + row.value);
}};
const before = ask('ann');
reply(ask('ann'), 'Oak');
shows('Oak', 'ann', 'an answer was not stored');
shows('none', 'bo', 'another person sees it');
full = true;
reply(ask('ann'), 'Pine');
shows('Oak', 'ann', 'the entry went although the new one does not fit');
keptHeard(0, ask('bo'), {{ status: 401 }});
full = false;
shows('none', 'ann', 'an answer stayed after a refusal');
// A `reset` in any window. As text, 10 comes before 9.
g = '10';
reply(before, 'Oak');
shows('none', 'ann', 'an answer from before the reset was stored');
// The number that the turn of a `reset` is about to publish.
routeFenceNext = '11';
const after = ask('bo');
g = '11';
reply(after, 'Fir');
shows('Fir', 'bo', 'an answer from after the reset was not stored');
// The headers that let a server hold an ask are no part of the request.
const plain = ask('bo');
reply({{ ...plain, plain, headers: [['Prefer', 'wait=7']] }}, 'Ash');
shows('Ash', 'bo', 'a held answer is not found');
const same = (req, status) => keptHeard(0, req, {{ status, cc: 'no-store', vary: '' }});
same(plain, 412);
shows('Ash', 'bo', 'an error deleted the answer');
for (const status of [304, 412]) {{
  reply(ask('bo'), 'Ash');
  same({{ ...plain, plain }}, status);
  shows('none', 'bo', 'an answer stayed after `no-store` with ' + status);
}}"
    );
    let output = Command::new("bun").args(["-e", &script]).output().unwrap();
    let error = String::from_utf8_lossy(&output.stderr);
    assert!(output.status.success(), "{error}");
}

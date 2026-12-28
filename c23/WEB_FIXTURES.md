# Standalone Web fixtures

Rust accepted **223 of 254** files. C23 emitted headers for **223 of those 223** and refused **0**.

Each [Web test source](../web/tests) runs as `app.contract` with the same minimal `app.json` in a fresh directory. This excludes sibling imports, assets and custom providers. Some files are fragments or deliberate refusal cases. C23 `--check web` agreed with `exact check web` on all inputs. The table compares those decisions with C23 header generation. It does not measure working apps, Wasm builds or UI matches. See [runtime and visual checks](COVERAGE.md).

| Rust check | C23 header | Files |
| --- | --- | ---: |
| Pass | Yes | 223 |
| Pass | No | 0 |
| Fail | Yes | 0 |
| Fail | No | 31 |

Reproduce from the repository root with `make -s -C c23 survey-web RUST_EXACT=/absolute/path/to/exact`. The tables show the first diagnostic from each compiler that refused the file.

## Refused by both (31)

| Source | Rust error code | C23 diagnostic |
| --- | --- | --- |
| [auth-cookie/app.contract](../web/tests/auth-cookie/app.contract) | <code>check.finding</code> | <code>app.contract:37: expected one account-partitioned collection</code> |
| [auth-cookie/routed.contract](../web/tests/auth-cookie/routed.contract) | <code>check.finding</code> | <code>app.contract:23: serving streams require an uncredentialed GET</code> |
| [caltrain-home/app.contract](../web/tests/caltrain-home/app.contract) | <code>web.static-required</code> | <code>app.contract:53: unsupported data provider 'defaultLocation'</code> |
| [caltrain-home/drawing-regressions.contract](../web/tests/caltrain-home/drawing-regressions.contract) | <code>web.static-required</code> | <code>app.contract:63: unsupported tag 'canvas'</code> |
| [caltrain-home/drawing.contract](../web/tests/caltrain-home/drawing.contract) | <code>web.static-required</code> | <code>app.contract:51: unsupported tag 'canvas'</code> |
| [commit-windows/drawing/app.contract](../web/tests/commit-windows/drawing/app.contract) | <code>web.static-required</code> | <code>app.contract:24: unsupported tag 'canvas'</code> |
| [commit-windows/drawing/pixels.contract](../web/tests/commit-windows/drawing/pixels.contract) | <code>web.static-required</code> | <code>app.contract:19: unsupported tag 'canvas'</code> |
| [fixtures/active/active.contract](../web/tests/fixtures/active/active.contract) | <code>web.static-required</code> | <code>app.contract:3: [web.static-required] browser Command focus needs one element id</code> |
| [fixtures/active/app.contract](../web/tests/fixtures/active/app.contract) | <code>check.finding</code> | <code>active.contract:0: could not open local Contract</code> |
| [fixtures/baked-arrangement.contract](../web/tests/fixtures/baked-arrangement.contract) | <code>check.finding</code> | <code>arrangement-view.contract:0: could not open local Contract</code> |
| [fixtures/baked-guards.contract](../web/tests/fixtures/baked-guards.contract) | <code>check.finding</code> | <code>app.contract:11: unsupported data provider 'arrangementSupport'</code> |
| [fixtures/covered-gates.contract](../web/tests/fixtures/covered-gates.contract) | <code>web.static-required</code> | <code>app.contract:17: web.static-required: Routed state needs visit-owned history and retirement lowering</code> |
| [fixtures/dialog-conditional-copy.contract](../web/tests/fixtures/dialog-conditional-copy.contract) | <code>web.static-required</code> | <code>app.contract:18: error[web.static-required] browser Command showModal target "shared-confirmation" is shared by more than one dialog copy. Give each copy a distinct id.</code> |
| [fixtures/live-reads/app.contract](../web/tests/fixtures/live-reads/app.contract) | <code>check.finding</code> | <code>app.contract:1: unknown module near "local/meter"</code> |
| [fixtures/live-reads/modules/meter/module.contract](../web/tests/fixtures/live-reads/modules/meter/module.contract) | <code>check.finding</code> | <code>app.contract:1: expected 'component' near module:</code> |
| [fixtures/live-replies/app.contract](../web/tests/fixtures/live-replies/app.contract) | <code>web.static-required</code> | <code>app.contract:10: expected event_streams for a serving source</code> |
| [fixtures/local-read/app.contract](../web/tests/fixtures/local-read/app.contract) | <code>check.finding</code> | <code>app.contract:1: unknown module near "local/cards"</code> |
| [fixtures/local-read/modules/cards/module.contract](../web/tests/fixtures/local-read/modules/cards/module.contract) | <code>check.finding</code> | <code>app.contract:1: expected 'component' near module:</code> |
| [fixtures/media-events.contract](../web/tests/fixtures/media-events.contract) | <code>check.finding</code> | <code>app.contract:21: unknown name 'src'</code> |
| [fixtures/mode-viewport/app.contract](../web/tests/fixtures/mode-viewport/app.contract) | <code>check.finding</code> | <code>app.contract:12: forma-mode: unknown design axis 'density'</code> |
| [fixtures/mounted-taps.contract](../web/tests/fixtures/mounted-taps.contract) | <code>web.input-invalid</code> | <code>app.contract:24: unknown shape 'TapEvent'</code> |
| [fixtures/repeated-write-snapshot.contract](../web/tests/fixtures/repeated-write-snapshot.contract) | <code>analyze-read-after-assign</code> | <code>app.contract:5: analyze-read-after-assign: 'n' was assigned at line 4, save its value in a let binding</code> |
| [fixtures/video-part/app.contract](../web/tests/fixtures/video-part/app.contract) | <code>web.input-invalid</code> | <code>app.contract:2: cannot read image 'assets/numbers.mp4'</code> |
| [fixtures/viewport/paint-navigate.contract](../web/tests/fixtures/viewport/paint-navigate.contract) | <code>check.finding</code> | <code>app.contract:8: expected a state assignment, got 'nav'</code> |
| [fixtures/viewport/routed-source.contract](../web/tests/fixtures/viewport/routed-source.contract) | <code>web.static-required</code> | <code>app.contract:7: unsupported data provider 'label'</code> |
| [fixtures/viewport/unprovided.contract](../web/tests/fixtures/viewport/unprovided.contract) | <code>check.finding</code> | <code>app.contract:30: expected 'component' near</code> |
| [fixtures/viewport/world.contract](../web/tests/fixtures/viewport/world.contract) | <code>web.static-required</code> | <code>app.contract:11: unknown or duplicate surface</code> |
| [fn-colors.contract](../web/tests/fn-colors.contract) | <code>check.finding</code> | <code>app.contract:59: expected 'component' near</code> |
| [route-loading/icon-routes/app.contract](../web/tests/route-loading/icon-routes/app.contract) | <code>check.finding</code> | <code>app.contract:20: undeclared design icon 'icon.plus'</code> |
| [route-requests/ownership.contract](../web/tests/route-requests/ownership.contract) | <code>check.finding</code> | <code>app.contract:16: unknown function 'top'</code> |
| [routes/visit-resource.contract](../web/tests/routes/visit-resource.contract) | <code>web.credential-in-address</code> | <code>app.contract:20: web.credential-in-address: keep password, code and payment fields out of URLs</code> |

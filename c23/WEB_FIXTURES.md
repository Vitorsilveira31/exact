# Standalone Web fixtures

Rust accepted **223 of 254** files. C23 emitted headers for **169 of those 223** and refused **54**.

Each [Web test source](../web/tests) runs as `app.contract` with the same minimal `app.json` in a fresh directory. This excludes sibling imports, assets and custom providers. Some files are fragments or deliberate refusal cases. These counts compare `exact check web` with C23 header generation. They do not measure working apps, Wasm builds or UI matches. See [runtime and visual checks](COVERAGE.md).

| Rust check | C23 header | Files |
| --- | --- | ---: |
| Pass | Yes | 169 |
| Pass | No | 54 |
| Fail | Yes | 5 |
| Fail | No | 26 |

Reproduce from the repository root with `make -s -C c23 survey-web RUST_EXACT=/absolute/path/to/exact`. The tables show the first diagnostic from each compiler that refused the file.

## Accepted by Rust only (54)

| Source | C23 diagnostic |
| --- | --- |
| [commit-windows/leaving-split/app.contract](../web/tests/commit-windows/leaving-split/app.contract) | <code>app.contract:22: string too long</code> |
| [descriptions.contract](../web/tests/descriptions.contract) | <code>app.contract:30: expected a nonnegative integer</code> |
| [fixtures/atom-press.contract](../web/tests/fixtures/atom-press.contract) | <code>app.contract:1: expected 'component' near atom person link="ref:"</code> |
| [fixtures/button-captions.contract](../web/tests/fixtures/button-captions.contract) | <code>app.contract:54: expected a scalar style value</code> |
| [fixtures/covered-members.contract](../web/tests/fixtures/covered-members.contract) | <code>app.contract:6: expected a scalar or record result</code> |
| [fixtures/covered-routed.contract](../web/tests/fixtures/covered-routed.contract) | <code>app.contract:7: expected a scalar or record result</code> |
| [fixtures/covered-shared.contract](../web/tests/fixtures/covered-shared.contract) | <code>app.contract:7: expected a scalar or record result</code> |
| [fixtures/dialog-closure.contract](../web/tests/fixtures/dialog-closure.contract) | <code>app.contract:24: expected ')' near "first")</code> |
| [fixtures/geometry.contract](../web/tests/fixtures/geometry.contract) | <code>app.contract:26: unsupported attribute 'resize'</code> |
| [fixtures/gestures-extra.contract](../web/tests/fixtures/gestures-extra.contract) | <code>app.contract:26: unsupported attribute 'transformDragFor'</code> |
| [fixtures/legend-gestures.contract](../web/tests/fixtures/legend-gestures.contract) | <code>app.contract:28: unsupported attribute 'transformDragFor'</code> |
| [fixtures/list-window/query.contract](../web/tests/fixtures/list-window/query.contract) | <code>app.contract:5: a route must start with /</code> |
| [fixtures/reply-visits.contract](../web/tests/fixtures/reply-visits.contract) | <code>app.contract:16: only HTTPS or loopback sources supported</code> |
| [fixtures/selection-popover.contract](../web/tests/fixtures/selection-popover.contract) | <code>app.contract:5: unknown shape 'CompositionEvent'</code> |
| [fixtures/shortcuts/app.contract](../web/tests/fixtures/shortcuts/app.contract) | <code>app.contract:18: expected ')' near "modal")</code> |
| [fixtures/snap-change.contract](../web/tests/fixtures/snap-change.contract) | <code>app.contract:3: unknown shape 'SnapEvent'</code> |
| [fixtures/storefront/app.contract](../web/tests/fixtures/storefront/app.contract) | <code>app.contract:164: expected 'px' near 20" background-color="#fffdf9":</code> |
| [fixtures/suggestions.contract](../web/tests/fixtures/suggestions.contract) | <code>app.contract:9: unsupported attribute 'list'</code> |
| [fixtures/turn-blur-guard.contract](../web/tests/fixtures/turn-blur-guard.contract) | <code>app.contract:4: unexpected syntax near pending=Waiting:</code> |
| [fixtures/viewport/contrast.contract](../web/tests/fixtures/viewport/contrast.contract) | <code>app.contract:1: unknown module near "exact:content"</code> |
| [fixtures/viewport/gated.contract](../web/tests/fixtures/viewport/gated.contract) | <code>app.contract:6: expected 'as' near when window.width &gt;= 640 as shape Window</code> |
| [fixtures/viewport/keyed-gate.contract](../web/tests/fixtures/viewport/keyed-gate.contract) | <code>app.contract:8: expected 'as' near when answers.join(",") == "ready" as sha</code> |
| [fixtures/viewport/keyed-motion.contract](../web/tests/fixtures/viewport/keyed-motion.contract) | <code>app.contract:3: unsupported class property 'when'</code> |
| [fixtures/viewport/motion.contract](../web/tests/fixtures/viewport/motion.contract) | <code>app.contract:6: unsupported class property 'when'</code> |
| [fixtures/viewport/shared-shelves.contract](../web/tests/fixtures/viewport/shared-shelves.contract) | <code>app.contract:2: expected 'as' near</code> |
| [fixtures/viewport/tints.contract](../web/tests/fixtures/viewport/tints.contract) | <code>app.contract:1: unknown module near "exact:content"</code> |
| [fixtures/visit-inputs/child/app.contract](../web/tests/fixtures/visit-inputs/child/app.contract) | <code>app.contract:30: expected a device fact in this component</code> |
| [fixtures/visit-inputs/outlet/app.contract](../web/tests/fixtures/visit-inputs/outlet/app.contract) | <code>app.contract:46: route requests require a read-only screen</code> |
| [fixtures/visit-inputs/refresh/app.contract](../web/tests/fixtures/visit-inputs/refresh/app.contract) | <code>app.contract:44: route requests require a read-only screen</code> |
| [fixtures/visit-inputs/search/app.contract](../web/tests/fixtures/visit-inputs/search/app.contract) | <code>app.contract:37: route requests require a read-only screen</code> |
| [fixtures/wall-clock.contract](../web/tests/fixtures/wall-clock.contract) | <code>app.contract:10: expected 'as' near</code> |
| [fixtures/window-visibility.contract](../web/tests/fixtures/window-visibility.contract) | <code>app.contract:17: unknown shape 'IntersectionObserverEntry'</code> |
| [opening-answers/app.contract](../web/tests/opening-answers/app.contract) | <code>app.contract:2: expected 'build' near client:</code> |
| [request-adoption/platform.contract](../web/tests/request-adoption/platform.contract) | <code>app.contract:27: expected 'as' near</code> |
| [request-graphql.contract](../web/tests/request-graphql.contract) | <code>app.contract:8: duplicate or unsupported source directive</code> |
| [request-values.contract](../web/tests/request-values.contract) | <code>app.contract:12: expected ')' near ?) -&gt; Answer:</code> |
| [route-loading/read-routes/app.contract](../web/tests/route-loading/read-routes/app.contract) | <code>app.contract:41: unsupported input field</code> |
| [route-loading/stack-routes/app.contract](../web/tests/route-loading/stack-routes/app.contract) | <code>app.contract:57: expected a keyed route screen</code> |
| [route-requests/literal-encoder.contract](../web/tests/route-requests/literal-encoder.contract) | <code>app.contract:6: unknown route property 'fragment'</code> |
| [routes/conditional-editor.contract](../web/tests/routes/conditional-editor.contract) | <code>app.contract:2: expected 'component' near api store:</code> |
| [routes/declared-split.contract](../web/tests/routes/declared-split.contract) | <code>app.contract:27: unsupported attribute 'navigationSplit'</code> |
| [routes/private-change-value-row.contract](../web/tests/routes/private-change-value-row.contract) | <code>app.contract:20: expected bool event parameter in 'carry'</code> |
| [routes/private-scroll-key-row.contract](../web/tests/routes/private-scroll-key-row.contract) | <code>app.contract:10: unknown shape 'ScrollEvent'</code> |
| [routes/scroll-ownership/fallback-back.contract](../web/tests/routes/scroll-ownership/fallback-back.contract) | <code>app.contract:17: expected a router</code> |
| [routes/scroll-ownership/saved-same-address.contract](../web/tests/routes/scroll-ownership/saved-same-address.contract) | <code>app.contract:10: expected a router</code> |
| [routes/scroll-ownership/split-narrow-before-restore.contract](../web/tests/routes/scroll-ownership/split-narrow-before-restore.contract) | <code>app.contract:21: unsupported attribute 'navigationSplit'</code> |
| [routes/settings.contract](../web/tests/routes/settings.contract) | <code>app.contract:96: missing route prop 'id'</code> |
| [routes/split-live.contract](../web/tests/routes/split-live.contract) | <code>app.contract:3: unexpected syntax near split width=320 minWidth=600 render=buil</code> |
| [routes/split-reader.contract](../web/tests/routes/split-reader.contract) | <code>app.contract:2: unexpected syntax near split Shortcuts width=260 minWidth=700 m</code> |
| [routes/split-widths.contract](../web/tests/routes/split-widths.contract) | <code>app.contract:3: unexpected syntax near split Home width=200 minWidth=350 render</code> |
| [routes/static-control-paint.contract](../web/tests/routes/static-control-paint.contract) | <code>app.contract:3: expected a name near :hover:</code> |
| [routes/visits.contract](../web/tests/routes/visits.contract) | <code>app.contract:26: missing route prop 'id'</code> |
| [routes/widgets.contract](../web/tests/routes/widgets.contract) | <code>app.contract:74: unknown shape 'value'</code> |
| [workloads/inbox.contract](../web/tests/workloads/inbox.contract) | <code>app.contract:23: unsupported number list capacity</code> |

## Generated by C23 only (5)

| Source | Rust error code |
| --- | --- |
| [fixtures/active/active.contract](../web/tests/fixtures/active/active.contract) | <code>web.static-required</code> |
| [fixtures/covered-gates.contract](../web/tests/fixtures/covered-gates.contract) | <code>web.static-required</code> |
| [fixtures/dialog-conditional-copy.contract](../web/tests/fixtures/dialog-conditional-copy.contract) | <code>web.static-required</code> |
| [fixtures/mode-viewport/app.contract](../web/tests/fixtures/mode-viewport/app.contract) | <code>check.finding</code> |
| [fixtures/repeated-write-snapshot.contract](../web/tests/fixtures/repeated-write-snapshot.contract) | <code>analyze-read-after-assign</code> |

## Refused by both (26)

| Source | Rust error code | C23 diagnostic |
| --- | --- | --- |
| [auth-cookie/app.contract](../web/tests/auth-cookie/app.contract) | <code>check.finding</code> | <code>app.contract:37: unsupported data provider 'exactAccount'</code> |
| [auth-cookie/routed.contract](../web/tests/auth-cookie/routed.contract) | <code>check.finding</code> | <code>app.contract:10: expected 'url' near origin serving</code> |
| [caltrain-home/app.contract](../web/tests/caltrain-home/app.contract) | <code>web.static-required</code> | <code>app.contract:53: unsupported data provider 'defaultLocation'</code> |
| [caltrain-home/drawing-regressions.contract](../web/tests/caltrain-home/drawing-regressions.contract) | <code>web.static-required</code> | <code>app.contract:63: unsupported tag 'canvas'</code> |
| [caltrain-home/drawing.contract](../web/tests/caltrain-home/drawing.contract) | <code>web.static-required</code> | <code>app.contract:51: unsupported tag 'canvas'</code> |
| [commit-windows/drawing/app.contract](../web/tests/commit-windows/drawing/app.contract) | <code>web.static-required</code> | <code>app.contract:24: unsupported tag 'canvas'</code> |
| [commit-windows/drawing/pixels.contract](../web/tests/commit-windows/drawing/pixels.contract) | <code>web.static-required</code> | <code>app.contract:19: unsupported tag 'canvas'</code> |
| [fixtures/active/app.contract](../web/tests/fixtures/active/app.contract) | <code>check.finding</code> | <code>active.contract:0: could not open local Contract</code> |
| [fixtures/baked-arrangement.contract](../web/tests/fixtures/baked-arrangement.contract) | <code>check.finding</code> | <code>arrangement-view.contract:0: could not open local Contract</code> |
| [fixtures/baked-guards.contract](../web/tests/fixtures/baked-guards.contract) | <code>check.finding</code> | <code>app.contract:11: unsupported data provider 'arrangementSupport'</code> |
| [fixtures/live-reads/app.contract](../web/tests/fixtures/live-reads/app.contract) | <code>check.finding</code> | <code>app.contract:1: unknown module near "local/meter"</code> |
| [fixtures/live-reads/modules/meter/module.contract](../web/tests/fixtures/live-reads/modules/meter/module.contract) | <code>check.finding</code> | <code>app.contract:1: expected 'component' near module:</code> |
| [fixtures/live-replies/app.contract](../web/tests/fixtures/live-replies/app.contract) | <code>web.static-required</code> | <code>app.contract:3: expected 'url' near origin serving</code> |
| [fixtures/local-read/app.contract](../web/tests/fixtures/local-read/app.contract) | <code>check.finding</code> | <code>app.contract:1: unknown module near "local/cards"</code> |
| [fixtures/local-read/modules/cards/module.contract](../web/tests/fixtures/local-read/modules/cards/module.contract) | <code>check.finding</code> | <code>app.contract:1: expected 'component' near module:</code> |
| [fixtures/media-events.contract](../web/tests/fixtures/media-events.contract) | <code>check.finding</code> | <code>app.contract:21: unknown name 'src'</code> |
| [fixtures/mounted-taps.contract](../web/tests/fixtures/mounted-taps.contract) | <code>web.input-invalid</code> | <code>app.contract:24: unknown shape 'TapEvent'</code> |
| [fixtures/video-part/app.contract](../web/tests/fixtures/video-part/app.contract) | <code>web.input-invalid</code> | <code>app.contract:2: cannot read image 'assets/numbers.mp4'</code> |
| [fixtures/viewport/paint-navigate.contract](../web/tests/fixtures/viewport/paint-navigate.contract) | <code>check.finding</code> | <code>app.contract:8: expected a state assignment, got 'nav'</code> |
| [fixtures/viewport/routed-source.contract](../web/tests/fixtures/viewport/routed-source.contract) | <code>web.static-required</code> | <code>app.contract:7: unsupported data provider 'label'</code> |
| [fixtures/viewport/unprovided.contract](../web/tests/fixtures/viewport/unprovided.contract) | <code>check.finding</code> | <code>app.contract:30: expected 'component' near</code> |
| [fixtures/viewport/world.contract](../web/tests/fixtures/viewport/world.contract) | <code>web.static-required</code> | <code>app.contract:3: unsupported class property 'when'</code> |
| [fn-colors.contract](../web/tests/fn-colors.contract) | <code>check.finding</code> | <code>app.contract:59: expected 'component' near</code> |
| [route-loading/icon-routes/app.contract](../web/tests/route-loading/icon-routes/app.contract) | <code>check.finding</code> | <code>app.contract:5: expected a name near ["one", "two"]</code> |
| [route-requests/ownership.contract](../web/tests/route-requests/ownership.contract) | <code>check.finding</code> | <code>app.contract:16: unknown function 'top'</code> |
| [routes/visit-resource.contract](../web/tests/routes/visit-resource.contract) | <code>web.credential-in-address</code> | <code>app.contract:20: web.credential-in-address: keep password, code and payment fields out of URLs</code> |

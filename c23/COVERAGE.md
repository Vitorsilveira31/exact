# Application coverage

Run `make -C c23 examples` from the repository root to compile and launch
each top-level `app.contract` in `apps/` and `examples/` with the headless
C23 host. The command reports failures together and exits nonzero until
every entry point launches. It leaves the selected platform build alone.

The current result is **31 of 60 entry points**. A launch means compilation
and initial tree construction. It does not count embedded stub projects,
imported files, or individual control and semantics fixtures as apps.
The first unsupported construct is a starting point for the next change.
An app can have multiple blockers after it.

Separately, `make -C c23 specimens` launches **all 24** original
[Material controls](../apps/material-specimens/specimens).
The three route-based screens now handle tab selection or pushing and
returning from a detail page. The app inventory still exits nonzero.

| Original source | First result |
| --- | --- |
| [apps/activity-fixture](../apps/activity-fixture/app.contract) | Two routes, local imports, Android ongoing notifications, unlinked Web and Linux |
| [apps/agents](../apps/agents/app.contract) | Line 6 · `use … from "exact:content"` |
| [apps/auth-fixture](../apps/auth-fixture/app.contract) | Line 22 · `use … from "@exact/passkeys"` |
| [apps/bench](../apps/bench/app.contract) | Line 3 · `use … from "@exact/serial"` |
| [apps/caltrain](../apps/caltrain/app.contract) | activities.contract Line 15 · `component DepartureActivity` |
| [apps/canvas-gallery](../apps/canvas-gallery/app.contract) | Six pages, 34 surfaces, persistent strokes and PNG/JPEG previews in memory |
| [apps/carousel](../apps/carousel/app.contract) | 25,000 cards, eager 2,000-card strip, 200 feed posts, nested lists and jumps |
| [apps/completion-storm](../apps/completion-storm/app.contract) | 128 independent lanes, wave controls, cancellation, stale and malformed responses |
| [apps/contacts-calendar-fixture](../apps/contacts-calendar-fixture/app.contract) | Status and pages, native Android contacts and calendar, Web pick and iCalendar export, Linux substitute |
| [apps/design-tool](../apps/design-tool/app.contract) | shapes.contract Line 356 · `hold: HoldView` |
| [apps/duo-lab](../apps/duo-lab/app.contract) | app.forma Line 15 · `icons` |
| [apps/exact-live](../apps/exact-live/app.contract) | Line 99 · `cells: number[]` |
| [apps/expose](../apps/expose/app.contract) | parts.contract Line 87 · `style Page` |
| [apps/fieldnotes](../apps/fieldnotes/app.contract) | Line 2 · `use … from "@exact/pedometer"` |
| [apps/forma-host](../apps/forma-host/app.contract) | Mode and pinned tokens. The Android hatch draws the sample. No Apple swatch module in this build |
| [apps/geofence-fixture](../apps/geofence-fixture/app.contract) | Android station toggle and arrivals, quota, unavailable on Web and Linux |
| [apps/hello](../apps/hello/app.contract) | Shows “Hello world” |
| [apps/interaction-gallery](../apps/interaction-gallery/app.contract) | Line 9 · `fn sheetFullOf(bay: Geometry, last: number): number = bay.unav…` |
| [apps/large-live-list](../apps/large-live-list/app.contract) | 100,000 seed messages, 200-row windows, persistent offline outbox and optional local WebSocket |
| [apps/library-gate](../apps/library-gate/app.contract) | app.forma Line 9 · `icons` |
| [apps/lights](../apps/lights/app.contract) | Line 4 · `use … from "@exact/local-network"` |
| [apps/listen-fixture](../apps/listen-fixture/app.contract) | Echo, deferred replies and focus. The Unix socket requires Linux. Browser and Android show the unsupported state |
| [apps/llp](../apps/llp/app.contract) | Line 19 · `theme` |
| [apps/map-demo](../apps/map-demo/app.contract) | Four map markers, prices, pan, zoom and selection. Web adapter and native OSM tiles |
| [apps/markdown](../apps/markdown/app.contract) | Line 20 · `theme` |
| [apps/markdown-stress](../apps/markdown-stress/app.contract) | Line 9 · `theme` |
| [apps/material-specimens](../apps/material-specimens/app.contract) | Shows launcher prompt only. Compile each specimen separately |
| [apps/messages](../apps/messages/app.contract) | shapes.contract Line 70 · `style Ink` |
| [apps/messages-stress](../apps/messages-stress/app.contract) | 100 to 100,000 synthetic messages, bounded windows, keyed rows, timer, reply, swipe, local echo |
| [apps/metronome](../apps/metronome/app.contract) | Line 18 · `use … from "@exact/alarms"` |
| [apps/module-fixture](../apps/module-fixture/app.contract) | Geolocation status and lookup through the C provider. Tests use synthetic coordinates |
| [apps/mosaic](../apps/mosaic/app.contract) | Line 5 · `use … from "@exact/convex"` |
| [apps/motion-gallery](../apps/motion-gallery/app.contract) | Both pages, embedded GIF and WebP bytes, keyframes and the sharpening task |
| [apps/native-fixture](../apps/native-fixture/app.contract) | Line 54 · `state inputValue = ""` |
| [apps/oauth-fixture](../apps/oauth-fixture/app.contract) | Line 8 · `use … from "@exact/oauth"` |
| [apps/orientation-fixture](../apps/orientation-fixture/app.contract) | Pages, nested sheets, dialog, orientation and wake ownership |
| [apps/photo-editor](../apps/photo-editor/app.contract) | Line 24 · `use … from "@exact/media-capture"` |
| [apps/photos-fixture](../apps/photos-fixture/app.contract) | Line 11 · `use … from "@exact/photos"` |
| [apps/realworld](../apps/realworld/app.contract) | Line 9 · `tab home "/" render=cached` |
| [apps/recorder](../apps/recorder/app.contract) | Line 14 · `use … from "@exact/media-capture"` |
| [apps/reflow](../apps/reflow/app.contract) | All seven studies, measured cards and paragraphs, scrolling, drag, type and color scheme |
| [apps/select-walk-fixture](../apps/select-walk-fixture/app.contract) | Shows the nested components and forwarded slot contents |
| [apps/shared-elements](../apps/shared-elements/app.contract) | Eight tabs, shared photos, 200 rows, routes, transitions and retained video instances |
| [apps/shelf](../apps/shelf/app.contract) | Line 42 · `use … from "@exact/barcode-detection"` |
| [apps/spark](../apps/spark/app.contract) | Line 64 · `resource profiles = profiles() as shape Profile[]` |
| [apps/sparkline](../apps/sparkline/app.contract) | 40 market rows, chart geometry, Freeze, Run and Tick |
| [apps/stream-fixture](../apps/stream-fixture/app.contract) | Three independent loopback feeds, chunked AVCC and SEMU framing. Agent decode gate excluded |
| [apps/svg-gallery](../apps/svg-gallery/app.contract) | Ten stages and shape presses. Native effects differ by renderer |
| [apps/textflow](../apps/textflow/app.contract) | Seven scenes, deterministic geometry, paragraph exclusions, drag, pause, scheme and type size |
| [apps/theme-fixture](../apps/theme-fixture/app.contract) | App modes, light and dark previews, swap and reset |
| [apps/typetour](../apps/typetour/app.contract) | Seven local font faces, scale, settings, six message threads and route navigation |
| [apps/ui-gallery](../apps/ui-gallery/app.contract) | text-styles.contract Line 1 · `style TextHeading` |
| [apps/unsaid](../apps/unsaid/app.contract) | All six routes, editable forms, dialogs, popovers, effects and the 240-row list |
| [apps/update-lab](../apps/update-lab/app.contract) | C ports of both probes, timer, pause and reset. Rebuild to read edited constants |
| [apps/variable-type](../apps/variable-type/app.contract) | Embedded Roboto Flex, responsive layout, pad, poster hold and reduced motion |
| [apps/video-player](../apps/video-player/app.contract) | Local MP4, responsive layout, pause, seek and fullscreen actions. Remote samples untested |
| [apps/weather-now](../apps/weather-now/app.contract) | Search, selection, forecast and retry. Tests use local responses |
| [apps/weatherlight](../apps/weatherlight/app.contract) | Line 8 · `use … from "@exact/geolocation"` |
| [apps/windows-desk](../apps/windows-desk/app.contract) | Edits text and switches documents. Save only clears the dirty flag. No file dialogs, font changes or window pinning |
| [examples/calendar](../examples/calendar/app.contract) | models.contract Line 26 · `weeks: Week[]` |

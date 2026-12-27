# Exact 3 coverage

The branch starts from expo/exact revision 99e8b898b2. There are 42
top-level app.contract files under apps/. ChronoBounce, Plant Life and
Vector Swarm front game surfaces and are outside this port. Nested test
fixtures are separate from these 39 apps.

**38 of 39** apps compile and construct a tree. The C tests exercise each
of these directly from its original Contract.

| App | Checks |
| --- | --- |
| studio | Card grid, periodic refresh, selection, JSON edits and refusal handling against test responses |
| apple-gestures | Directional swipes, transforms, hold and drag, detents, reorder and cross-list drops |
| stocktake | Scan and count labels, persist changes, copy reports and validate input |
| badge | Zoom, rotate, drag, crop, cancel, apply and reset the original Midnight design |
| frame | Camera permissions, original sample, color picker, timer, grid and retake with simulated devices |
| navigation-forms | Cold links, validation, per-visit drafts, discarded edits, settings, PATCH and refresh after retry |
| koma | Single capture request, consent failure and success through synthetic display results |
| sentry | Local checkout envelopes, display timing, errors, anonymous messages, feedback linkage and failed sends |
| form-check | Bundled form, preview, read and notice with a separate reference pane |
| reading-room | Private local pages, tabs, focus, visibility, floating pane and snapshot controls |
| live-video | Synthetic MJPEG stream, pause and resume, errors, pointer events and fallback without an input relay |
| surface-terminal | Independent 10,000-line panes, scroll, zoom, measurement and fifth-pane refusal |
| web-fixture | Original SVG assets, metadata, filter, cart, form validation and packing feed |
| notes | Nested routes, offline failures, draft recovery, PATCH, pinning and discard confirmation |
| local-chat | Local catalogue, review, streamed responses, cancellation, history, Markdown and export with test responses |
| chat | Local conversation JSON, attachment inspection, read mode, starred messages, search, keyboard, export and line selection |
| player | Local media selection, seek, audio and video events, repeat, reorder, shuffle, undo, redo and M3U8 export |
| sdui-demo | Local X3RS screens, mortgage, quiz, client scratchpad, math, diagram and sandbox preview |
| fieldbook | Note editing, autosave and draft recovery, private library, preview, filtering, timer and archive |
| files | Read a selected directory, sort entries, move focus and preview text and images |
| sheet | Stock.tsv and local CSV input, formula recalculation, sorting, navigation, editing, undo, redo and export |
| shop | Browse and paginate the catalog, filter search results, choose a finish and change basket quantities |
| caltrain | Timetable and countdown, station search, material choices, route changes, alerts and card selection |
| hello | Text content and tree size |
| forma-starter | Four controls and the action count |
| apple-alerts | Confirmation, dismissal, cancel prevention and modal actions |
| apple-appearance | Scheme changes, hover and pointer events |
| apple-fields | Keyboard type, placeholders and placeholder colors |
| apple-images | Asset, load and error events, repointing, cache and removal |
| apple-list | Paging, delayed search, stale responses and closing search |
| apple-navigation | Internal links, back, sheets, detents, chrome and safe area changes |
| apple-tabs | Typed responses, product detail, tab history and cover |
| apple-text | Line clamp, decoration, height and snapping |
| apple-vectors | Stroke changes, disabled action and independent state |
| process-identity | Local source, refresh and result handling |
| product-tabs | Tab selection, reload and delete confirmation |
| surface-meter | Taps, level, pinch physics, clamping and zoom rounding |
| tier2-text | Styled text and changes of width |

Passing a behavior check does not imply pixel equality. The native hosts
use platform controls, metrics and symbols. The Web host uses DOM and
the upstream CSS assets for alerts and modal routes. The meter draws
the same solid rectangles directly without loading a GPU shader. Device
permissions, online services and physical hardware need separate testing.

## Remaining apps

Run make -C c23 examples to get the first diagnostic for each source.
The command exits nonzero while any in-scope example fails to launch.

| First area requiring work | Apps |
| --- | --- |
| Input, gestures and layout | duo-lab |

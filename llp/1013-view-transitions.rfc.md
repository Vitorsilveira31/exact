# LLP 1013: View transitions

**Type:** RFC
**Status:** Accepted for Android and the web; iOS refuses the declarations
**Related:** LLP 1013.000, LLP 1172.007.000, LLP 1172.012
**Governs:** `contract/lower/src/route_parts.rs`, `engine/core-plan/src/page_motion.rs`, `engine/core-engine/src/page_motion.rs`, `android/hybrid/src/page_motion.rs`, `android/hybrid/src/page_keyframes.rs`, `android/hybrid/app/src/main/java/exact/android/motion/PageKeyframes.kt`, `web/src/page_motion.rs`, `web/src/page-motion.js`, `web/src/page-motion.css`

## Properties

| Id | Statement | Check | Status |
|---|---|---|---|
| `1013/route-blocks` | A route says how it enters and leaves in two blocks that take a finite `animation` of `opacity`, `translate`, `scale` and `rotate`, and the check names anything else (D1, D2). | `cargo test -p contract --test it route_parts::` | holds |
| `1013/android-pages` | On Android the upper page follows its keyframes on a push, on a pop and under a Back gesture, returns when the gesture is cancelled, and moves as the platform moves it if it has no block (D3). | `RUSTFLAGS='--cfg exact_native --cfg exact_dialogs --cfg exact_back_fence --cfg exact_android_canvas --cfg exact_layout_motion' cargo test -p exact-android --test predictive_back -- --ignored --exact jvm::android_predictive_back_jvm_compile_and_regressions` | holds |
| `1013/web-pages` | In one client stack on the web the arriving or leaving page follows its keyframes, before `web_routes.transition`, and an app without blocks has none of their code (D3, D5). | `bun test ./web/tests/list-maximum-browser.test.mjs -t 'route blocks'` | holds |

## D1. A route has two blocks

`::view-transition-new` says how a route comes in, and `::view-transition-old` how it goes away when the person leaves it. They have the names of the [CSS pseudo-elements](https://drafts.csswg.org/css-view-transitions-1/#pseudo) that hold the new and the old picture of a page. They stand on the element with the route's `navigationKey`, so a route carries its movement wherever it is opened from. An element that moves between two pages is LLP 1013.000.

Each block takes `animation` alone. Its value is a literal or a choice between literals, so the check reads every animation that can play. It can list several animations, as in CSS. The page moves as one picture, so its keyframes take the four properties that a compositor applies to a picture: `opacity`, `translate`, `scale` and `rotate`. Every animation must end, because the page change lasts until it does. `none` changes the page at once, and that is its only spelling, because the web compares it as text.

The page below stands still. A second animation for it would let two routes disagree about one change.

A route with one block changes at once in the other direction, as with `none`, because the movement of the platform in one direction would not match the author's in the other. A route with neither keeps the movement of the platform.

## D2. Where a block is refused

- On an element that is not a route: `sharedElement` moves an element between pages.
- On a route that the system presents: `modal`, `popover` and `inspector`. A `fullscreen` route is a page, and takes blocks. A presentation that the app computes is accepted, and a sheet then moves as the system moves it.
- On a route with `navigationSource`, which grows out of that element.
- On iOS, until its transition plays the keyframes. The refusal says to choose the class by host.

## D3. How the hosts play them

**Android.** The mover of pages samples the keyframes by its clock and draws the upper page as a picture. A Back gesture holds the page at the part of `::view-transition-old` that the finger has reached. A cancelled gesture returns from there, and an accepted one goes on from there for the rest of the length. A view of the platform, such as a field or a video, is drawn above the pictures and cannot follow them. A page with one is in its place at once and the old page fades out over it by the same opacity, or evenly over the same length if the keyframes do not fade the page in. Its Back gesture has the platform's preview. So has the gesture on a page that shows the control that `navigationBack` names, because that control can refuse to leave.

**Web.** The page change runs in [`document.startViewTransition`](https://drafts.csswg.org/css-view-transitions-1/#dom-document-startviewtransition), and the block's `animation` goes to the root's `::view-transition-new` or `::view-transition-old`. This needs one document that serves every route as one stack without sheets, and a press or a browser traversal that only moves the router (LLP 1172.007.000). A `fullscreen` route is a page of that stack. The slide of `web_routes.transition` does not admit one, so an app that has both is refused. A block wins over `web_routes.transition`. Elsewhere the browser loads a document or the page has several stacks, and the page changes at once.

**macOS, Linux and Windows** change pages at once and accept the blocks, so one source serves every host.

## D4. What wins

Reduced motion changes the page at once on every host. A replaced route, another tab and a change of more than one page do too, as they do without blocks, unless the web app fades every visit (LLP 1172.007.000). An element that both pages share (LLP 1013.000) flies by itself, and neither page shows it meanwhile, so the blocks never move the same picture.

## D5. An app without blocks

The plan keeps the text of each block under a reserved key of the route's dataset. An app whose routes have none links no sampler on Android, sends no bytes for it and publishes no script or style for it on the web (LLP 1172 P9).

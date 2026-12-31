# Apple builds

The host that this page describes is no longer in the tree. The C23 engine
is meant to run under the project's own Swift host, which stays unchanged.

Use a Mac with Xcode, the macOS 14 and iOS 17 SDKs or newer, and Clang
with C23 support. From the repository root, build Hello and launch it
on the Mac or in a booted iOS Simulator.

```sh
make -C c23 macos
open c23/build/macos/ExactC23.app

make -C c23 ios
xcrun simctl install booted c23/build/ios/ExactC23.app
xcrun simctl launch booted org.exact.c23
```

For an older Clang that calls C23 `c2x`, pass both `CSTD=c2x` and
`CFLAGS="-Os -Wall -Wextra -std=c2x"`. Set `APP` to an absolute path
or a path relative to `c23/` to compile another Contract file.

```sh
make -C c23 macos APP=../apps/forma-starter/app.contract
make -C c23 ios-device BUNDLE_ID=com.example.hello
```

The last command builds an arm64 device bundle in
`c23/build/ios-device/ExactC23.app`. Installation on an iPhone or iPad
requires signing that bundle with a matching provisioning profile and
development identity. Mac and simulator builds use ad hoc signatures.

## Original apps

Build all 39 original non-game apps for both hosts from the repository root.

```sh
make -C c23 -j3 test-apple
make -C c23 -j3 test-apple APPS="hello forma-starter"
```

The second command selects two apps. Each app has a separate generated
header, objects and bundle under `c23/build/matrix/<host>/<app>/`. The
target checks each Info.plist and ad hoc signature. Launching the apps
and comparing their screens are separate steps.

On an Apple silicon Mac with macOS 27.0 and Xcode 27.3, all 39 opened
with visible content on macOS and all 39 on an iPhone 17 simulator running
iOS 27.2. On macOS, Caltrain displayed Mountain View and Shop scrolled
horizontally to the last collection card. These checks include loading
and error screens. A successful launch does not establish visual parity.
No physical device was tested.

The [compiler survey](../HOST_CHECKS.md#apple-compiler-comparison) compares
the stricter `--check` mode against Rust. Both rejected ten original apps
on macOS and nine on iOS. The experimental `--target` mode can still
build their bundles.

## Pixel comparisons

Each case compares all four RGBA channels at native resolution. A single
changed pixel fails the comparison. A press starts from a fresh launch.

### Initial measurements

The table counts matching captures over tested cases. The Mac run covers
eight apps and the simulator run covers three. Each row includes light and
dark appearances unless marked light only. The four Forma Starter buttons
each change the counter to “1 action” and produce the same screen per theme.

| Case | macOS | iOS Simulator |
| --- | ---: | ---: |
| Hello, opening | 2/2 | 2/2 |
| Forma Starter, opening | 2/2 | 2/2 |
| Forma Starter, four separate presses per theme | 8/8 | 8/8 |
| Apple Images, load and error | 2/2 | 2/2 |
| Apple Text, opening | 2/2 | Rust build failed |
| Apple Fields, opening and Next | 4/4 | Unchecked |
| Apple Alerts, opening | 2/2 | Unchecked |
| Apple Appearance, opening and Advance, light only | 0/2 | Unchecked |
| Apple Gestures, opening, light only | 0/1 | Unchecked |
| **Total** | **22/25** | **14/14** |

### Additional measurements

On the Mac, Apple Appearance matched on opening and after Advance in
both themes with the grouped list, its headers and clipped background.
Apple Vectors matched on opening in both themes and in three button
states. Apple Tabs matched in five states. Apple Navigation matched on
opening, after entering the detail view and after going back. Tier2 Text
matched on opening in light mode. These cases cover only the specified
states. Opening Apple Alerts does not exercise dialog presentation.

Apple Gestures matched on opening in light mode, after pressing Toggle
Drawer, after a swipe in either direction and after swiping the middle
row to delete it. Its dark opening differed by one pixel in repeated tests.
The drag to resize the drawer changed its label to 124px in C23. The Rust
probe missed that gesture, so it has no paired result.
Process Identity generates a local UUID. Product Tabs shows a moving
progress indicator. Both differences count in the comparison. Fieldbook
opened at different sizes, so a separate comparison used a content
size of 1160 by 760 points on both hosts. Custom native components still
need presenters, including the label in Stocktake.

Apple Images compares the bundled PNG, the star symbol and the labels
after the load and error events. C23 reports an error for an unresolved
source. It does not download remote images. The Apple Text comparison
covers the initial paragraph layout, truncation, decorations, button
and horizontal strip. Scroll snapping still needs an interaction test.
On iOS, the Rust build selected `Snap.swift` without the implementation
of `SessionView.scrollViewDidEndDecelerating` in `Reports.swift`.
That standalone build produced no reference image.

### Repeat a comparison

Use Python 3 with Pillow. Build the Rust tools from the repository root.
The C23 apps themselves do not link these test tools.

```sh
cargo build --locked --profile host-dev -p exact-cli --bin exact
cargo build --locked --profile host-dev -p exact-apple-tool --bin exact-apple-tool
make -C c23 -j3 test-apple APPS="hello forma-starter"
```

On macOS, allow window capture for the terminal running the test.
The [driver](tests/macos.py) observes the two processes separately,
waits for stable content and excludes the window decorations. It links
the C23 observer into a temporary copy. The two PNGs remain in the
output directory even if the comparison fails.
Use `--appearance dark` for the dark comparison without changing the
system appearance.

Use `--press detail` and then, in a separate run, `--press detail --back`
for Apple Navigation. Use `--size 1160 760` for the resized Fieldbook
case. The driver checks both content sizes before comparing the images.
Button tests call the AppKit control directly. They check the resulting
state independently of pointer hit testing. A drag sends mouse events from
the target's center in window points, positive right and down.

For Apple Gestures, run each of these argument sets from a fresh launch.

```sh
--drag swipe-card 135 0 --expect 'Swipes: 1 (right)'
--drag swipe-card -146 0 --expect 'Swipes: 1 (left) · Rows: 3 · Holds: 0 · Drops: 0'
--drag 'swipe-row-Row B' -180 0 --expect 'Swipes: 0 (none) · Rows: 2 · Holds: 0 · Drops: 0'
```

```sh
(cd apps/forma-starter && ../../target/host-dev/exact build macos \
  --out "$PWD/../../target/dev-macos/apps/forma-starter/host")
python3 -B c23/apple/tests/macos.py \
  target/dev-macos/apps/forma-starter/host/FormaStarter.app \
  c23/build/matrix/macos/forma-starter/ExactC23.app \
  c23/build/mac-oracle/primary --press starter-primary --expect '1 action'
```

For iOS, set `UDID` to a booted test simulator. The [driver](tests/ios.py)
installs both bundles there and uses XCTest to tap the button, check that
the accessible label intersects the window and wait for two matching
screenshots. This check targets static screens and includes the status bar. Use a
dedicated simulator because the C23 examples share an app identifier.

```sh
target/host-dev/exact-apple-tool build simulator core --app "$PWD/apps/forma-starter/app.contract"
xcrun simctl ui "$UDID" appearance light
xcrun simctl status_bar "$UDID" override --time 09:41 --dataNetwork wifi \
  --wifiMode active --wifiBars 3 --cellularMode active --cellularBars 4 \
  --operatorName Carrier --batteryState charged --batteryLevel 100
python3 -B c23/apple/tests/ios.py \
  "target/skelios/simulator-forma-starter-core-release/Forma Starter.app" \
  c23/build/matrix/ios/forma-starter/ExactC23.app \
  c23/build/ios-oracle/primary --sim "$UDID" --press starter-primary --expect '1 action'
xcrun simctl status_bar "$UDID" clear
```

Use `--press starter-secondary`, `--press starter-tertiary` or
`--press starter-icon` for the other buttons. Omit `--press` and use
`--expect '0 actions'` for the opening state. To repeat Apple Images,
build `apple-images` in both engines and point the same driver at
`Images.app` and `ExactC23.app`. Use `--expect 'Remote image: error'`
without a press. The reference expects the loopback image service on
port 1 to be unavailable for this case.

For the macOS field and list comparisons, run the driver on
`apple-fields` and `apple-appearance` once without a press and again
with `--press advance`. Use separate output directories and omit
`--expect`. The changed placeholder in Apple Fields is part of the
image comparison.

### Bundle sizes

These are the sum of regular file lengths in the simulator bundles,
in bytes. The C23 adapter uses `-Oz`. The Rust simulator builds use
`core` in release mode. The implementations cover different features.
The sizes do not measure memory use, startup speed or device downloads.

| App | C23 | Rust |
| --- | ---: | ---: |
| Hello | 84,037 | 791,234 |
| Forma Starter | 109,141 | 4,360,409 |
| Apple Images | 133,831 | 5,152,993 |

The macOS reference used a development build for its probes. A release
size comparison on macOS is still open.

## Rendering

Hello shows “Hello world”. For Forma Starter, press Start a task.
Check that the label changes from 0 actions to 1 action.

The C23 runtime owns state and actions. The Objective-C adapter keeps
AppKit or UIKit controls mounted during edits. Auto Layout chains the
visible children with their padding and gaps in a vertical scroll view.
Flex weights request proportional sizing within a row or column. Native
text and control sizes can override that ratio. Horizontal scroll regions
can extend beyond the viewport. The compiler reads the app name and
`host.macos.window` sizes from `app.json`. The default window is 900 by
640 points with a 320 by 240 minimum. Bundle identifiers and deployment
targets still come from the makefile.

## Requests and timers

Build an original app with the same target, for example
`make -C c23 macos APP=../apps/studio/app.contract`. Studio expects
its board service on `127.0.0.1:4740`. On a physical device, loopback
means the device itself. The adapter leaves the app's URL intact.

The generated header selects the NSURLSession and NSTimer code. A change
of search text in Apple List restarts its 300 ms deadline. Closing search
cancels that deadline. To inspect this without a live service, set a
breakpoint on `ex_timer_fire`. A pending call keeps its original source
and token until completion or cancellation. The screen consumes replies
on the main queue and rejects stale callbacks.

Network builds allow cleartext only on the specific loopback routes in
[`native-http.h`](../desktop/native-http.h). Redirects, stored credentials,
cookies and response caching are disabled. JSON replies are limited to
65,535 bytes, or 4,096 for Completion Storm. Local Chat passes streamed
chunks to the C parser. The example domains under `.example` need test
data or a configured service. Process Identity creates its UUID locally.

These hooks provide data and timed actions. The native views still cover
the basic controls and stacks above. Virtual lists, media and custom
components need their own presenters.

## Local settings

For root fields marked `persist`, the screen reads JSON bytes from
`NSUserDefaults` before creating controls. The generated keys include the
Contract app ID and the field name. After a turn, the adapter writes only
values that changed in the committed model. A missing or invalid field
keeps its initial value.

Build `make -C c23 macos APP=tests/persist/app.contract`. Press **more**,
then **refuse**, and reopen the same app. The accepted increment should
survive the restart. The refused action should leave the number unchanged.

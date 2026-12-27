# Apple builds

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

## What to check

Hello shows “Hello world”. For Forma Starter, press Start a task.
Check that the label changes from 0 actions to 1 action.

The C23 runtime owns state and actions. The Objective-C adapter keeps
AppKit or UIKit controls mounted during edits. Auto Layout chains the
visible children with their padding and gaps in a vertical scroll view.
Flex weights request proportional sizing within a row or column. Native
text and control sizes can override that ratio. The window, bundle
metadata and deployment targets come from this experiment, independent
of the original app's `app.json`.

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

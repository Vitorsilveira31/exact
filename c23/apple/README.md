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
make -C c23 macos APP=../semantics/corpus/counter.contract
make -C c23 ios-device BUNDLE_ID=com.example.hello
```

The last command builds an arm64 device bundle in
`c23/build/ios-device/ExactC23.app`. Installation on an iPhone or iPad
requires signing that bundle with a matching provisioning profile and
development identity. Mac and simulator builds use ad hoc signatures.

## What to check

Hello shows “Hello world”. In the corpus counter, press Inc and then Add.
The message should change from `hi: 0 (0)` to `hi!: 7 (14)`.

The C23 runtime owns state and actions. The Objective-C adapter keeps
AppKit or UIKit controls mounted during edits. Auto Layout chains the
visible children with their padding and gaps in a vertical scroll view.
Flex weights request proportional sizing within a row or column. Native
text and control sizes can override that ratio. The window, bundle
metadata and deployment targets come from this experiment, independent
of the original app's `app.json`.

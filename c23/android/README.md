# Android

The Activity creates Android views for the compiled Contract. Taps and edits
run the C23 actions through JNI on the UI thread. One process owns one document.
Rotating the device recreates the views and keeps the C state. Process death
resets it. Rows and columns use LinearLayout inside a vertical ScrollView.
The default app comes from the original `apps/hello/app.contract`.

On Linux or macOS, install a JDK (17 or 21), Make, zip, a host C23 compiler,
and the Android SDK with these packages. Run from the repository root.

```sh
sdkmanager "platforms;android-35" "build-tools;35.0.0" "ndk;28.2.13676358" "platform-tools"
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/28.2.13676358"
make -C c23 android
adb install -r c23/build/android/arm64-v8a/exact.apk
adb shell am start -n dev.exact.c23/.Main
```

Set `ANDROID_HOME` to the SDK directory before running these commands.
Pass `APP=../semantics/corpus/counter.contract` to Make for the original
counter. Its two buttons run the same Contract actions as the corpus test.
For an Intel emulator, pass `ABI=x86_64` to Make and install
`c23/build/android/x86_64/exact.apk`. Both builds target Android 11 or newer.

The APK uses a local test key under `c23/build/android`. Cleaning that directory
changes the signing key. To replace an installed copy after a clean build,
uninstall the old test app first. All Contracts use the same application ID.
This is a development package only.

## Rendering and tests

The [Rust host](../../host/android/README.md) records a paint stream for
the Kotlin reader and shapes its own text. The C23 host uses Android
widgets. It uses the original Material geometry for checkbox marks,
filled text fields and button defaults, plus Android 14's system palette
roles when available. Earlier versions use Exact's baseline palette.
Android measures text, places the cursor and animates presses. Font metrics,
touch areas, focus transitions and wrapping can differ. A button and its
text share a single view and a single testId.

The Material app's launcher shows its original instructions. The C23 host
builds each specimen directly. For example, use
`make -C c23 android APP=../apps/material-specimens/specimens/checkbox-checked.contract`.
It does not load another plan through `x_plan`.

[Run the widget tests](tests/README.md) for actions, UTF-8 input, computed
IDs and the Material specimens. These checks do not establish pixel parity.

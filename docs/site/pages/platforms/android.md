# Develop and build for Android

Exact builds an Android app as an APK for 64-bit Arm phones and emulators. There is no `exact dev android` yet: develop the views with `exact dev` on the web or iOS, check them with `exact check android`, then rebuild and reinstall the APK to try them on Android.

## Install the tools

On a Mac or Linux computer, follow [Install Exact](../start.md#install-exact), then install:

- JDK 17 or later. Set `JAVA_HOME` if the build cannot find it.
- The `zip` command on your `PATH`.
- The Android SDK with platform 36 or later, platform-tools for `adb`, build-tools 37.0.0 and NDK 27.1.12297006 or later. The build uses the newest NDK in the SDK. Set `ANDROID_HOME` to the SDK directory. Without it, the build looks in `$HOME/Library/Android/sdk` on macOS and `$HOME/Android/Sdk` on Linux.
- A Kotlin compiler. On macOS the build uses the one in Android Studio. Otherwise put `kotlinc` on your `PATH` or set `KOTLINC` to it.
- Python 3, as `python3` on your `PATH`.
- The Rust target for Android, added from the clone so that it matches the pinned Rust version.

```sh
sdkmanager 'platform-tools' 'platforms;android-36' 'build-tools;37.0.0' 'ndk;27.1.12297006'
rustup target add aarch64-linux-android
```

Run `exact setup --check` to check the SDK platform, build tools, NDK, JDK, Kotlin, Python and `zip`. For a build from the clone, it also checks Cargo and the Android target for the pinned Rust version. In an app's folder, it also checks what that app's Android build needs, such as `spirv-val` for its `surfaces`. If a tool is missing, setup tells you how to install or select it.

An app with an `app.ts` also needs the [TypeScript tools](../start.md#typescript-tools), including `exact-ts-build`. `exact build android` names a missing one before it compiles anything.

## Build and install the app

Start an emulator or connect a phone with USB debugging enabled. Run the following commands in the app directory.

```sh
exact check android
exact build android
adb install -r .exact/build/android/app.apk
```

The APK is in `.exact/build/android/` in the app's directory. Pass `--out` to write it elsewhere. A local test key signs it, so it installs on your own phones and emulators but is not for distribution. An emulator needs a 64-bit Arm system image. Open the app from the launcher, or start it with `adb`, replacing `com.example.myapp` with the [package name](#app-settings) from your build.

```sh
adb shell am start -n com.example.myapp/exact.android.ExactActivity
```

The first build from a source checkout compiles the Android host, which can take 20 minutes. It prints each step as it starts. After an edit, build and install again: a rebuild reuses the host and takes seconds. This development build carries most host features, used or not, so an edit that starts to use one rarely compiles the host again. For an APK to give to someone, or to measure its size, run `exact build android --profile app-drop`. Its host has only what the app uses, and compiles once more when that changes. So does the host of an app with text that needs the full text engine, such as `overflow-wrap="anywhere"`.

## Keep a secret

An `app.ts` that imports [`exact:secrets`](../typescript.md#keep-a-secret) builds with `exact build android`. The app keeps each value in its own file under `noBackupFilesDir`, encrypted with an AES-GCM key that the Android Keystore holds and never gives out. Android leaves the folder out of Auto Backup and device transfer, and the key stays on the device, so a copy of the folder on another device cannot be read.

- Set `app.id` in `app.json`. Android also accepts `host.android.applicationId` or a top-level `id`. Without an identity, apps would share a default package name, so `exact check android` refuses the app.
- Android refuses grants that require a presence policy or StrongBox. For example, use `secret.keep totp.entries` only if the app can read the value without a prompt.
- A store failure is an error with the code `SecretUnavailable`, such as when the Keystore refuses to open a value.

## Test the app on a device

Test what the app does with [`exact test --target android`](../testing.md#run-the-tests-as-another-platform), which needs no device. The commands that drive a running app, such as `exact press`, work on the web and iOS only. On Android, use `adb` with a development build, which is what `exact build android` makes:

```sh
adb shell dumpsys activity com.example.app | grep '^ *element '
adb shell input tap 540 1200
```

The first command prints a line for each element that the page and its open sheets, dialogs and popovers show, also while something keeps changing:

```
  element [63,373][1017,499] testId="save" text="Save"
```

The numbers are the left, top, right and bottom edges in pixels of the screen. The text is the element's text or its `aria-label`, and it is empty for a password field. The page behind an open modal dialog is left out, as are the contents of a web view. This script presses the middle of the element with a `testId`:

```sh
press() {
  set -- $(adb shell dumpsys activity com.example.app |
    sed -nE "s/^ *element \[(.*),(.*)\]\[(.*),(.*)\] testId=\"$1\" .*/\1 \2 \3 \4/p" | head -1)
  [ $# = 4 ] && adb shell input tap $((($1 + $3) / 2)) $((($2 + $4) / 2))
}
press save
```

`adb exec-out screencap -p > page.png` takes a screenshot. An APK from `--profile app-drop` or a release prints no elements. There, `adb shell uiautomator dump` lists them once the page has been still for a second.

## Diagnose a style refusal

For `animation` and `-exact-exit-animation`, check and build require a complete literal or a [choice between complete strings](../motion.md#play-a-sequence-with-keyframes). For a fixed delay, write `animation="wiggle 5000ms ease-in-out 1200ms infinite"`.

For `background-image`, write a complete gradient such as `background-image="linear-gradient(red, blue)"`. To switch gradients, [put a complete literal in each arm of a condition](../styles.md#layer-gradients-behind-a-container). Check and build refuse an interpolated angle, a computed string and a `match`.

Run `adb logcat -s Exact:W` with a development build. Each refusal below logs one warning naming `launch` or the action, the property and the fix.

- For `border-width`, write a number such as `border-width=0.5` or include the unit in the string, as in `border-width="0.5px"`. A nonzero width like `"0.5"` lacks a unit.
- For `z-index`, write an integer such as `z-index=2` or use `z-index="auto"`. A fractional level such as `"0.5"` is invalid.

Check and build flag invalid width and stacking literals, including those in a choice. A computed string can pass both steps and still cause a crash at launch. Android can refuse a binding even on a hidden view, or refuse a value when the view first appears. If a later press produces an unreadable value, Android refuses the press and keeps the previous screen.

## App settings

- Set `host.android.applicationId` to use an existing package name. The default is `app.id` with each hyphen replaced by an underscore. `app.name` is the label under the icon.
- Set `host.android.minSdkVersion` in `app.json` to an integer from 29 through 36 supported by your NDK. The default is Android 10 (API 29). Apps with a game under `worlds` or a canvas under `surfaces` default to API 33 and [require at least Android 11 (API 30)](../../../@main/game/GUIDE.md#android-below-api-33), ARM64 and Vulkan 1.1. The standalone `game.apk` still requires API 33. The target stays at API 36.
- To open links to your website in the app, list its hosts in `host.android.appLinks`. See [Web links on Android](../../../@main/contract/reference/APP-JSON.md#web-links-on-android).
- Every app can use the network. Other permissions come from the packages the app uses, and `app.json` names them in two places. For a standard package such as `@exact/location`, write each permission with its usage text in the top-level `permissions`. For a module of the app's own, list the names in `android.permissions`, as [Ask for access](../../../@main/modules/AUTHORING.md#ask-for-access) describes.
- A local build shows the largest PNG in `icons` of `app.json` as its app icon, taking one with the `maskable` purpose first. Without a PNG, Android shows its default icon, and `exact check android` warns when `icons` lists only other formats, such as SVG.
- To let a person choose another icon, list it in `alternate_icons` and use [`@exact/app-icon`](../../../@main/modules/PACKAGES.md#exactapp-icon).
- `app.version` is the version name and `host.android.buildNumber` the version code. When you [export a mobile package](../../../@main/toolchain/guides/store.md), `--version`, `--build-number` and `--icon` set them and the icon instead.

## What Android shows

Exact draws most of an Android app itself, on one canvas: boxes, text, buttons, lists, images and vector graphics. These use Android's own views and services:

- Text fields
- Alerts and action sheets, and the window that holds a sheet or popover
- The menu that a `select` opens (`PopupMenu`, or `ListPopupWindow` when an option has a second line)
- The calendar of a date input (`DatePickerDialog`)
- The clock of a time input (`TimePickerDialog`), in 12 or 24 hours as the phone is set. A date with a time opens the calendar and then the clock
- The document picker of a file input (`ACTION_OPEN_DOCUMENT`), which needs no permission
- Pickers that a package opens, such as the photo picker
- Web views and video
- The share sheet, and the app that `showFile` opens
- Haptic feedback for gestures and the `haptic` command, predictive back, dynamic color and scroll physics

A [run-time dial](../forma.md#let-a-person-change-a-dial) recolours the canvas, text fields and an open sheet. To change the colour behind the system bars too, set `viewport-fit="cover"` and give the root a background that follows the dial. With the default `auto`, that area keeps the system colour. Android's own colours stay in alerts, in the menus and pickers of the list above, and in the handles and highlight of a text selection.

The canvas draws switches, checkboxes, sliders, progress bars and spinners in the accent colour. The arrow, Page Up, Page Down, Home and End keys move the slider that was touched last. `exact check android` refuses the inputs that Android cannot draw. For `input type="radio"`, use a `select` or a `radiogroup` of buttons. For a month, a week or a colour, use a `select` or a text field. Which controls Android draws next is decided by measurement on phones.

### Popovers and menus

Android opens a popover in its own window and leaves the page undimmed. With a [`position-area`](../contract-grammar.md#popover-position-area) the popover opens at its button, and with a [`position-anchor`](../interactions.md#popovers) beside the box you name. It follows either as the page scrolls. Without them it is in the middle of the screen. A tap outside reaches the control under your finger. For `popover="auto"` and `popover="hint"`, that tap or Back also requests dismissal. Android receives the outside touch as soon as your finger goes down. A button that targets the open popover runs its own command on release.

A `manual` popover stays open on an outside tap or Back. Give it a button with `popovertarget` and `popovertargetaction="hide"`. An explicit `closedby` overrides these defaults. Use `any` for both ways to dismiss, `closerequest` for Back alone or `none` for neither.

If a `dialog` has a `popover` attribute, `showModal()` and `command="show-modal"` still open it as a modal dialog. The page dims and receives no touches until the dialog closes.

A dialog closes the way it opened, as in a browser. Opened as a popover, it stays open on `close(id)`, `command="close"` and `command="request-close"`, and its `cancel` and `close` actions do not run. Hide it with `popovertargetaction="hide"` or `command="hide-popover"`. Those two do nothing to a dialog that `showModal()` or `command="show-modal"` opened.

Give a `role="menu"` popover an `aria-label`. Android exposes the menu as a list with that name, as it does for a native popup menu. A `role="alertdialog"` popover uses a modal native alert. Its default allows Back only.

## Known limits

A native view, such as a module's widget or a map, erases text, images and borders that come before it and lie inside its box, even where the view is transparent. `exact check android` accepts this. Put the native view first and give what goes above it `position="relative"`. For a transparent view that belongs above the whole page, such as confetti, [draw it above the canvas](../../../@main/modules/AUTHORING.md#cover-the-page-with-a-transparent-android-view).

An APK holds bundled videos of up to 10 MiB each and 32 MiB together. `exact check android` names one that exceeds this. The limits do not apply to files that `assets` in `app.json` lists. Play a longer video from a web address. A bundled sound for `audio` can be any size.

`exact check android` refuses these, which other platforms accept:

- A `webkitdirectory` or computed `accept` on `input type="file"`. The input gives the app copies. To edit a document in place, save one or open a folder, [install the documents module](../../../@main/modules/AUTHORING.md#edit-documents-in-place-on-android).
- A `transition` that animates `opacity` on a box with a `gesture`. Put the `opacity` and its `transition` on a `view` around that box or inside it. The box itself can animate `translate`, `scale` and, where the rotation rules below allow it, `rotate`.
- A `transition` that animates `opacity`, `rotate`, `scale` or `translate` with an easing Android cannot play (`steps()`, `step-start`, `step-end` or `linear()`), or beside another entry Android cannot play (such as `color`). One such entry stops the whole list. See [Motion](../motion.md#animate-a-change-with-transition).
- `transform-origin` on a box that slides, turns or has a `gesture`. Use it on a box that only scales.
- A `rotate` that turns outside the display plane, or turns a text field, a control such as a `select`, or a scroller, also inside the box, or turns a `text` with styled parts such as a `strong`. On other boxes, texts, images and buttons, use a number of degrees such as `rotate=(distance * 5)` or choose between literal angles with `rotate=(picked ? "90deg" : "0deg")`.
- `-exact-layout-transition` on a `scroll`, a box with `overflow="auto"` or `"scroll"`, a field, a video, a native view or a `button` with children. Put it on a `view` around the element. A `dialog` or a popover cannot play one either.
- `copyText` unless clipboard write access is granted in `app.json`.
- `user-select="text"` inside a `button`. Put selectable text outside the button. A paragraph with a run hidden from TalkBack offers TalkBack no selection.
- An SVG shape with a computed `transition`, a `transition` of another value than `stroke-dashoffset`, or a spring, `steps()`, `step-start`, `step-end` or `linear()` easing. A new outline, color or dash list shows at once. Bind a changing `stroke-width`, `stroke-opacity`, `stroke-dasharray` or `stroke-dashoffset` on each shape, not on its `g`.

An `image` decodes raster files only: name a PNG, or draw the picture with an inline `svg`.

To release on Google Play, follow [Export a mobile package](../../../@main/toolchain/guides/store.md#export-for-play).

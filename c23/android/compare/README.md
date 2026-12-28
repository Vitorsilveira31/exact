# Compare Android rendering with the Rust host

The test compares 31 states from the repository's Hello, Apple Tabs,
Apple Alerts, Notes, Apple Fields and Apple List contracts. Both JNI libraries run on
Linux with the same API 35 Robolectric native graphics backend. The Kotlin
host uses the light theme from the hybrid Android manifest and draws Rust
scene deltas through ExactCanvasView. It mounts native EditText views
through ExactFieldHost for the Apple Fields form and Apple List search.
The Java host opens the C23 Activity and draws its content view.
No fixture replaces either renderer. The test supplies the same product,
notes and paginated list responses in memory and disables network access.

Follow the [widget test setup](../tests/README.md) to prepare JDK 21 and
the offline Robolectric classpath. Also install Android SDK platform 36 for
the upstream Kotlin sources, Kotlin 2.2.21, Python 3.10+ and Pillow.
Set `WIDGET_DEPS`, `KOTLINC` and `KOTLIN_STDLIB` to absolute paths when
using custom locations. Run the following at the repository root with the
Rust workspace dependencies cached.

```sh
make -C c23 build/contract
cargo build --offline --locked --profile host-dev -p contract --bin contract
RUSTFLAGS='--cfg exact_android_canvas --cfg exact_android_open_url --cfg exact_android_haptics --cfg exact_android_share --cfg exact_orientationlock --cfg exact_native --cfg exact_android_child_order --cfg exact_back_fence --cfg exact_field_length --cfg exact_android_diagnostics --cfg exact_no_scene_colours --cfg exact_dialogs --cfg exact_invokers --cfg exact_single_line_inputs' \
  CARGO_INCREMENTAL=0 CARGO_PROFILE_DEV_DEBUG=0 \
  cargo build --offline --locked -j 1 -p exact-android --lib
EXACT_ANDROID_JNI="$PWD/target/debug/libexact_android.so" bash c23/android/compare/run.sh
```

Each run saves fresh PNGs and tab-separated diagnostic files under
`c23/build/android-comparison.*`. It checks the initial screens of Hello and
Apple Alerts and thirteen states for Apple Tabs. While the response is
pending, the test opens a detail from the header, covers and uncovers it,
then returns to the empty list with system Back. After delivery it checks
the product list, details, Search, Saved, tab history, system Back, cover
and uncover. Notes checks the list error after a 503 response and the
loaded list after tapping Retry and delivering the original
`apps/notes/data/notes.json`. Apple Fields checks the initial form and the
two states reached by tapping Next twice. The name field changes its
padding and hint, the second hint changes from translucent red to blue
and back to the default tint, and the draft switches to search and back.

Apple List checks the native search input, its removal while the first
request is pending and the first 40 records. The test scrolls to trigger
each of the three remaining requests and compares both the pending and
loaded states. After all 160 records have loaded it scrolls to the last
row and jumps back to the top. Both hosts receive the four original JSON
pages from `apps/apple-list/data`. The test sets scroll offsets directly
and checks the labels and IDs of mounted rows, including rows buffered
outside the viewport.

The comparison fails on any differing RGBA pixel, label count or test ID
count in a state. Each host skips hidden navigation subtrees. The diagnostic
coordinates are in each host's coordinate system and are excluded from
the text and ID counts.

The viewport is 402 by 920 at mdpi with light mode, font scale 1 and no
system insets. This checks the app content surface on a Linux JVM. A device
can differ in fonts, graphics drivers, density, system chrome and input.
Apple Alerts is captured before any dialog opens. Dialog windows, keyboard,
text editing and fling gestures are outside this comparison. The C23 APK for each app is
independent of the test code and the Rust host.

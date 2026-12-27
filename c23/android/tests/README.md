# Android widget tests

Run in `c23/` on Linux with Make, a C23 compiler, Maven, unzip, JDK 21
and Android SDK platform 35 (`JAVA_HOME` and `ANDROID_HOME` set).
The APK build has no Maven or Robolectric dependency.
Use Maven once to populate the test classpath, including Android 15.
AndroidX supplies its classes inside AAR archives.

```sh
deps=$PWD/build/widget-deps
mvn -B -f android/tests/pom.xml org.apache.maven.plugins:maven-dependency-plugin:3.8.1:copy-dependencies \
  -DoutputDirectory="$deps"
for lib in "$deps"/*.aar; do
    unzip -p "$lib" classes.jar > "${lib%.aar}.jar"
done
```

Compile the Activity and JNI declarations once. Each Contract has its own
shared library and JVM so no state or native bindings carry between cases.
All 59 Contracts come directly from this checkout, including the 24 Material
specimens. The navigation tests change tabs, open the detail screen and
exercise both the app bar's Up button and the Activity's Back handler.
The Weather Now case replaces the connection factory before Activity startup.
It checks the original failure and retry scenario plus successful forecasts,
search, stale responses, city selection, redirects and oversized bodies
without contacting a server.
Theme Fixture and Forma Host run in both system schemes. The tests check
mode changes, inherited colors, pinned previews, the SVG circle and
Android swatch drawing and logs across Activity recreation.
Orientation Fixture follows the original drive's taps, checking requested
orientations, dialog cancellation, wake flags, nested sheets and conflicts.
Module Fixture uses Robolectric's simulated permissions, providers and
positions. No test reads the device's location. Listen Fixture checks its
unsupported status and buttons without opening a socket.
Sparkline follows the original market test in both schemes. It also checks
the chart geometry, draw-in and pulse timing, scrolling to the last coin,
and Tick while animations are running.
Motion Gallery uses Robolectric's native graphics backend to decode the
original GIF and WebP files. The test exercises both pages, timing,
geometry and filter changes.
SVG Gallery uses the same backend to paint all ten pages. The test checks
dimensions, sample pixels, mask holes, and dispatches touch events to the
disc, background, bars and line on page 6.
Update Lab checks the original manual results, recurring 250 ms probes,
note editing and reset, and pausing and resuming the Activity.
Variable Type checks the embedded font and native text rendering, slide
motion, pad drag and cancellation, keyboard steps, poster press and
release, and the layout at phone and tablet dimensions.
Video Player replaces MediaPlayer with a controlled decoder. The test
reads the embedded MP4 and checks play, pause, progress, seek coalescing,
keyboard resizing, focus, full screen, errors and changing sources. No
remote clip is fetched. Hardware decode requires a device.
Carousel checks the 25,000-card extent, the first and last windows,
the 100,000 px jump against the eager strip, and scrolling independently
inside feed strips and inboxes.
Stream Fixture uses paired in-memory pipes for the HTTP and WebSocket
transports. It tests one-byte chunks, a fragmented message and ping,
all seven buttons, stale deliveries, timestamps, redirects and spinner
motion without opening any network connection.
Textflow runs all seven scenes with native graphics. It checks painted
text fragments, drag deltas, paper color, animated and paused positions,
polygon clipping and automatic paragraph heights at two type sizes.
Geofence Fixture uses a fake proximity service and simulated permissions.
It checks rejection, registration and cancellation, private storage,
synthetic entry and exit, notification content and the 20-region quota.
Activity Fixture tests the Android departure mapping, progress, elapsed
time, alert refusal, update, both end policies and notification dismissal
with Robolectric's local notification manager.
Completion Storm uses in-memory sockets to hold and release 128 requests,
exercise stale cancellation, input, HTTP errors and invalid replies, and
check that control requests work while data reads are blocked.
Contacts Calendar Fixture runs with simulated permissions, in-memory
cursors and a fake insert. It checks refusal and grant, 100 names, the
date range, data changes, picker and editor results, the explicit Save
action and revoking access. No device records are read or written.
Map Demo uses local synthetic bitmaps to check tile placement, projection,
marker selection and clearing, badges, pan, keyboard zoom, and retaining
the camera while applying changes from the buttons.
Unsaid checks navigation and Back, themed controls and swatches, field
types and submission, detached popovers, long press, confirmation dialogs
and switching between rows 150, 60 and 239. Clipboard and outgoing
intents are inspected in Robolectric without invoking external apps.
Messages Stress covers manual history, swipe and reply, both paging
edges, draft retention, local echo and the 250 ms producer. It also
exercises 10,000 rows and a window of a 100,000-message history.
Large Live List verifies paging and anchor restoration, a 100,000-row
conversation and a private snapshot of offline messages. The alternate
socket build checks resume, duplicate suppression, sending and acknowledgment
with an in-memory WebSocket peer.
Type Tour checks both font families, italic and weight selection, display
scale, date and time dialogs, switches, the lock and home screens and all
six conversations.
Shared Elements visits all eight tabs with native graphics. It checks
JPEGs, reversing, 25-row jumps, the last row, cards, task moves, camera,
detail, scanner, plain, Zoom and moving both live players. The injected
decoder tracks release, metadata, seek position, looping and mute.
Canvas Gallery checks all 34 surfaces using native graphics. It samples
shape directions, holes, alpha, clips, the fixed bitmap, retained drawing,
reset and resize. It decodes seven PNG/JPEG captures and verifies the new
step, dimensions, backdrop, file signatures and three error paths.
Reflow drives the seven original scenes at phone and wide widths. It
checks the clock, appearance, pause, polygon drag and clipping, 36 cards,
shuffle, magazine resizing, 32 animated ASCII rows, a scroll from card 0
to card 1199 and the responsive spread with native graphics.

```sh
make build/contract
deps=$PWD/build/widget-deps
out=$PWD/build/widgets
mkdir -p "$out"
javac --release 11 -encoding UTF-8 -cp "$ANDROID_HOME/platforms/android-35/android.jar:$deps/*" \
    -proc:none -d "$out" -h "$out" android/*.java android/tests/*.java

run_widget_test() {
    case "$1" in
        hello|material-specimens|select-walk-fixture|weather-now|windows-desk|theme-fixture|forma-host|orientation-fixture|module-fixture|listen-fixture|sparkline|motion-gallery|svg-gallery|update-lab|variable-type|video-player|carousel|stream-fixture|textflow|geofence-fixture|activity-fixture|completion-storm|contacts-calendar-fixture|map-demo|unsaid|messages-stress|large-live-list|typetour|shared-elements|canvas-gallery|reflow)
            source="../apps/$1/app.contract" ;;
        input-change) source=../semantics/corpus/actions/input-change.contract ;;
        counter) source=../semantics/corpus/counter.contract ;;
        testid-dynamic|when-else) source="../semantics/corpus/views/$1.contract" ;;
        *) source="../apps/material-specimens/specimens/$1.contract" ;;
    esac
    dir="$out/$1"
    graphics=LEGACY
    case "$1" in motion-gallery|svg-gallery|variable-type|textflow|map-demo|typetour|shared-elements|canvas-gallery|reflow) graphics=NATIVE ;; esac
    mkdir -p "$dir"
    build/contract "$source" > "$dir/app.h" &&
    cc -std=c23 -shared -fPIC -I. -I"$dir" -I"$out" -I"$JAVA_HOME/include" \
        -I"$JAVA_HOME/include/linux" exact.c android/bridge.c -lm -o "$dir/libexact.so" &&
    java -cp "$out:$deps/*" -Dcontract="$1" -Djava.library.path="$dir" \
        -Drobolectric.graphicsMode="$graphics" \
        -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
        org.junit.runner.JUnitCore dev.exact.c23.Widgets
}
errors=0
for name in hello counter input-change testid-dynamic when-else select-walk-fixture windows-desk \
            weather-now theme-fixture forma-host orientation-fixture module-fixture listen-fixture sparkline motion-gallery svg-gallery \
            update-lab variable-type video-player carousel stream-fixture textflow geofence-fixture activity-fixture completion-storm contacts-calendar-fixture map-demo unsaid messages-stress large-live-list typetour shared-elements canvas-gallery reflow \
            material-specimens navigation-bar top-app-bar top-app-bar-up \
            checkbox-checked checkbox-unchecked \
            text-field-disabled text-field-empty text-field-filled text-field-focused \
            filled-button filled-button-disabled tonal-button tonal-button-disabled \
            outlined-button text-button \
            radio-selected radio-unselected segmented-buttons icon-button icon-button-outlined \
            icon-button-tonal icon-toggle-checked filled-button-icon text-button-icon; do
    echo "$name"
    run_widget_test "$name" || errors=1
done
MESSAGE_SOCKET=ws://127.0.0.1:4646 run_widget_test large-live-list || errors=1
test "$errors" = 0
```

Robolectric exercises the actual Activity, widgets and host-compiled C runtime
via JNI. It checks behavior and selected layout properties. Verifying device
rendering, the software keyboard and pixel parity requires the Android reader
and a device. See [the original Material probes](../../../host/android/reference/specimens.json).

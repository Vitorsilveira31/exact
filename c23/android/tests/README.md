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

With the dependencies in place, `make test-jni-text` builds a Linux JNI
library for the original route location values contract and runs it under
Robolectric. The test checks embedded zero bytes and long UTF-8 values
at the Java boundary. Override `WIDGET_DEPS` for a shared dependency cache.

Compile the Activity and JNI declarations once. Each Contract has its own
shared library and JVM so no state or native bindings carry between cases.

The tests exercise light and dark vector pixels, tab navigation and history,
alert cancellation and resizing, per-field keyboard hints, hover events,
line clamping, text spans and reflow at three widths. Apple Tabs and
Apple Images use test connections installed before Activity startup.
The image case delays one reply to verify cancellation, shares downloads
across rows and tests native decoding, tint, scaling and removal. Process
Identity checks two refreshes without opening a connection.
Surface Meter checks pixels, taps, two-finger zoom and the unscaled level.
Apple List holds the first page pending during search, tests the 300 ms
delay and cancellation, then scrolls two synthetic pages of 30 rows each.
Apple Navigation follows internal links, button and system Back, header
visibility, scrolling and both adjustable sheets without opening an external URL.
Studio injects a local socket substitute before startup. It checks board
refreshes, delayed polling, HTTP 409, card selection and the JSON edit body.
Apple Gestures dispatches synthetic touch and multitouch events, including
hold cancellation, the inner scroll handoff and a drag to an empty list.
Stocktake uses the pinned ZXing JAR described in the [Android setup](../README.md).
It reads and writes a temporary inventory and decodes a synthetic QR image.
Camera permission, preview and clipboard are simulated. Set `ZXING` to the
verified JAR path for this case.
Badge checks the illustration's colors and the crop dialog, including pan,
zoom, rotation, cancellation and reset.
Frame checks the sample landscape, grid, countdown, retake and color
sampling. Injected camera, settings and clipboard handlers exercise
their callbacks without touching hardware or system data.
Navigation Forms uses a simulated socket for the item list, individual
records and PATCH requests, including HTTP 409, retry, refresh, field
validation, discarded drafts and switching between tabs.
Koma replaces PixelCopy with an in-memory callback. The shortcut case
succeeds and the button case receives a simulated failure.
Sentry uses a socket substitute for the transaction, coupon error, feedback
and anonymous message. It validates independent event IDs, feedback linkage,
body lengths in UTF-8, a refusal and retry, and redirect rejection.
Form Check and Reading Room exercise the embedded documents, pane sizing,
tab and dialog behavior and the WebView command bridge. Robolectric's
WebView shadow simulates navigation, DOM replies and message callbacks.
It does not render a live Chromium page or execute the page's JavaScript.
Live Video decodes a synthetic JPEG from a simulated chunked MJPEG stream,
checks aspect fit, pause, resume, local pointer events and relay refusal.
No socket connects to a real receiver.

```sh
make build/contract
deps=$PWD/build/widget-deps
out=$PWD/build/widgets
mkdir -p "$out"
ZXING=${ZXING:-../apps/stocktake/modules/labels/android/core-3.5.3.jar}
javac --release 11 -encoding UTF-8 -cp "$ANDROID_HOME/platforms/android-35/android.jar:$deps/*" \
    -proc:none -d "$out" -h "$out" android/*.java android/tests/*.java

run_widget_test() {
    source="../apps/$1/app.contract"
    suite=Widgets
    if test "$1" = persist; then
        source=tests/persist/app.contract
        suite=SettingsFixture
    fi
    dir="$out/$1"
    graphics=LEGACY
    extra=
    if test "$1" = stocktake; then
        echo "8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82  $ZXING" | shasum -a 256 -c - || return 1
        javac --release 11 -cp "$ANDROID_HOME/platforms/android-35/android.jar:$ZXING:$out" \
            -proc:none -d "$out" android/stock/*.java || return 1
        graphics=NATIVE
        extra=:$ZXING
    fi
    case "$1" in apple-text|apple-vectors|apple-images|tier2-text|surface-meter|badge|frame|live-video|surface-terminal|web-fixture|chat|sdui-demo|fieldbook|files|shop|caltrain|duo-lab) graphics=NATIVE ;; esac
    mkdir -p "$dir"
    if test "$1" = sheet; then
        "${BUN:-bun}" sheet.mjs "$dir/sheet.js" || return 1
        (cd "$dir" && "${BUN:-bun}" -e '
            import "./sheet.js";
            const {calculate,sortRows,stock}=globalThis.exactSheet;
            const text="2\t3\n1\t1";
            const cell={row:0,column:0,text:"=B1+3",fill:"",height:1,width:1};
            const order=sortRows(["2","1"]);
            const sorted={...cell,height:2,text:order.ascending,fill:"sort"};
            const table=edits=>calculate(text,edits,false,[],0);
            if (!calculate(stock,[],false,[],0).rows.length) throw Error("Missing Stock.tsv");
            await Bun.write("replies.json",JSON.stringify({input:{text,csv:false},
                order,initial:table([]),sorted:table([sorted]),edited:table([cell])}));
        ') || return 1
    fi
    build/contract --target android "$source" > "$dir/app.h" || return 1
    cc -std=c23 -shared -fPIC -I. -I"$dir" -I"$out" -I"$JAVA_HOME/include" \
        -I"$JAVA_HOME/include/linux" exact.c android/bridge.c -lm -o "$dir/libexact.so" || return 1
    cases=false
    if test "$1" = koma; then cases="false true"; fi
    for button in $cases; do
        java -cp "$out:$deps/*$extra" -Dcontract="$1" -Djava.library.path="$dir" \
            -Dkoma.button="$button" -Drobolectric.graphicsMode="$graphics" \
            -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
            org.junit.runner.JUnitCore "dev.exact.c23.$suite" || return 1
    done
}
errors=0
for name in persist hello forma-starter apple-text apple-vectors apple-tabs product-tabs \
            apple-alerts apple-appearance apple-fields tier2-text process-identity apple-images \
            surface-meter apple-list apple-navigation studio apple-gestures stocktake badge frame \
            navigation-forms koma sentry form-check reading-room live-video surface-terminal web-fixture notes \
            local-chat chat player sdui-demo fieldbook files sheet shop caltrain duo-lab; do
    echo "$name"
    run_widget_test "$name" || errors=1
done
test "$errors" = 0
```

The separate persist case preloads SharedPreferences and opens the
Activity. It checks that an invalid field keeps its default, a refused
action leaves storage intact and an accepted edit updates the JSON values.

The Surface Terminal and Web Fixture checks draw the sample log and
the two bundled SVGs with Android's native graphics library. The suite
also checks four-pane capacity, zoom, scroll, the measurement grid,
query and fragment navigation, local validation and all five feed updates.
Notes reads its test responses from `apps/notes/data`. Its mock connections
cover retries, drafts, edited and empty PATCH bodies, failed saves, the
list refresh and cancellation on Back without resolving the example host.
Local Chat uses an in-memory socket for model discovery, failure and
retry, a single answer, a chunked reply split within a UTF-8 character
and stopping a pending stream. Clipboard and document-picker interactions
stay in Robolectric.
Chat history reads a generated 40-message conversation and writes
the starred note through in-memory content streams. It checks cancellation,
retry, keyboard navigation, search, a matched line outside the viewport,
switching views and a small embedded PNG.
Player uses a simulated picker, three synthetic track descriptors and
mock MediaPlayer callbacks. It checks transport controls, keyboard seeks,
bookmarks, track order, video sizing and an in-memory M3U8 export. Actual
device codecs and audio output remain untested.
SDUI Demo exercises the feed sections, scratchpad, fallback, three mortgage
sliders, chart scrubbing, quiz, diagram and closed artifact preview.
The test draws the chart and pipeline into Android bitmaps.
Fieldbook uses Robolectric's temporary app directory for note creation,
draft recovery, saves and deletion. The suite also exercises notes in
the virtual list, Markdown preview, the focus timer and narrow windows.
Files receives synthetic cursors, UTF-8 text and a generated PNG from an
in-memory document provider. The test covers cancellation, retry, folders,
multi-selection, clipboard, text search, Markdown, images and pagination.
The real Android storage picker and provider permissions need a device.
Sheet needs Bun for its local test data. The suite compiles and runs the
original TypeScript using Stock.tsv and a synthetic two-row table, then
replays the table's replies in place of Robolectric's inactive WebView.
The test covers Shift selection, sorting, formula editing, keyboard
submission, undo, redo, copying, TSV export and discard confirmation.
The Android System WebView integration still needs a device.

Shop exercises the local catalog and search lists, paging, sort, navigation,
the original JKT-12 example via both submission paths, photo geometry,
variant selection and cart quantities. It checks that checkout cannot open
an external activity and that the HTTP request queue stays empty.

Caltrain checks the seeded Mountain View board, map geometry and train pixels,
the clock, artwork selection, fanned cards, station search, hover and focus,
the Palo Alto route and the Android deck card. A simulated permission grant
exercises starting, delaying and ending a departure notification.

Duo Lab exercises continuous and simulated split viewports, item selection,
independent pane controls, scroll positions, reflow, note editing, sheet
resize, keyboard focus, measured positions, navigation and dialog actions.
The guide tests switch list modes, round-trip a query through navigation
and check the local WebView's access restrictions. They do not execute its
inset script or use a physical hinge.
Physical folding and on-screen keyboard behavior still need device coverage.

Robolectric exercises the actual Activity, Android widgets and compiled C23
runtime through JNI. These checks cover behavior and selected layout and
pixel properties. Device rendering, the software keyboard and visual
parity still need verification on Android hardware.

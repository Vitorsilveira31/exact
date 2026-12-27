# Android

The Activity creates Android views for the compiled Contract. Taps and edits
run the C23 actions through JNI on the UI thread. One process owns one document.
An `input` handler runs on each edit. A `change` handler runs on the editor
action or loss of focus. Rotating the device recreates the views and keeps
the committed C state. Process death resets it. Rows and columns use
LinearLayout inside a vertical ScrollView. FrameLayout holds overlaid
route panels. The C runtime selects the visible panel and current visit.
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
Use `APP=../apps/select-walk-fixture/app.contract` to check nested components,
slot content and the root's 240 dp top padding.

Use `APP=../apps/weather-now/app.contract` to build Weather Now.
It opens with Berlin's forecast. Typing at least two characters sends the
trimmed query to Open-Meteo. Selecting a city requests its forecast.
The APK requests the Internet permission only for Contracts using network access.
Worker threads fetch the HTTPS URLs provided by C with redirects disabled,
10-second connect and read timeouts and a 65,535-byte response limit.
The UI thread passes response bytes to C, which rejects stale replies.
Destroying the Activity cancels its workers. On recreation the new Activity
resumes pending requests.

`APP=../apps/theme-fixture/app.contract` loads the adjacent `app.forma`.
Enable Android's dark theme and tap Dim or Black to see the page and card
change. Swap pins exchanges the two dark previews in either system theme.
The C runtime resolves the tokens at each node. Android paints the gradient,
rounded border, shadows and SVG circle and animates the card color.

In `APP=../apps/forma-host/app.contract`, tap Flip the tone. The first
Android swatch adopts the pinned swatch's cool fill and ring. As in
[Hatches.kt](../../apps/forma-host/modules/android/Hatches.kt), the view
logs changed colors and lengths under `ExactForma`. The two `exact-swatch`
slots belong to the Apple module. Their boxes remain empty on Android and
the message counts stay at zero.

`APP=../apps/orientation-fixture/app.contract` exercises page and sheet
orientation locks. Open Dialog to hold the screen awake until you close
or cancel it. Opening a second sheet retains the one underneath, including
its lock when the new sheet has none. The C runtime selects the active
locks and Android requests the corresponding orientation. Device policy
can override the request. Robolectric checks requests and wake flags.
Physical rotation and display sleep require a device.

`APP=../apps/module-fixture/app.contract` reads the foreground location
permission state at startup. Tap Locate to request a position. Only
Contracts using the location provider declare fine and coarse permissions.
Android can grant approximate access. Like the
[original module](../../packages/geolocation/android/Geolocation.kt), the
adapter accepts a fix up to ten minutes old. Otherwise it requests a
single high accuracy fix, preferring fused location and falling back to GPS.
The app shows the coordinates or the module error on screen.

`APP=../apps/listen-fixture/app.contract` exercises the original
[unsupported branch](../../apps/listen-fixture/app.ts) on Android.
The buttons can change state and focus the page. Android does not host
the desktop Unix socket listener.

`APP=../apps/sparkline/app.contract` loads the 40 original market rows.
The ListView keeps a view tree per row, attaching the visible rows to
the window. The charts draw their paths and circles on Android canvases.
Freeze shows completed paths and holds the rings at the Contract's paused
phase. Tick updates every third series in place. Run resumes the animation.

`APP=../apps/motion-gallery/app.contract` packages the original GIF and
WebP files into the compiled document. ImageDecoder reads them from memory.
Android drives the animated drawables and the frame callbacks for the
Contract's transforms, colors and filter transitions. Switch to Shimmer
to see the twelve loading rows. The fixture timer runs after the first
frame callback. Image delays and filter edges may differ across decoders
and graphics backends.

`APP=../apps/svg-gallery/app.contract` draws all ten pages with Android
Canvas and Path. Page 6 tests taps on fills, strokes and groups. Tapping
the disc selects it through the decorative foreground. SVG viewports cache
their pixels until the document changes. Text shaping, turbulence and
lighting filters are approximations. The web-only foreignObject content
is skipped on Android.

`APP=../apps/update-lab/app.contract` samples both probes every 250 ms.
Tap Pause to try each probe separately. Increment, Reset and note edits
run through C. The Contract's original labels refer to its TypeScript
and Rust source values. The APK performs both calculations in C and
contains neither runtime. Rebuild after changing those files. The APK
does not watch the project or hot reload the app.

`APP=../apps/variable-type/app.contract` uses the bundled Roboto Flex
subset. Drag on the pad or focus it and press the arrow keys. Shift
steps farther and Home recenters. Hold the poster to change weight and
slant. Android measures each line after setting its font axes, then
slides it by half that width. Turning off animations in Android before
launch suppresses the poster motion. Android clips rounded corners with
a round rectangle.

`APP=../apps/video-player/app.contract` plays the bundled ten-second
silent H.264 study through MediaPlayer and a TextureView. Tap the image
to show Android playback controls. The text field, Done and the keyboard
resize the layout while the decoder stays attached. Full screen moves the
picture into a dialog and Back returns it to the page. The APK declares
Internet access for the two HTTPS samples. Only selecting a remote source
opens it. Remote HLS and codec support depend on the Android device.

`APP=../apps/carousel/app.contract` uses native horizontal and vertical
scroll views. Far jumps 100,000 logical pixels in the 25,000-card strip.
Eager builds all 2,000 comparison cards. Feed contains independent
strips and inboxes. Virtualized lists copy only rows intersecting their
viewport, including after a jump. The C runtime provides the actual row
offsets, including variable widths and vertical margins.

`APP=../apps/stream-fixture/app.contract` reads only the original fixture
endpoints at `127.0.0.1:4340`. Run the
[fixture server](../../apps/stream-fixture/serve.mjs) on the development
computer and use `adb reverse tcp:4340 tcp:4340` for an attached Android
device. The APK declares Internet access. Its socket transport accepts
the local HTTP byte stream and binary WebSocket messages, with a bounded
buffer per stream and no redirects. C parses the AVCC and SEMU frames.
As in the original app outside its test agent, no codec runs. Stop closes
the connections.

`APP=../apps/textflow/app.contract` uses Android's serif font and the
line intervals calculated by C around circles, rectangles and polygons.
Try the seven scenes, drag any circle on the first page and toggle the
paper color or type size. Article measures its three paragraphs in order
to position the next paragraph alongside the quote. Line breaks depend
on the Android font and may differ across devices.

`APP=../apps/geofence-fixture/app.contract` uses Android's
`LocationManager` proximity alerts. The original package uses Play
Services. Here availability follows the device's location service. The
station switch or Add a fence starts the foreground permission request.
To enable alerts, grant precise location and choose Allow all the time in
the app's Android settings, then tap again. The adapter never requests
background permission automatically. The first registered watch can ask
for notification permission. A private receiver forwards crossings to C
and posts the Contract's arrival notification when allowed.

The APK keeps named regions in private preferences. Turn the station
switch off to cancel that watch. Clearing app data removes the fixture's
saved regions. Android can delay alerts or discard registrations after a
reboot. This experiment does not re-register them on boot.

`APP=../apps/activity-fixture/app.contract` uses ongoing notifications
for departures. The first start can request notification permission on
Android 13+. Each post is checked against the active notifications.
End first cancels immediately and End first, kept shows the final state
for up to four hours. Alert has no Android mapping and is refused. The
SDK 35 adapter uses progress and elapsed-time notifications and does
not request Android 16 promoted updates or status-bar chips.

`APP=../apps/completion-storm/app.contract` talks only to the example's
loopback HTTP servers. When they run on the development machine, use
`adb reverse tcp:4319 tcp:4319` and `adb reverse tcp:4320 tcp:4320`.
Two workers read held data and a separate worker handles control requests
so Inspect and Release can run during a wave. Replies are capped at 4 KiB.
Leaving a wave closes its sockets and C ignores obsolete replies.

`APP=../apps/contacts-calendar-fixture/app.contract` asks for contacts and calendar
read access on launch. It reads up to 100 contact names and 500 occurrence
titles in the Contract's interval, observes changes and refreshes on resume.
The picker uses the system email picker for one contact on SDK 35. Save
asks for write access and inserts the sample into the first visible,
writable primary calendar. The editor opens a separate system sheet.
Full access returns the current status, as in the Android package.
Each projected response is bounded to 65,535 bytes.

`APP=../apps/map-demo/app.contract` uses the OpenStreetMap template
and attribution declared for the web in the original app.json. This
adapter draws the tiles and markers with Canvas, without the original
Android Google Maps SDK or its key. It supports pan, pinch, arrow keys,
wheel and +/- keys, the four store markers, selection and price badges.
It loads visible tiles over HTTPS, honors HTTP cache headers, and keeps
the controls usable if a tile fails. The background, labels and gestures
can differ from the Google Maps renderer.

`APP=../apps/unsaid/app.contract` exercises the host defaults for
headings and text, nested scrolling, accent colours, inputs, dialogs,
anchored popovers and menus. The app's explicit actions can request
haptic feedback, copy text, show a share sheet or open a URL. Phone
links open the dialer and email links open the mail composer.

`APP=../apps/messages-stress/app.contract` uses the C synthetic record
provider. The default manual mode materializes a page of 100 messages.
The virtualized modes use an Android ListView, with measured text, reply
actions, long press, rightward swipe, edge paging and tail following.
Eager mode constructs the selected records on each revision. Up to
1,000 records also get individual native view trees. Above that limit
ListView recycles the views to bound Android heap use. This changes
the cost of the largest eager runs compared with the Rust renderer.

`APP=../apps/large-live-list/app.contract` opens a local fixture by
default. Prepare a conversation and use the offline controls to queue,
replay and inject messages. The app keeps a compact snapshot in its
private no-backup directory using AtomicFile. It skips writes when a
previous snapshot cannot be read. Set `MESSAGE_SOCKET=ws://127.0.0.1:4646`
at build time to enable the optional loopback WebSocket variant. Use
the same port as the local fixture. Each port uses its own file. Only
socket builds declare Internet access for this example.

`APP=../apps/typetour/app.contract` embeds the seven original Exposure
Sans and Exciting Lilt font faces. The display screen uses a decimal
slider, and the device date and time pickers commit changes to C.
The Activity applies the system insets once around the route stack.

`APP=../apps/shared-elements/app.contract` uses the six embedded JPEGs in a wrapping grid
and virtual list of 200 rows. A matching sharedElement starts a damped
spring at the previous view's on-screen rectangle, including when reversing
or seeking to an unmounted row. The same muted decoder and counter move
between a card and detail until removal. Leaving a tab parks its player.
Page transitions use Android view transforms and an outgoing snapshot.
Fullscreen Zoom uses an Android page transition. Image cropping and text
scaling during the spring can differ from the Apple compositor.

`APP=../apps/canvas-gallery/app.contract` draws the original 34 named surfaces on
transparent Android bitmaps. The six pages include the retained drawing
sequences, Exposure Sans, the bundled PNG and post-action captures. C
validates paths and formats the status record. The current encoded PNG
or JPEG stays in memory until the next successful capture or recreation.
The drawing code implements these fixtures specifically. Font baselines,
shadows, color conversion and the API 30 radial gradient can vary from
browser rendering.

`APP=../apps/reflow/app.contract` displays the seven studies using Exposure Sans.
C provides the positions, article chunks, measurements, glyph rows and
scroll window. Android lays out and paints the text, intersects line bands
with the exclusions in C and clips the illustrated manuscript. A timer tick
updates only the moving spheres or ASCII rows. Shaping, line breaks and
card heights can differ from the predictions in a footer.

The original `APP=../apps/windows-desk/app.contract` is easiest to operate on
a tablet or in landscape. The sample actions, multiline editor, document
title, dirty state, pin state and New action run in C. The font selector
keeps its selection but has no handler to change the typeface. The Windows
presenter's file dialogs, persistence, menus and always-on-top behavior
are absent. Save As runs only the Contract's `saved` action, which clears
the dirty indicator without writing a file.
For an Intel emulator, pass `ABI=x86_64` to Make and install
`c23/build/android/x86_64/exact.apk`. Both builds target Android 11 or newer.

The APK uses a local test key under `c23/build/android`. Cleaning that directory
changes the signing key. To replace an installed copy after a clean build,
uninstall the old test app first. All Contracts use the same application ID.
This is a development package only.

## Rendering and tests

The [Rust host](../../host/android/README.md) records a paint stream for
the Kotlin reader and shapes its own text. The C23 host uses Android
widgets. It uses the original Material geometry for radio and checkbox marks,
segmented buttons, filled text fields, button defaults and bars, plus
Android 14's system palette roles when available. Earlier versions use
Exact's baseline palette.
Android measures text, places the cursor and animates presses. Font metrics,
touch areas, focus transitions and wrapping can differ. Simple buttons and
their text share a single view and a single testId. Rich list buttons
preserve the child views and text styles inside one clickable row.

The Material app's launcher shows its original instructions. The C23 host
builds each specimen directly. For example, use
`make -C c23 android APP=../apps/material-specimens/specimens/checkbox-checked.contract`.
It does not load another plan through `x_plan`.

Build `top-app-bar-up.contract` from the same folder and press Open.
The title changes from Library to Detail. Tap the Up arrow or use system
Back to return to Library. The system Back callback is active only while
a route can be popped. In `navigation-bar.contract`, tap Home, Starred
or Settings to switch panels. The 64 dp top app bar and 80 dp navigation
bar use [the original presenter metrics](../../host/painted/src/presenter/bars/look.rs).
The C23 adapter does not implement route transitions or predictive
Back progress.

[Run the widget tests](tests/README.md) for actions, UTF-8 input, computed
IDs, offline Weather Now responses, theme changes, orientation locks,
simulated location permissions, listener controls, SVG charts and tiles, animation
and the Material specimens.
These checks do not establish pixel parity.

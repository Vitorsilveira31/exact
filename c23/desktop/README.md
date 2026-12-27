# C23 desktop hosts

Run these commands from the repository root. Use GNU Make and a C23 compiler
such as GCC 14. Both builds compile the same Contract file into the executable.
Change `APP` to another path relative to `c23/`, then rebuild.

## Linux

Install GTK 3 development files and pkg-config (`libgtk-3-dev` and
`pkg-config` on Debian). Run in a Wayland or X11 session.

```sh
make -C c23 linux
c23/build/exact-linux
make -C c23 linux APP=../semantics/corpus/counter.contract
c23/build/exact-linux
```

The first command builds the original `apps/hello/app.contract`. In the
counter, click Inc and then Add. The label should read `hi!: 7 (14)`.
To check text editing, build with
`APP=../semantics/corpus/actions/input-change.contract`. Type Ada, press
Tab, type Lovelace and press Tab again. The labels should read
`Ada Lovelace` and `last 2`. A field with `change=` commits the edit on
Enter or loss of focus. A field with `input=` sends each edit. For nested
components and slots use `APP=../apps/select-walk-fixture/app.contract`.

Weather Now also needs libcurl development files (`libcurl4-openssl-dev`
on Debian). Make links libcurl only for apps with declared sources.

```sh
make -C c23 linux APP=../apps/weather-now/app.contract
c23/build/exact-linux
```

Launching Weather Now sends the Berlin forecast request to Open-Meteo.
Entering at least two characters sends a city search. Click a result
to load its forecast. The GTK host runs HTTPS GET requests in workers,
rejects redirects and non-2xx responses, and limits each transfer to
10 seconds and 65,535 bytes. Editing a search cancels its previous
request. The Contract controls loading, errors and retry.

For the theme fixture, try the two startup schemes separately.

```sh
make -C c23 linux APP=../apps/theme-fixture/app.contract
GTK_THEME=Adwaita c23/build/exact-linux
GTK_THEME=Adwaita:dark c23/build/exact-linux
```

In the dark scheme, Dim and Black change the page, card, text, shadows,
gradient and SVG circle. Swap pins exchanges the two dark previews in
either scheme. GTK uses a rounded box shadow for the gradient's drop
shadow. GTK paints SVG circles and polylines with Cairo.

With `APP=../apps/sparkline/app.contract`, scroll the 40 market rows,
click Freeze, Tick and Run. Tick changes selected prices and paths.
Run restarts the stroke reveal and pulsing rings. The GTK frame clock
drives visible charts. All 40 rows stay mounted while scrolling.
The light and dark tests sample the badges, labels and charts, compare
rasterized paths across Tick and check repainting after scrolling.

Motion Gallery needs the GTK GIF loader and the libwebp development
files (`libwebp-dev` on Debian). Make links libwebpdemux for apps
with embedded images.

```sh
make -C c23 linux APP=../apps/motion-gallery/app.contract
c23/build/exact-linux
```

Fixtures shows seven animated images, eight keyframe examples and four
filter transitions. Shimmer sweeps highlights across the twelve loading
rows. The window starts the sharpening timer after the first paint.
GTK decodes the embedded GIF and WebP bytes, preserving frame delays
and loop counts. Cairo animates a tile and its moving child, including
a filtered SVG circle. Filter support covers blur, grayscale and
drop shadow on those solid shapes. GTK clips content at tile bounds.

SVG Gallery (`APP=../apps/svg-gallery/app.contract`) also uses the
system GdkPixbuf SVG loader (`librsvg2-common` on Debian). Modern
versions of this shared system library contain Rust. Building the C23
host requires no Rust toolchain or Rust code from Exact. The SVG Gallery
build uses the embedded image flag because page 9 includes a PNG.

Try buttons 1 through 10. On page 6 click the disc, its background,
a bar and the line. The label updates even under the translucent veil.
GTK creates a separate SVG document for each tile, resolves local
gradients and imports symbols from the visible page. It samples paused
keyframes at their authored offsets. Native rendering omits the HTML
inside `foreignObject`. Text, blending, filter color spaces and rounding
may differ between SVG loaders. The GTK hit test handles the gallery's
untransformed rectangles, circles, groups and polyline strokes.

With `APP=../apps/update-lab/app.contract`, edit the note, click +1
and watch both results refresh every 250 ms. Pause reveals Run TypeScript
and Run Rust. The original labels and values remain in the UI. C handlers
perform both calculations. To pick up source changes, rebuild and restart
the app. This build has no live source replacement.

Variable Type (`APP=../apps/variable-type/app.contract`) uses Fontconfig
(`libfontconfig-dev` on Debian) and Pango. The embedded Roboto Flex subset
is registered for the running app from a private temporary file, which
is removed on exit. Drag the pad to change the font axes, use the arrows
with or without Shift, or press Home. Hold the poster to change its
weight and slant. Resize the window to change the number of rows.
Turning off GTK animations disables the arrival and continuous slide.
The GTK host uses circular arcs for rounded corners. It exposes the
poster and pad as an image and slider. The rows and handle are painted
inside those widgets.

Unsaid (`APP=../apps/unsaid/app.contract`) uses GTK entries, text
views, sliders and popovers. Use Alt+Left or the Back key to leave a
page. On the surfaces page right-click or hold the row for its menu.
The list mounts visible rows on demand. Its strip and nested scroller
use GTK's native adjustments. The colours page follows the current
scheme and the authored accent.

GTK can copy to the clipboard or ask the desktop to open a web, email
or telephone link. Share offers Copy and Email in a dialog. Email only
opens a composition window. Linux has no standard vibration effect.
The tests replace the clipboard, URI handler and share dialog with
in-memory receivers.

Map Demo (`APP=../apps/map-demo/app.contract`) needs libcurl. The
Linux host draws the web module's Web Mercator map with Cairo, following
the app's OpenStreetMap tile URL and attribution. While connected it
requests visible tiles over HTTPS, two at a time, and caches them for a
week under the user cache directory in `exact/osm`. With no network
or cached tiles, the markers remain interactive against a plain ground.
The host never requests device location.

Drag to pan, use the wheel or zoom buttons, or focus the map and use
arrow keys and +/−. Tap a marker, switch Prices and Pins, then select a
store with a button. Only a change of selection on the map increments
the counter. The host renders the example's pins and badge labels.
It does not implement custom marker images or other tile providers.

Textflow (`APP=../apps/textflow/app.contract`) uses Pango to lay out
the original paragraphs inside the free spans of each line. Try dragging
a circle and cycling through all seven scenes. Pause freezes the motion.
Switch to Article, increase the type size and narrow the window to check
the changing paragraph heights. Linux uses the installed serif font.
Font metrics and wrapping can differ across systems.

Video Player (`APP=../apps/video-player/app.contract`) needs `ffmpeg`
and `ffprobe` on the run-time PATH. GTK starts at the original macOS
window size, 720 × 820. Playback starts with the embedded silent clip.
The host writes a private temporary copy and removes it on exit or
source change. FFmpeg supplies muted frames at 24 fps with a maximum
long edge of 1080 pixels. GTK buffers the current and next frames.

Use the app's controls or hover the picture for play/pause, seeking
and full screen. When the picture has focus, Space toggles playback
and F toggles full screen. Escape returns to the page. Enter in the note
focuses Done. Resizing below 700 px moves the controls below the title.
Choosing either online example starts an HTTPS request to that source.
Remote decoding depends on the installed FFmpeg protocols and codecs.

With `APP=../apps/carousel/app.contract`, Far jumps 100,000 pixels
along the 25,000-card strip. Use the wheel, drag, arrows, Home or End
to scroll. Feed shows posts with their own strips and inboxes. Down
and Top move through the feed. A horizontal wheel gesture or Shift
plus the wheel scrolls a nested strip.

GTK keeps the viewport at window size and positions rows relative to
the current offset. Virtualized lists build GTK widgets only for the
visible range. Eager constructs all 2,000 cards or all 200 posts. Each
nested list mounts when its post enters the viewport and then follows
its own eager or virtualized mode.

Completion Storm (`APP=../apps/completion-storm/app.contract`) needs
libcurl. Run `bun apps/completion-storm/fixture.mjs --api-only` in a
separate terminal from the repository root. GTK accepts only the
fixture's loopback URLs for this app. Two workers hold data requests
on port 4319. An ordered control worker on 4320 handles admission,
inspection and release. Response bodies are limited to 4096 bytes.
Replacing or leaving a wave cancels the active reads and drops stale
tickets. Close the app and stop the fixture after testing.

Stream Fixture (`APP=../apps/stream-fixture/app.contract`) needs libcurl
7.86 or newer built with WebSocket support. With the sample server on
127.0.0.1 port 4340, choose a mode to connect to one or three local
feeds. Stop closes the connections while the square keeps turning.
The host accepts only the three loopback URLs from the Contract data,
disables proxies and redirects and feeds HTTP slices and WebSocket
message boundaries to C. As in the original app outside its test agent,
the frames are parsed without decoding their video.

The original `APP=../apps/forma-host/app.contract` has an Apple swatch
and an Android hatch. Linux leaves their slots empty and both message
counts at zero. GTK exposes their local Forma colors through
`gtk_style_context_lookup_color`. For example, the `swatch.fill` token
is named `exact_swatch_fill`. Flip the tone changes that color on the
window's slots while the pinned slots keep their cool palette.

For tab navigation, build with
`APP=../apps/material-specimens/specimens/navigation-bar.contract`.
Click a destination or move focus with Left and Right and press Space.
For a stack, use `APP=../apps/material-specimens/specimens/top-app-bar-up.contract`.
Click Open to push Detail. Use Alt+Left, the Back key or mouse button 8
to return to Library. Linux renders the header and tabs in the page,
as described in [the desktop bar rules](../../host/painted/src/presenter/bars.rs).
The active page fills its stack. Arbitrary overlapping layers and
animated transitions are still unsupported.

With `APP=../apps/orientation-fixture/app.contract`, try Landscape screen,
Dialog and Sheet → Sheet over it. Close or Escape dismisses the top
layer and restores focus. The upper sheet receives input while the page
below stays mounted. GTK wraps buttons in aligned columns, which can
change their spacing. The runtime computes orientation and screen wake
requests. Like the original Linux host, this build leaves display rotation
and idle behavior to the system.

With `APP=../apps/module-fixture/app.contract`, the Linux host uses
[`@exact/geolocation`'s substitute](../../packages/geolocation/exact.json).
The initial state is `prompt`. Locate displays `error POSITION_UNAVAILABLE`.
The package has no Linux location provider. No device location is read.

With `APP=../apps/geofence-fixture/app.contract`, Linux reports
`status: false unknown`. The package has no Linux geofencing provider.
The Contract hides the switch and Add a fence, and no location or
notification request runs.

With `APP=../apps/activity-fixture/app.contract`, Linux shows the
current route and press count. To try the detail link, run
`c23/build/exact-linux --route=/detail`. Linux has no Live Activities
integration, so the Contract keeps its activity buttons hidden.

With `APP=../apps/contacts-calendar-fixture/app.contract`, both Linux
statuses show `prompt unknown`. This is the permission state and access
level after applying the packages' Linux overrides. The providers are
unavailable. The fixture's actions return errors and its results stay
empty. They never access contacts or calendars.

Launching `APP=../apps/listen-fixture/app.contract` starts a local Unix
listener at `/tmp/exact-listen-fixture/echo.sock`. This build accepts only
that path, inside a user-owned private directory (0700), and clients with
the same effective UID. Stop closes its connections. Takes over lets a
second instance replace the listening socket. Existing clients stay with
the first instance, which resumes after the second removes its socket.
Linux uses a 30-second first-line timeout, 16 clients and a 950-byte UTF-8
line limit. The fixture echoes ordinary lines, holds `later` for Answer
later and closes on `bye`. Focus presents the GTK window.

With `APP=../apps/windows-desk/app.contract`, try a sample, New document,
or editing the title and body. Save As clears the unsaved flag in the
Contract. It writes no file. Opening files, applying the font, making the
window stay on top and the Windows shortcuts belong to the original
Win32 adapter and are unavailable here. The C23 runtime accepts up to
1,023 UTF-8 bytes per input, including the multiline editor.

The Linux painter uses the neutral column of `kernel/tables/schema.json`
as described in `host/painted/src/paint/look.rs`. The GTK host mirrors a
subset of those colors and dimensions, including the 36 px control height
and 8 px control radius. GTK and Pango take over control drawing, focus,
font selection and wrapping. GTK boxes split extra space equally among
children with positive flex. The color scheme is chosen at launch.
These differences can affect appearance and layout.

GTK, Pango and their dependencies are shared system libraries. They count
toward installation space if the target does not already provide them.

### Run the original fixtures under Xvfb

Install `xvfb` and `xauth`. This loop compiles unmodified Contract sources
and drives the GTK window. It checks text, UTF-8 input, button actions,
tab selection, route changes, Back, dynamic IDs, visibility, accessibility
and geometry. It compares widget
values with the original fixtures' expectations. There is no screenshot
comparison with the Rust Linux renderer. Hello and Select Walk declare
only Apple hosts, and the semantics corpus has no Linux app shells.

```sh
(
  cd c23 || exit 1
  make build/contract || exit 1
  out=build/gtk
  mkdir -p "$out" || exit 1
  cc -std=c23 -DEX_GTK_TEST -I. $(pkg-config --cflags gtk+-3.0) \
    -c desktop/linux.c -o "$out/linux.o" || exit 1
  cc -std=c23 $(pkg-config --cflags gtk+-3.0) \
    -c desktop/linux-test.c -o "$out/test.o" || exit 1
  errors=0
  for name in hello select-walk-fixture material-specimens windows-desk orientation-fixture module-fixture geofence-fixture activity-fixture contacts-calendar-fixture update-lab \
              counter input-change testid-dynamic when-else \
              checkbox-checked checkbox-unchecked filled-button filled-button-disabled filled-button-icon \
              icon-button icon-button-outlined icon-button-tonal icon-toggle-checked outlined-button \
              radio-selected radio-unselected segmented-buttons text-button text-button-icon \
              text-field-disabled text-field-empty text-field-filled text-field-focused \
              tonal-button tonal-button-disabled navigation-bar top-app-bar top-app-bar-up
  do
    case "$name" in
      hello|select-walk-fixture|material-specimens|windows-desk|orientation-fixture|module-fixture|geofence-fixture|activity-fixture|contacts-calendar-fixture|update-lab) file=../apps/$name/app ;;
      counter) file=../semantics/corpus/counter ;;
      input-change) file=../semantics/corpus/actions/$name ;;
      testid-dynamic|when-else) file=../semantics/corpus/views/$name ;;
      *) file=../apps/material-specimens/specimens/$name ;;
    esac
    build/contract "$file.contract" > "$out/app.h" &&
    cc -std=c23 -I"$out" exact.c "$out/linux.o" "$out/test.o" \
      $(pkg-config --libs gtk+-3.0) -lm -o "$out/test" &&
    G_DEBUG=fatal-warnings xvfb-run -a "$out/test" "$name" || errors=1
    if [ "$name" = activity-fixture ]; then
      G_DEBUG=fatal-warnings xvfb-run -a "$out/test" --route=/detail activity-detail || errors=1
    fi
  done
  for name in theme-fixture forma-host sparkline
  do
    build/contract "../apps/$name/app.contract" > "$out/app.h" &&
    cc -std=c23 -I"$out" exact.c "$out/linux.o" "$out/test.o" \
      $(pkg-config --libs gtk+-3.0) -lm -o "$out/test" &&
    GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a "$out/test" "$name" &&
    GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a "$out/test" "$name-dark" || errors=1
  done
  exit "$errors"
)
```

The Motion Gallery test samples GIF and WebP frames, keyframes and
filters at controlled times. It also checks the real timer, frame clock
and page buttons. The SVG test samples all ten pages and sends pointer
events to the interactive elements on page 6.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  for name in motion-gallery svg-gallery
  do
    build/contract "../apps/$name/app.contract" > build/gtk/app.h
    cc -std=c23 -DEX_GTK_TEST -DEX_MOTION_HOST -I. -Ibuild/gtk \
      desktop/linux.c desktop/linux-test.c exact.c \
      $(pkg-config --cflags --libs gtk+-3.0 libwebpdemux) -lm -o "build/gtk/$name"
    G_DEBUG=fatal-warnings xvfb-run -a "build/gtk/$name" "$name"
  done
)
```

Type Tour registers all seven bundled faces under process-local names.
The GTK host opens at the phone-sized 402 × 874 dimensions from app.json,
with native date/time editing, switches, a scheme menu and a keyboard
slider. The driver visits each route and all six conversations, checks
the slider increment, returns through Settings, validates date edits and
sends drafts using both Enter and the button.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/typetour/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_TYPE_TOUR_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 fontconfig) -lm -o build/gtk/tour
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/tour typetour
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/tour typetour
)
```

The Variable Type test checks the selected font, bitmap changes,
accessibility description, pointer drag and cancellation, holding,
keyboard controls, viewport changes and reduced motion.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/variable-type/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_TYPE_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 fontconfig) -lm -o build/gtk/type
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/type variable-type
)
```

The Video Player test decodes the bundled movie, waits for actual frame
changes and a complete loop, checks pause, seeks, progress, focus, full
screen and resizing. Online choices exercise the error path locally
without starting a network request.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/unsaid/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_LIST_HOST -DEX_SURFACES_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/unsaid
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/unsaid unsaid
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/unsaid unsaid-dark

  # Synthetic tiles only. Neither test reads the cache or accesses the network.
  build/contract ../apps/map-demo/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_MAP_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm -o build/gtk/map
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/map map-demo
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/map map-demo-dark

  build/contract ../apps/textflow/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_FLOW_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/flow
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/flow textflow

  build/contract ../apps/video-player/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_VIDEO_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/video
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/video video-player
)
```

Reflow uses its three bundled Exposure Sans faces. The C runtime supplies
line breaks and available intervals. Pango shapes each span and Cairo
draws the illustrations. The wall uses a logical scroll adjustment and
only mounts the short window of cards selected by the app. The GTK test
covers all seven scenes. It checks the heights of the 36 masonry cards
before and after Shuffle, dragging the dragon and the magazine handle,
the animated and paused rows, scrolling and resizing the wall, and text
fit in the spread from 360 to 1,200 logical pixels.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/reflow/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_FLOW_HOST -DEX_REFLOW_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 fontconfig) -lm -o build/gtk/reflow
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/reflow reflow
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/reflow reflow-dark
)
```

Canvas Gallery draws the original six pages with Cairo and Pango. It
keeps a context per mounted canvas and uses the bundled fonts and PNG.
Font metrics, antialiasing and shadow blur can differ between renderers.
The GTK host encodes PNG and JPEG in memory and decodes the current
capture for the preview. The app's `app:/tmp/` paths never resolve to
host files. The tests check the rendered tiles, retention and resize,
image encodings, dimensions, transparency and rejected captures at two
display scales.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/canvas-gallery/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_CANVAS_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 fontconfig) -lm -o build/gtk/canvas
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/canvas canvas-gallery
  GDK_SCALE=2 GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/canvas canvas-gallery
)
```

Shared Elements uses the original JPEG assets, a 200-row virtualized
photo list and two independent, muted FFmpeg players. Each video keeps
its decoder when the app moves the portal to a new destination. Like
the original Linux sample, a shared element appears at its destination
without a flight. The test covers all eight tabs, scrolling to unseen
destinations, tasks, route history, playback continuity, counters and
removal. It requires `ffmpeg` and `ffprobe` on PATH.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/shared-elements/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_SHARED_HOST -DEX_LIST_HOST -DEX_VIDEO_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/shared
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/shared shared-elements
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/shared shared-elements
)
```

Large Live List saves a private, versioned snapshot under
`$XDG_DATA_HOME/exact/large-live-list` (normally
`~/.local/share/exact/large-live-list`). Fixture and socket modes use
separate files. For socket mode, set `MESSAGE_SOCKET` to the loopback
URL printed by the original app's `socket.mjs` when building. The GTK
host uses libcurl 7.86+ with WebSocket support and disables redirects
and proxy discovery. The tests redirect to a private ephemeral listener
and use disposable storage in both modes. They exercise paging, unread
counts, relaunch, offline replay, duplicate frames, a gap, reconnect
and a server acknowledgement of a queued send.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  for url in "" ws://127.0.0.1:48732; do
    MESSAGE_SOCKET="$url" build/contract ../apps/large-live-list/app.contract > build/gtk/app.h
    cc -std=c23 -DEX_GTK_TEST -DEX_LIST_HOST -DEX_HISTORY_HOST -DEX_LIVE_LIST_HOST -I. -Ibuild/gtk \
      desktop/linux.c desktop/linux-test.c exact.c \
      $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm -o build/gtk/live
    G_DEBUG=fatal-warnings xvfb-run -a build/gtk/live large-live-list
  done
)
```

Messages Stress keeps variable-height rows aligned by key and follows
the tail until the user scrolls away. Manual and eager modes build and
retain the entire supplied page of text records in C. Virtualized mode
keeps keys and height estimates outside the viewport. All modes allocate
native GTK widgets only inside the viewport to avoid X11 coordinate
limits. Eager mode therefore measures record construction and retention
without allocating 100,000 GTK widget trees. The test covers all four
modes up to that size, keyboard paging, reply buttons and gestures,
timed updates, local echo and the Unicode draft limit.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/messages-stress/app.contract > build/gtk/app.h
  cc -std=c23 -O1 -DEX_GTK_TEST -DEX_LIST_HOST -DEX_HISTORY_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/history
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/history messages-stress
)
```

The Carousel test compares virtualized and eager pixels, inspects the
mounted widget counts, jumps to the last card and scrolls a nested
inbox separately from the feed.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/carousel/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_LIST_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/carousel
  GTK_THEME=Adwaita G_DEBUG=fatal-warnings xvfb-run -a build/gtk/carousel carousel
  GTK_THEME=Adwaita:dark G_DEBUG=fatal-warnings xvfb-run -a build/gtk/carousel carousel-dark
)
```

The Stream Fixture test uses its own temporary loopback port, synthetic
AVCC and SEMU payloads and real HTTP and WebSocket connections. It covers
the spinner, split writes, single and mixed feeds, Stop and refusal to
follow a redirect.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/stream-fixture/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_STREAM_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm -o build/gtk/stream
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/stream stream-fixture
)
```

The listener test uses an isolated temporary directory and local clients.
It checks framing, deferred answers, disconnects, overflow, takeover
and refusal to replace a regular file.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/listen-fixture/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_LISTEN_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0) -lm -o build/gtk/listen
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/listen listen-fixture
)
```

The Completion Storm test uses a local mock, without opening network
connections. It admits 128 lanes, cancels a held wave, remounts,
inspects and releases it. It checks HTTP errors and oversized results,
then releases a smaller wave and closes with outstanding work.

The Weather Now test replaces the network transfer with local replies.
It covers the original failure and retry scenario in
[`app.test.contract`](../../apps/weather-now/app.test.contract), the
response size limit, search, replacing an unfinished query and choosing
a city. It uses the same GTK event loop and worker threads as the app.

```sh
(
  set -e
  cd c23
  make build/contract
  mkdir -p build/gtk
  build/contract ../apps/completion-storm/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_HTTP_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm -o build/gtk/storm
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/storm completion-storm

  build/contract ../apps/weather-now/app.contract > build/gtk/app.h
  cc -std=c23 -DEX_GTK_TEST -DEX_HTTP_HOST -I. -Ibuild/gtk \
    desktop/linux.c desktop/linux-test.c exact.c \
    $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm -o build/gtk/weather-now
  G_DEBUG=fatal-warnings xvfb-run -a build/gtk/weather-now weather-now
)
```

## Windows x64

Cross-compile with MinGW-w64 GCC on Linux. The host compiler builds the
Contract compiler. `WINCC` builds the Win32 executable.

```sh
make -C c23 windows WINCC=x86_64-w64-mingw32-gcc
```

On Windows, use a MinGW-w64 shell with Make and run
`make -C c23 windows WINCC=gcc CC=gcc`. Launch
`c23/build/exact-windows.exe`. To minimize output size with GCC, add
`-B CFLAGS="-std=c23 -Os -s"` to the Make command.

The Win32 host measures text with GDI, lays out rows and columns on
resize, and scrolls vertically. Controls use the system DPI at launch.
A narrow row can clip its controls. Input cue banners depend on the
Windows common controls version. The host has no dedicated UI Automation
bridge.

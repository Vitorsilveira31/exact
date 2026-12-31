# Exact 3 on Linux

The C23 compiler reads the original `apps/<name>/app.contract` and builds
a GTK 3 executable for that app. Run these commands from the repository
root in an X11 or Wayland session.

```sh
make -C c23 linux APP=../apps/apple-navigation/app.contract
c23/build/exact-linux
```

Use a C23 compiler such as GCC 14, GNU Make, pkg-config and GTK 3
development files. HTTP sources also need libcurl development files.
On Debian the packages include `libgtk-3-dev`, `pkg-config` and
`libcurl4-openssl-dev`. For vectors install the GdkPixbuf SVG loader
(`librsvg2-common`). A system copy of librsvg may contain Rust. Building
Exact and the app uses C23 and requires no Rust compiler or Cargo.

Change `APP` to select another contract. The default app is `hello`.
Set `GTK_THEME=Adwaita:dark` when launching the executable to try a dark
GTK theme. Font coverage, line breaks, button metrics and native symbols
depend on the system theme, fonts and image loaders.

The compiler bundles the declared font faces regardless of the root
component's name. GTK registers embedded families for canvas and reflow
views. Other apps that bundle fonts and request the viewport enter the
[poster renderer](gtk-type.h), which loads only the first face and
requires the poster's controls.

## GTK tests

Use an existing display or run the tests on a virtual X server. On Debian
the headless command requires `xvfb` and `xauth`.

```sh
xvfb-run -a make -C c23 test-linux
```

To run just the five [logical spacing cases](../README.md#logical-spacing),
use `xvfb-run -a make -C c23 test-linux-box`.
The [frame test](../tests/native-let-gtk.c) clicks the read button in
the upstream `let.contract` before and after increasing the container's
height. Run it with `xvfb-run -a make -C c23 test-linux-frame`.

The tests mount GTK widgets, send input and check the resulting text,
geometry, accessibility state and selected pixels. They substitute local
responses for HTTP and image requests. They do not open external links.
The checks cover the following interactions.

| App | Checks |
| --- | --- |
| `hello` | Rendered Hello world label |
| `forma-starter` | Four button styles and action count |
| `product-tabs` | Tab keys, toggles, progress, hidden promo and confirmation |
| `apple-alerts` | Cancel, guarded dismissal, disabled actions and sheet resizing |
| `apple-navigation` | Detail links, back, scroll, navigation bar and fitted sheet |
| `apple-tabs` | Product details, back, tab switching and modal cover |
| `apple-appearance` | Inherited pointer behavior, opacity, sticky headers, hover and scroll snapping |
| `apple-gestures` | Swipes, hold and drag, photo transform, drawer, scroll handoff and reorder by pointer, keyboard and menu |
| `apple-fields` | Focus, keyboard hints, placeholder and draft preservation |
| `apple-text` | Whitespace, wrapping, ellipsis, opacity and disabled text |
| `tier2-text` | Selectable inline runs, three column widths and right-to-left text |
| `apple-vectors` | Tint changes, paths, disabled buttons and row icons |
| `apple-images` | Local and remote image events, fitting, caching and retirement |
| `apple-list` | Search debounce, cancellation, two pages and virtualization |
| `studio` | Automatic refresh, responsive grid, selection, JSON edit and HTTP 409 |
| `stocktake` | Private inventory file, QR round trip, counts, invalid input, camera states and copy |
| `badge` | Original artwork, cancel, pan, zoom, rotate, crop, Escape and reset |
| `frame` | Original sample landscape, grid, countdown, shutter, color picker, retake and camera state changes |
| `navigation-forms` | Draft validation, discard dialogs, PATCH conflict and retry, checkbox, select and nested links |
| `koma` | One-shot action and local shortcut, simulated approval and cancellation |
| `sentry` | Display timing, coupon error, feedback association, anonymous message and transport retry |
| `form-check` | Independent form and reference, typing, click, page notice and result |
| `reading-room` | Embedded CSS and links, tabs and history, search, zoom, visibility, snapshot and docking |
| `live-video` | Chunked MJPEG, letterboxing, pointer events, pause, timeout and reconnect |
| `surface-terminal` | Generated log, drag, pinch, follow latest, pane limit and measurement grid |
| `web-fixture` | Original SVGs, guide fragments, product filters, cart, local form and timed packing feed |
| `notes` | Independent retry, retained draft, pin, cancelled read, failed and successful PATCH, cleared title and Back |
| `local-chat` | Model catalogue, review, request body, streamed UTF-8, cancellation, history, exports and leave confirmation |
| `chat` | Cancel and retry, three inline image formats, virtual lists, Markdown, starred notes, shortcuts and search matches |
| `player` | Local selection, playlist order, playback controls, seeking, video display, drag, keyboard and export |
| `sdui-demo` | Feed updates, scratchpad preservation, mortgage chart, quiz, formula, diagram and artifact preview |
| `fieldbook` | Note creation, editing, local recovery, search, 96-note pagination, Markdown preview, timer and conflicting writes |
| `files` | Private folder selection, paging, multi-selection, context menu, Markdown, text search and picture previews |
| `sheet` | Stock table, CSV parsing, aligned columns, range selection, editable formulas, sorting, copy, export and close confirmation |
| `shop` | Four pages of collections and search, item code entry, carousel, variant and basket changes, local checkout |
| `caltrain` | Board tick, line map, three materials, sky toggle, fanned departures, deck press and station search by name |
| `duo-lab` | All seven tabs, two segment layouts, resizing, draft and sheet height, dialog, popover, focus, local guides, scrolling and geometry |
| `surface-meter` | Cairo drawing, taps, pinch zoom, clamping and accessible percentage |
| `process-identity` | One stable UUID across refreshes in the same process |

`test-linux-fields` runs the [password contract](../../host/windows/tests/password.contract)
and [input hints](../tests/input-hints.contract) in GTK. It checks the
displayed text and the keyboard settings when a binding switches between
`password` and `text`. The same entry keeps its draft while hidden or
revealed. Passwords use GTK's password input purpose. Password fields and
`autocomplete="off"` suppress spelling and completion hints. GTK 3 lacks
GTK 4's additional `PRIVATE` hint for input methods.

The demo endpoints in the contracts can be placeholders. Launching
`apple-list`, `apple-tabs` or `apple-images` outside the harness requires
a responding service for the remote data. GTK loads photos from the
image fixture's loopback paths. Process identity is resolved locally.

Studio permits reads from `http://127.0.0.1:4740/board` and writes to
`/select/<name>`, `/deselect/<name>` and `/edit` on that same origin.
Names must be alphanumeric. The transport uses no redirects or proxies
for these routes. GTK does not import browser credentials. A server
requiring a browser session may refuse requests. The tests use an
in-process service substitute and never connect to a Studio server.

In Apple Gestures, use the grips to move items. Press Space, use the
arrows, then Enter to drop or Escape to cancel. Clicking a grip opens
the move actions. The original list has twelve rows. GTK mounts those
rows together and scrolls at the edges while dragging. Pinching uses
GTK's zoom gesture. The tests inject zoom events without a touch panel.

The original swipe card has a 64 px recognition threshold (`knee`)
and a 110 px motion target (`commit`). GTK restores the authored position
on release and dispatches the recognized swipe to the contract. Android
and Web keep the committed translation. GTK resolves percentage knees
against the allocated width at the start of each drag.

### Compare the native windows

For a visual check, build the same app with both toolchains. Use trusted
local executables with a stable, nonblank opening screen. The test runs
them as your user on a private Xvfb display with separate temporary home
directories. By default, it leaves network access unchanged. Hello works
offline.

To compare the opening view when remote reads fail, add `--offline` to
the comparison command. This mode requires Linux seccomp support and
`libseccomp.so.2`. Each client and its children can open only Unix sockets,
so local X11 remains available. The filter leaves Xvfb and the capture
tools unchanged. The check stops if it cannot apply the filter. Use
trusted binaries even in this mode. Local services remain accessible.

Install the matching Exact Linux presenter and GTK 4 for the Rust build.
The comparison also needs Python 3 with Pillow, ImageMagick’s `import`,
`xdotool`, `xvfb-run` and `xauth`. From the repository root, run

```sh
out=$(mktemp -d)
(cd apps/hello && exact build linux --out "$out")
make -C c23 linux APP=../apps/hello/app.contract
python3 c23/desktop/compare-linux.py "$out"/app-*/app c23/build/exact-linux --out "$out/screens"
```

The test compares every RGB pixel of the client area at the initial
window size and after resizing to 390×810 in light mode or 1024×810 in
dark mode. It fails on any size or pixel difference. Use `--scale 2`
to double the pixel dimensions while keeping the logical sizes. Omit
`--out` on the last command to skip saving the eight PNGs.

For an animated control such as the spinner in `product-tabs`, pass
`--reduced-motion` to disable GTK animations in both processes. This
compares the resting frame, including the indicator itself. Without a
scalable `process-working-symbolic` icon, GTK 3 uses its smaller built-in
spinner. To compare both hosts with the same Adwaita art, expose the
installed GTK 4 icon to both processes through a temporary XDG data
directory. Use the `out` directory from the example above and replace
`hello` with `product-tabs` in both build commands.

```sh
icons="$out/theme/icons/Adwaita/scalable/status"
mkdir -p "$icons"
gresource extract "$(pkg-config --variable=libdir gtk4)/libgtk-4.so.1" \
  /org/gtk/libgtk/icons/scalable/status/process-working-symbolic.svg \
  > "$icons/process-working-symbolic.svg"
XDG_DATA_DIRS="$out/theme:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}" \
  python3 c23/desktop/compare-linux.py "$out"/app-*/app c23/build/exact-linux --reduced-motion
```

#### Compare clicks

Add `--interact product-tabs` to the last command to select Reviews,
Open, Sort by price and Upload more before resizing. For `tier2-text`,
build that app and use `--interact tier2-text` to select 190, 270 and
330 pt after resizing. Run with `--scale 2` to repeat at double density.
Use `--offline --reduced-motion` for both examples.

Two other sequences use `--offline` with the default motion setting.
For `--interact forma-starter`, each of the three labeled buttons and
the add icon increments the count. For `--interact apple-vectors`,
the test changes the search icon twice, then disables and enables the
square icon. Build the matching example for each sequence.

The test compares the entire window after each click and fails if the
screen does not change. Open and Sort in dark mode are exceptions to
the change check because both clients render the same colors for both
states. They still have to match pixel for pixel.

By default the test waits for the overlay scrollbar to fade and
compares the resulting frames. An independent run with `--repaint`
resizes each window away and back after every click, preserving the
app's state. This distinguishes differences in partial redraws from
differences that remain after a full repaint.

The following X11 results count differing pixels after each click.
They exclude opening and resize checks.

| App and steps | Light 1× | Dark 1× | Light 2× | Dark 2× |
| --- | --- | --- | --- | --- |
| Product Tabs, Reviews / Open / Sort / Upload | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Tier2 Text, 190 / 270 / 330 pt | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |
| Forma Starter, task / note / list / add | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Apple Vectors, pressed / ready / disabled / enabled | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |

**60 of 60** frames matched directly across 48,284,100 RGB pixels.
In Product Tabs, repainting only the row
under an opaque radio button now leaves its face untouched. In Forma
Starter, the full GTK 3 invalidation after List and Add redrew an
adjacent shadow. Plain buttons now limit pointer redraws to their face
or the frameless symbol. Keyboard focus still repaints the whole control.
All 16 post-click frames matched in both redraw modes.

For Tier2 Text, changing a column width also changes the overlay
scrollbar. GTK 4 invalidates the column and the old and new thumb
areas together. Cairo rounds the ink at the edge of each horizontal
band. The C23 host now splits the affected text at the same boundary
when the viewport is at the top of the document. The widget test draws
the paragraph into a separate Pango surface to check this transition.

The Rust 190 pt light view at 1× previously varied by 18 pixels on
one line between runs. The paired test still compares every pixel
without any tolerance. The earlier `--repaint` check of Product Tabs,
Forma Starter and Tier2 Text matched **44 of 44** frames, or 37,916,100 pixels.

For a separate comparison without the extra resizes, add
`--full-redraw` to each `--interact` command. It sets
`GSK_DEBUG=full-redraw` for both apps. GTK 4 redraws the whole scene.
The C23 GTK 3 host expands each invalidation to the window bounds and
draws all visible text, keeping the normal viewport clip. Rebuild the
C23 binary to pick up this option. The two redraw modes are mutually
exclusive. Leave `GSK_DEBUG` unset for the default comparison.

With full redraw enabled in GTK 4.18.6 and the GTK 3.24.49 host,
**60 of 60** post-click frames in these four sequences matched.
All 48,284,100 RGB pixels were compared, including shadows and glyph
edges. This diagnostic changes rendering cost and does not measure
default partial redraws.

GTK dims a disabled custom button to 45% opacity, including nested icons
as in Apple Vectors. Native buttons keep the platform's disabled face.
The compiler applies the [disabled style rule](../../contract/lower/src/disabled_look.rs)
when a button declares opacity or its paint depends on the same value
as `disabled`. In those cases GTK preserves the authored appearance.

`test-linux-disabled` uses the [Linux pixel test](../../host/linux/tests/pixels.rs)
to check five button centers before enabling the controls, while enabled
and after disabling them again. [Additional cases](../tests/disabled-buttons.contract)
cover native and custom captions, explicit opacity and derived values.

#### Check translucent controls

Use `--offline --interact apple-appearance` with the original Apple
Appearance builds. The two Advance clicks change the group opacity
from zero to half and then to full. Three further clicks enable,
press and disable the styled button. Test with both `--scale 1` and
`--scale 2`, then repeat with `--full-redraw`.

This sequence exposed missing shadows where translucent controls
meet their neighbors. GTK now paints translucent groups above their
ordinary siblings and includes overlapping button shadows in the
repaint. **20 of 20** additional post-click frames matched in each
mode across both themes and scales. Each run compared 12,960,000
pixels.

#### Check navigation

Build each original example for Rust and C23. Run the matching sequence
with `--offline` at both scales and repeat with `--full-redraw`.

* `--interact apple-tabs` opens Products, selects Search, Saved and
  Home, covers and uncovers the retained detail screen, then clicks
  Back in the window title bar. The Products button is available even
  when the remote read fails. No product data is injected.
* `--interact apple-navigation` follows Details and clicks Back. The
  returned page includes the updated navigation count.
* `--interact stocktake` resizes the window, counts the sample LIME-42,
  opens All counts and returns with Done. Both apps start with empty
  private inventory directories. Install the [QR libraries](#stocktake).
* `--interact notes` opens the second local note, replaces the title,
  clicks Save, returns to the list and reopens the edited item.
  Both processes start with separate empty data directories. Use
  `--offline --reduced-motion` and both scales.
* `--interact apple-gestures` drags the first card by +125, −120, −80
  and +80 logical pixels. Each drag should increment the count and
  change the indicated direction. The two shorter drags exercise
  recognition before reaching the motion target. Use
  `--offline --reduced-motion` and both scales.
* `--interact surface-meter` selects Low, taps the bar and selects
  High. Use `--offline --reduced-motion` at both scales. The Rust app
  requires a Vulkan driver. The comparison used SwiftShader on Xvfb.
  During an earlier run GTK displayed an empty surface before the
  driver initialized. Both clients get 2.25 seconds before the opening
  stability check. The numbers cover the settled bar and text.

The first Apple Tabs detail frame exposed two Back buttons in C23.
The extra control and the title-bar styling accounted for 13,830
different pixels in light mode and 7,851 in dark mode at 1×. The host
now uses the title-bar control on full pages and draws its Adwaita
border, gradient and caption with the GTK 4 metrics. Apple Navigation
also exposed a header forced into a row and a stretched checkmark.
The header keeps its authored layout. Standalone vector symbols without
dimensions use the 34 px Adwaita row size. Their paths are recorded
at logical size before rasterization at the requested scale.

| Frames after interaction, both themes and scales | Default | Full redraw | RGB pixels per mode |
| --- | ---: | ---: | ---: |
| Apple Tabs | 28/28 | 28/28 | 18,144,000 |
| Apple Navigation | 8/8 | 8/8 | 5,184,000 |
| Notes | 16/16 | 16/16 | 10,368,000 |
| Apple Gestures | 16/16 | 16/16 | 10,368,000 |
| Surface Meter | 12/12 | 12/12 | 7,776,000 |
| Stocktake | 12/12 | 12/12 | 17,180,100 |
| All eleven examples | 172/172 | 172/172 | 130,264,200 |

The totals exclude opening and resize checks.
The navigation sequences cover the indicated pages,
leaving sheet gestures and live product data outside these comparisons.

### Remaining Linux comparisons

All 26 top-level apps accepted by Rust on Linux have at least one
matching comparison. The other 13 have no accepted Rust Linux build in
the [host check](../COVERAGE.md#top-level-compiler-comparison).

| Window comparison | Apps | Identical RGB pairs | RGB pixels |
| --- | ---: | ---: | ---: |
| Standard opening and resize | 24 | 192/192 | 199,648,800 |
| Fieldbook after opening a new library | 1 | 16/16 | 33,058,400 |
| Surface Terminal with a single pane | 1 | 20/20 | 16,094,700 |
| All 26 apps | 26 | 228/228 | 248,801,900 |

Each comparison checks entire client windows in light and dark mode at
both device scales. The table excludes the eleven interaction sequences
above. A matching view says nothing about other states or native services.

* Badge and Frame include the initial controls and artwork. The crop
  dialog, camera and post-capture views have separate behavior tests.
* Stocktake includes the generated QR label. The separate interaction
  test above exposed an edge around the saved count at 2× and a change
  to the notice after Done at 1×. The card now samples its background
  at logical resolution. Text updates repaint the union of the previous
  and replacement notice bounds.
* [Shop](#shop) uses an offline Home request on both hosts. The default
  local catalog has no paired Linux screenshot here.
* [Fieldbook](#fieldbook) compares the empty workspace. Its native folder
  pickers and the two storage formats differ.
* [Surface Terminal](#surface-terminal) compares the same log history
  after user input. Unpaused output and simultaneous panes remain outside
  the totals.

## Stocktake

On Debian, install `libqrencode4` and the library providing
`libzbar.so.0` for the labels and scanner. The host loads these C libraries
at runtime. Install `xdg-desktop-portal`, a matching desktop backend,
`gstreamer1.0-tools`, `gstreamer1.0-pipewire` and the GStreamer base,
good and bad plugins to scan from a camera.

The QR encoder chooses the smallest version at level M, then tests
stronger error correction that fits and selects the lowest-penalty
mask. The comparison used Debian's `libqrencode.so.4` with the optional
`QRcode_encodeMask` symbol. Other builds can use the library's default
encoder, which may choose a different pattern.

Scan label requests camera access through the desktop portal. GTK uses
the granted PipeWire descriptor for a local GStreamer preview and stops
reading when it gets a barcode or the user closes the scanner. No frames
are saved. Without the scanner, enter a product code or try LIME-42.

The C23 inventory is a separate JSON file under
`$XDG_DATA_HOME/exact/dev.exact.stocktake/stock-c23.json`. The default
data directory is `~/.local/share`. A directory lock covers the read and
atomic replacement. Invalid saved data is left untouched. Tests use a
temporary inventory, a private clipboard substitute and synthetic camera
frames containing the QR code rendered by GTK.

## Badge

The C23 host draws the original Midnight illustration in Cairo. The
modal editor starts with a 960 × 960 selection. Zoom with the slider,
wheel or pinch, drag or press arrow keys to move, and use Rotate for a
quarter turn. Done applies the round crop. Escape or Cancel preserves
the previous preview. The selection is valid only for this session.

## Frame

Choose Try sample to use the original Cairo landscape without a camera.
Toggle Grid and the three-second timer before capturing a frame. Tap a
pixel in review to select its color. Copy writes the hexadecimal value.
The preview and cropped shot stay in memory.

Enable camera uses the same portal and GStreamer packages as Stocktake.
An available GNOME privacy panel can be opened after a refusal. Leaving
the active window stops the live stream. GTK tests use synthetic frames,
permission decisions, settings and clipboard operations. They run the
real three-second timer and check the color selected in the sample.

## Navigation Forms

The inventory sample uses the contract's loopback API. Reads use
`http://127.0.0.1:43189/api/items` and `/api/items/<id>`. Saving sends a
JSON PATCH to the numeric item path. The client does not use a proxy
or follow redirects for that service. GTK tests simulate the responses,
including a conflict, retry and refreshed inventory.

Type into the editor and press Enter in Quantity to save. Going back
with unsaved changes opens the contract's discard dialog. Settings
retains the reminders checkbox, frequency and meaning across routes.

## Koma

Use the capture button or Control+Shift+PrintScreen in the active
window. The Linux host requests the interactive desktop screenshot
portal (version 2 or newer). The desktop controls the selected area,
image and storage. Koma uses the portal response to show a summary of
connected monitors and the initial pointer position from GDK. It does
not open the returned file, retain the URI or install a global shortcut.
Restart Koma to request another capture.

The GTK test build uses simulated monitor values and portal responses.
Run both the approval and denial paths after `test-linux` with
`c23/build/gtk/koma/check koma` and `c23/build/gtk/koma/check koma-denied`.
Neither test calls the screenshot portal.

## Sentry Local

The original [reporter module](../../apps/sentry/modules/reporter)
has no Linux provider. Both `exact check linux` and the C23 host check
reject the sample for that reason. The C23 Linux build has its own
local adapter. Only the Sentry sample enables it among the 39 originals.

For the Sentry sample, follow the [local receiver guide](../../apps/sentry/GUIDE.md#start-the-receiver).
The GTK host uses libcurl to send the C-generated envelopes to the
contract's loopback receiver on port 48761. It sends a display timing
transaction after startup. The remaining actions send a sample coupon
error, feedback linked to the event, or an anonymous message. Use
invented feedback without personal details. The worker uses a fixed
endpoint and no proxy, redirect or external login. The test substitutes
the receiver and checks identifiers, error responses and retry behavior.

## Form Check and Reading Room

Install WebKitGTK 4.1 development files (WebKit 2.40 or later, package
`libwebkit2gtk-4.1-dev` on Debian). The host loads the original pages and
stylesheet from the executable in an ephemeral WebKit session. The
loopback URLs act as page origins. No HTTP server is needed.

Form Check uses a separate script world for the action buttons and
listens for messages from the active form only. The other copy of the
form remains independent.

In Reading Room the shore link opens a new tab. Use the toolbar or
Control+T, Control+W and Control+1 through Control+4 to manage tabs.
Control+F focuses search. Control+=, Control+- and Control+0 adjust
zoom. The article can float in a separate window. Compare snapshot
keeps an image of the visible article in memory until you switch back.
Toggle inspection enables the WebKit inspector in the active tab.

## Live Video

The GTK player uses libcurl to receive MJPEG from the contract's
`http://127.0.0.1:8090/frames` endpoint. It accepts HTTP 200 only, with
no proxy or redirects. The GdkPixbuf JPEG loader decodes one picture at
a time and the UI displays the latest picture at its original aspect
ratio. Pause disconnects and Resume connects again.

Focus, mouse gestures and scroll update the local label. Linux reports
the original unavailable message on an attempted input relay. It does
not read a token, record keyboard input or send events to a receiver.
Tests supply generated JPEGs through a mock and use no network.

## Surface Terminal

The canvas draws the generated request log with Pango and Cairo. It
starts with the original 13-point grid and uses the system monospace
font. The grid rounds ascent and descent separately in device pixels.
Up to four panes run independently without a shell. Rest pauses
the log, Lines resumes it and Newest follows incoming lines. Drag or use
the wheel to read older entries. Pinch to zoom.
Measure draws the 200 by 60 grid on GTK display frames for a
minute, then shows frame count, missed updates and longest gap.

Use `--offline --reduced-motion --interact surface-terminal` with
`compare-linux.py` at each scale. The Rust client needs a Vulkan driver.
The check closes the streaming pane, opens a new one at rest and briefly
resumes Lines. It pauses the feed and drags the first visible failed
request to the bottom, scrolls up and resizes. The measured frames are
closed, reopened, review, wheel and resized. If timing moves the failure
outside the viewport the check fails. The Rust Linux host rejects a
second active surface in `host/linux/src/desktop/surface.rs`. C23 still
implements all four panes from the Contract.

## Web Fixture

GTK opens Foldroom at its home route. The original SVGs are bundled in
the executable. GTK records fixed-size SVGs with the system librsvg
when available and rasterizes them at the monitor scale. The fallback
uses the GdkPixbuf loader. The guide uses native selectable labels, headings,
monospace code blocks and table cells. Follow a section link to jump to
its heading. Use Alt+Left or a mouse Back button to return through the
contract's visit stack. The reply form performs local validation only.
The packing feed adds one row per second until it reaches five.

## Notes

The [Notes manifest](../../apps/notes/app.json) declares
`host.linux.local` version 1. The compiler reads the declared JSON seed
at build time. The GTK app serves the list, individual notes and title
changes from one persistent local record. The base URL and item URLs
identify the requests. This build has no HTTP transport for those sources.
A successful PATCH refreshes the list. Closing and reopening the app
keeps the edits.

```sh
make -C c23 linux APP=../apps/notes/app.contract
c23/build/exact-linux
xvfb-run -a make -C c23 test-linux-local-resource
```

The C23 host keeps a private file at
`$XDG_DATA_HOME/exact-c23/apps/com.exact.notes/Local/selector` with
`~/.local/share` as the default data root. It uses the Rust v1 schema
fingerprint over the URL and ordered IDs. A new seed can change titles
without replacing saved titles. A changed URL or ID sequence, a corrupt
record or a second writer prevents opening. Writes use a temporary file,
sync and atomic replacement before reporting success. The Rust database
and the C23 file are independent. Switching builds does not migrate data.

This binding requires a POSIX build host. The C23 limits are 16 distinct
positive 32-bit IDs, 1,023 UTF-8 bytes per single-line title and 65,535
bytes per seed or serialized record including JSON escapes. The Linux
app uses the manifest even when `SAMPLE_DATA=1` is set.

`test-linux-local-resource` checks locking and failed writes, then runs
the actual GTK controls and reads the edited title in a second process.
The separate transport tests in `test-linux` inject responses from the
Notes fixtures for retries, pinned notes and Back during a delayed read.
The compiler tests compare 72 manifest, source and seed cases with
`exact check linux` when `RUST_EXACT` is set.

### Local Notebook

The [local example](../../apps/notes/fixtures/local/app.contract) uses
one device collection with a string key. The compiler handles text,
numbers and booleans, with one numeric or text sort field. Order
defaults to the key. Equal sort values use the ascending key. The
virtualized list supports rows, columns, buttons and text. An update
by key keeps the same button when a row moves.

The GTK host assigns 32 lowercase hex digits during `add`, so the rest
of the action can use the generated key. `put` inserts or replaces a
whole record using the supplied key. `set` needs an existing record
and preserves omitted fields. Removing an absent key succeeds.
One transaction can be pending. It carries up to eight writes in order
and reports the same outcome to each named receipt. One failed write
aborts the transaction. Use `pending` to guard additional writes.

The current limits are 16 named write sites, 512 rows and 262,143 bytes
of JSON including escaping. Strings such as a derived test ID must fit
in 1,023 UTF-8 bytes. The index shares 1,024 bytes between the encoded
order, primary key and framing, following the
[store descriptor](../../store/collection-api/src/descriptor.rs).
This local store is for device data only. The [account store](#account-notes)
has a separate location. Neither store supports string enums in rows
or migration of a Rust snapshot.

The C23 store lives under
`$XDG_DATA_HOME/exact-c23/apps/<app.id>/Origin/<collection>/selector`.
The default base is `~/.local/share`. The JSON format is independent of
the Rust store. The host takes an exclusive directory lock, checks the
previous contents, syncs a private temporary file, replaces the selector
atomically and syncs its directory. If the last sync fails, reopen the
app before saving again. The new file might already be visible.
The [storage tests](../tests/gtk-origin-store.c) cover lock contention,
invalid snapshots, unsafe links, external edits and sync errors.

Run from the repository root with GTK 3 and Xvfb. The optional desktop
test also needs D-Bus, AT-SPI, Python pyatspi and Xlib, and xdotool.

~~~sh
make -C c23 linux APP=../apps/notes/fixtures/local/app.contract
xvfb-run -a make -C c23 test-linux-origin
sed 's|exact/apps/com.exact.notebook/Origin/selector|exact-c23/apps/com.exact.notebook/Origin/notes/selector|' \
  host/linux/trials/gtk/desktop_test.py > c23/build/notebook-test.py
dbus-run-session -- xvfb-run -a python3 c23/build/notebook-test.py --notebook c23/build/exact-linux
~~~

For the upstream accessibility test, run the original script with the
published Rust binary. On Xvfb with GTK 4, AT-SPI reported the entry
at x = −5 even though it was visible. The test waits for nonnegative
coordinates. Removing the outer window decoration in a temporary GTK 4
configuration allowed the original driver to exercise all four launches.
This setting applies only to that accessibility run.

~~~sh
out=$(mktemp -d)
(cd apps/notes/fixtures/local && exact build linux --out "$out")
mkdir -p "$out/config/gtk-4.0"
echo 'window.solid-csd { padding: 0; border: none; box-shadow: none; }' > "$out/config/gtk-4.0/gtk.css"
XDG_CONFIG_HOME="$out/config" EXACT_WAYLAND=gtk dbus-run-session -- \
  xvfb-run -a python3 host/linux/trials/gtk/desktop_test.py --notebook "$out"/app-*/app
~~~

For a separate check with standard Adwaita decorations, use the same
two binaries and the [visual comparison tools](#compare-clicks).
Each client starts with an empty data directory. The driver adds Olive,
opens the row, renames it to Cedar, saves, returns to the selected draft,
adds a long title ending in a space, then resizes. After each click it
waits 4.25 seconds for the temporary keyboard indicator and scrollbar
to disappear. The field selection stays visible.

~~~sh
for scale in 1 2; do
  dbus-run-session -- python3 c23/desktop/compare-linux.py \
    "$out"/app-*/app c23/build/exact-linux --interact notebook \
    --scale "$scale" --out "$out/screens-$scale"
done
~~~

### Account Notes

The [release example](../../apps/notes/release/app.contract) uses
`exactAccount()`, `exactSignIn()`, `exactSignOut()` and a collection
with `partition account keep-sealed`. Its manifest names the loopback
test issuer at `http://127.0.0.1:8787`. Use disposable identities only.
The GTK host owns the PKCE verifier, session, refresh and authorized
`GET /api/me`. The Contract can read the public account and profile
fields. The generic HTTP provider never receives the bearer credential.

From the repository root on Debian 13, run the first command to
build the production executable. The other commands build and verify
`c23/build/account.deb`. They require `dpkg-dev`, `desktop-file-utils`
and the native GTK 3 and libcurl development packages.

~~~sh
make -C c23 linux APP=../apps/notes/release/app.contract
make -C c23 linux-account-deb
make -C c23 test-linux-account-package
~~~

The production host allows credential access only from the installed,
root-owned `/usr/lib/com.exact.notebookauth/app`. Sign-in also checks
that the registered handler for `com.exact.notebookauth:/oauth` is
the matching desktop entry. Running the uninstalled binary shows the
signed-out view. A desktop session bus, an unlocked Secret Service
collection, a browser and the matching issuer are required for login.
The C23 and Rust packages own the same executable and launcher paths,
so `com.exact.notebookauth-c23` conflicts with `com.exact.notebookauth`.
Both toolchains can still build in the same checkout.

The C23 account path supports a single loopback OAuth code flow,
an optional signed-in subject profile and one ordered collection with
the [local row limits](#local-notebook). It does not implement password
login, remote HTTPS issuers, portable builds with credentials or a file
fallback for credentials. It uses libsecret and libsodium. The keyring
holds the saved session, a locator key and per-account keys. The store
under `$XDG_DATA_HOME/exact-c23/accounts/<app.id>` uses opaque names and
XChaCha20-Poly1305 authenticated encryption. Losing the keyring can make
the local notes unrecoverable. Sign-out keeps the encrypted notes for
the next login. A keyring lock clears the view and pending edits.

The following tests use private temporary homes, D-Bus sessions,
GNOME keyrings and Xvfb. They do not require a package installation
or an existing identity service. Leave port 8787 free. Install
`libsecret-1-0`, `libsodium23`, `gnome-keyring`, `dbus-daemon`,
`libglib2.0-bin`, `xvfb` and `xauth`. The accessibility test also
needs AT-SPI, `python3-pyatspi`, `python3-xlib` and `xdotool`.

~~~sh
make -C c23 test-account-model
make -C c23 test-linux-account
make -C c23 test-linux-account-accessibility
~~~

The last command includes the preceding two. Set `RUST_EXACT` to the
absolute path of a Rust Exact 3 CLI to compare the manifest checks.
Set `RUST_IDP` to the absolute path of the upstream `exact-auth-idp`
test server to repeat the accessibility flow with that issuer.
The isolated GTK driver replaces the installed-path check and browser
launch, then forwards the callback over the real session bus. See
[coverage](../COVERAGE.md#account-notes-on-linux) for the tested flows.

## Local Chat

Connect loads a model catalogue from Ollama on the contract's loopback
port 11434. Only Send once posts the text you reviewed to `/api/chat`.
Check the selected model and the previous exchange, if included, before
sending. A local service may retain the content. No proxy or redirects
are used. The stream reader waits up to 60 seconds for more data and
passes chunks to the C parser on the GTK thread.

Use Control+H for history. Escape dismisses a review, history, export
or closing prompt. Format displays headings, bullets, emphasis and code
without executing HTML. Save opens a file chooser and Copy writes plain
text. Tests substitute the catalogue, model replies, file chooser and
clipboard. They never contact a running Ollama instance.

## Chat History

Install the WebP development package (`libwebp-dev` on Debian). Choose
a local UTF-8 JSON conversation of at most 1 MiB. You can use a JSON
export from Local Chat. Cancel leaves Try again available. GTK renders
embedded PNG, JPEG and still WebP pictures in memory.

Use Control+F to search, F3 to find the next match and Shift+F3 to go
back. Read here moves to the matching line. Use the arrow keys to
select messages and Control+D to toggle a star. Copy and Save note use
the message source. The test uses a generated conversation and memory
substitutes for opening, copying and saving.


## Player

Install the GStreamer development packages `libgstreamer1.0-dev` and
`libgstreamer-plugins-base1.0-dev`, plus the base and good plugins.
Media support depends on the installed codecs. For H.264 and AAC on
Debian install `gstreamer1.0-libav` and `gstreamer1.0-plugins-bad`.

Select up to 32 local WAV, MP3 or MP4 files of up to 64 MiB each. To
reopen the chooser after canceling or rejecting a selection, use
Control+O. Optionally select one M3U8 alongside the files to order
them. The playlist must list every selected filename once on its own
line. It cannot grant access to additional files or network resources.
Export requires unique plain filenames and asks for a destination.

Use Space to play or pause, digits to seek, Control+K to change speed
and Control+E to expand a video. Drag a Move grip, activate it to show
step buttons or press Control+Up or Control+Down while it has focus.
The tests generate silence and black frames in a temporary directory,
use a fake audio sink and intercept the open and save dialogs.

## SDUI Showcase

The local feed increases its revision on load, refresh and section
changes. A refresh retains local taps. Mounting another section resets
local taps and preserves the server counter. Ctrl+D on the feed toggles
frame details and a local draft editor. The draft survives refreshes.
Drag the mortgage sliders and move the pointer across the chart to
inspect balances. Finish the quiz to emit its local score event, or
restart it. GTK renders the sample math and diagram from the bundled
JSON. The artifact page keeps the
Contract's preview and closed sandbox state.

This covers the showcase's supplied screens and actions. General X3RS
streaming, arbitrary X3WD programs and interactive web artifacts are
outside this GTK adapter.

## Fieldbook

Choose a local library folder at startup. Cancel exits without opening
a library. Fieldbook keeps its library and pending draft in
`.exact-c23/library.json` under the chosen folder and leaves the upstream
database alone. To keep using an existing C23 library, select
`$XDG_DATA_HOME/exact-fieldbook` (usually `~/.local/share/exact-fieldbook`).
That specific folder retains the original `library.json` location.

The storage directory and files must be private to the current user.
GTK uses atomic writes and monitors the directory for changes. New
Window starts a process with `--library DIR` to reuse the chosen folder.
Clean windows reload published changes. Run
`make -C c23 test-linux-fieldbook-launch` with Xvfb, xdotool and
dbus-run-session to check the real picker and directory handling.

If a second writer changed the file during an edit, GTK retains that
file and saves this window's changes in a private `conflict-*.json`
beside it. The warning gives its location. Keep using the window to
review that separate copy. To reconcile manually, copy the desired
note text into a new note in the main library.

The File and View menus expose the visible Contract commands.
Narrow windows reserve 420 logical pixels for the editor when possible.
The note list shrinks before the sidebar. Widen the window to restore
the preferred pane widths or use Reset Pane Widths to return to the
original split. Focus Editor (Control+3)
becomes available with an editable note. The Contract's Meta shortcuts
also accept Control on Linux. Try
Control+N for a new note, Control+S to save and Control+Shift+P to
toggle preview. Preview applies native text tags for headings, quoted
text, emphasis and inline or fenced code. The test uses a temporary
private library, simulates a second writer and intercepts New Window.

Use `--offline --reduced-motion --interact fieldbook` with
`compare-linux.py`. The test chooses a new folder through GTK 4 on
Rust and passes a fresh folder via `--library` to C23. The windows open
at 1160 × 760. The test resizes to 1024 × 810 in light mode and
1280 × 900 in dark mode, then shrinks each window to its 820 × 540
minimum and restores its previous size.

## Files

Install GTK 3 and `libwebp-dev`. Pick a local folder in the native
chooser. Cancel leaves Home available to try again. The host keeps
an open descriptor for the selected folder. It opens descendants
read-only and checks their identities without following symlinks.

This adapter supports up to 1,024 entries per directory and 128 entries
per page. Search in text reads UTF-8 Markdown and plain text files up
to 12 KiB. Still pictures are limited to 8 MiB and 16 megapixels. JPEG
and PNG use GdkPixbuf, WebP uses libwebp, and HEIC and AVIF require a
compatible installed loader.

Use Control+F to filter, Control+G to browse all names in a large folder,
Shift or Control to extend a selection and right-click for file actions.
A drag on Drag text transfers plain text. The tests substitute the chooser
and clipboard and read only a generated temporary tree, including a link
that must remain unavailable.

## Sheet

Install Bun at build time and the GTK JavaScriptCore development package
(`libjavascriptcoregtk-4.1-dev` on Debian). The build bundles the original
`app.ts` calculation and sort functions with `Stock.tsv`. The C23 GTK
host passes values to those functions as data through JavaScriptCore.
It runs no separate browser or service.

Sheet opens the bundled stock table by default. Run
`c23/build/exact-linux --open` to choose a local UTF-8 CSV or TSV of
up to 64 KiB instead. Cancel returns to the bundled table. Shift-click
extends a range. F2 loads a cell into the draft, and Control+Enter
applies the draft. Control+Shift+S opens a save dialog for a TSV copy.
The tests run both original functions, import a temporary CSV, and
intercept clipboard, export and window-close requests.

## Shop

By default, Shop uses the storefront data bundled from `apps/shop/data`. The
original sample names a reserved domain for product photos. The GTK
host displays the contract's background colors and image dimensions
in those slots and makes no external requests. The checkout link stays
local and cannot submit an order.

To exercise the Home request and compare the offline error screen,
build the Rust client as above with `apps/shop` and run

```sh
make -C c23 linux APP=../apps/shop/app.contract SAMPLE_DATA=0
for scale in 1 2; do
  python3 c23/desktop/compare-linux.py "$out"/app-*/app c23/build/exact-linux \
    --offline --reduced-motion --scale "$scale"
done
```

This Linux setting enables only the declared Home POST to
`https://shop.example/api`. The other operations still use local data.
`make -C c23 test-shop-home` exercises local startup, failure, retry,
a late reply, an invalid response and recovery with the original JSON.
It also checks that both lists show all 20 collections allowed by the query.
For the local catalog, rebuild without `SAMPLE_DATA=0`.

Try Search and enter `  jkt-12  ` in the item code field. Press Enter
to submit it through the original item-entry interaction. Pick the
Hearthline Jacket, change its finish and add it to the cart. In a long
collection or search, Page Down and End move through the measured
list. Scrolling near the end loads the next page.

## Caltrain

The timetable uses the sample's seeded clock, station list, distances
and train image. No location request is made. The line map shows the
train approaching the selected station. The Glass, Ink and CRT controls
switch between the original projector's palettes and light paths. CRT
uses a foreground luminance mapping and a scan line every four points.

Deck opens a fan of up to seven upcoming trains. The native buttons
follow the fitted bounds of the app's projected cards with the same
spring timing. Their labels remain upright because GTK 3 uses rectangular
controls. Web deck uses the sample's native `DeckCard` fallback, which
reports a tap and has no web page load event. The tests advance the
local clock by one minute and exercise the original station picker.

## Duo Lab

The desktop starts with one continuous viewport. Resize across 700
logical pixels to switch between stacked and side-by-side Fold panes.
With focus outside text fields, Control+2 sets a horizontal pair of
segments, Control+3 a vertical pair, and Control+1 restores one viewport.
The seven tabs use the original contract. Scroll positions and edits
survive navigation. The Note handle snaps to 200 or 400 logical pixels.

The GTK build uses the sample's empty photo collection. A search field
and a List or Summary chooser implement the guide controls. The embedded
safe area page is represented by its text and the four zero insets of
the GTK client area. No HTML or script runs in that slot. Measure
positions reads widget bounds relative to the window. iOS-only native
view hierarchies, system bar measurements, keyboard tracking and panel
effects remain unavailable. Their diagnostics retain the contract's
fallback readings. The GTK sheet and pane arrangements use native
scroll views and rectangular allocations.

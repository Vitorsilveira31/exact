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

## GTK tests

Use an existing display or run the tests on a virtual X server. On Debian
the headless command requires `xvfb` and `xauth`.

```sh
xvfb-run -a make -C c23 test-linux
```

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
| `surface-meter` | Cairo drawing, taps, pinch zoom, clamping and accessible percentage |
| `process-identity` | One stable UUID across refreshes in the same process |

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

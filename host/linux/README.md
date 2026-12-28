# The Linux host

`exact-linux` shows an Exact app on Linux: in a window, on a small panel, or as pictures in memory. [Develop and build for Linux](../../docs/site/pages/platforms/linux.md) covers windows. The design is in [LLP 1231](../../llp/1231-linux-host-on-the-flipper-one-panel.rfc.md).

## Draw an app into your own frame

With the `frames` feature, a Rust program draws an app's pictures itself, for example over live video. It needs no window, display server or GPU.

```toml
[dependencies]
contract = { git = "https://github.com/expo/exact" }
exact-linux = { git = "https://github.com/expo/exact", features = ["frames"] }
```

Pin both to the same revision. The build needs a C compiler, `pkg-config` and the development files of Pango 1.50 or later (`libpango1.0-dev` on Ubuntu).

```rust
use exact_linux::frames::{Frames, Size};
use std::time::Duration;

const APP: &str = r##"component App
  state live = true
  action toggle:
    live = !live
  view
    box width="100%" height="100%" position="relative"
      row position="absolute" left=96 bottom=96 padding=24 border-radius=16 background-color="#102030cc" opacity=(live ? 1 : 0) transition="opacity 300ms ease-out"
        text "Live from the studio" font-size=40 font-weight=700 color="white"
"##;

fn main() -> Result<(), String> {
    let app = contract::compile(APP).map_err(|error| error.to_string())?;
    let mut frames = Frames::open(app, Size { width: 1920, height: 1080, scale: 1.0 })?;
    frames.act("toggle", &[])?;
    for _ in 0..50 {
        frames.advance(Duration::from_millis(20))?;
        let frame = frames.frame();
        if let Some(changed) = frame.damage {
            // Copy or upload the rows of `changed` from `frame.pixels`.
            println!("{changed:?} of {} bytes a row", frame.stride);
        }
    }
    Ok(())
}
```

- **Pixels** are premultiplied BGRA, eight bits each, in rows of `stride` bytes. What the app does not paint stays clear, so composite with `app + video × (1 − alpha)`.
- **`advance`** moves the app's clock by exactly the time that you give. Timers, transitions and keyframes follow it, and nothing reads the computer's clock. On one computer, two runs with the same steps give the same bytes.
- **`surround`** takes a `Surroundings`: the time of day, the time zone, dark or light, and reduced motion. Call it whenever one of them changes, also between two calls of `advance`. If the app refuses a change, it keeps the previous surroundings. The time of day moves on with `advance`. Until you call it, an app finds the start of 1970 in UTC, a light scheme and motion. `open_in` opens an app with other surroundings.
- **`frame`** lends the pixels until the next call. `damage` holds every change since the last `frame`, and is `None` when nothing changed.
- **`press(x, y)`** takes a pixel of the frame, **`scroll(x, y, by)`** a pixel and a distance down in pixels, **`key(name, held)`** a `KeyboardEvent.key` name, **`open_path(path)`** a route, and **`act(action, arguments)`** a root action.
- **`take_links`** gives the addresses of the links to other sites that were pressed since the last call, for your program to open. A link to one of the app's routes goes there in the frame.
- **`scale`** is the number of frame pixels in a layout pixel. Use 2 to draw the same layout twice as dense.
- **`pictures`** takes a function that gives the pixels for an image's `src`.
- **`open_with`** takes your `Calls` and `Http` for an app that asks for data. Their answers can come from any thread, and `poll` shows those that have arrived.

Each `Frames` has a session of its own, so one program can hold several. A `Frames` stays on the thread that opened it.

Frames draw boxes, text, images, buttons, boxes that scroll up and down, and dialogs, and animate `opacity`, `translate`, `scale`, `rotate` and `background-color`. `scale` and `rotate` go about the middle of the box. An offset keeps its fractions, so a slow ticker moves smoothly. Text that stands between two pixels is softer than text on whole ones, so give a box at rest an offset of whole pixels. Round corners are smooth, also where a box clips its content, and the straight edges of an upright box fall on whole pixels. `open` refuses anything else by name: lists, sideways scrolling, text fields, popovers, `transform-origin`, a `transform` that skews, a `rotate` with an axis, `persist` and native modules, for example. A `transition` names the properties that it moves, because a frame cannot animate `all` of them. It can depend on state, including the `prefersReducedMotion` field of `exactViewport()`. Under reduced motion, transitions and finite animations finish immediately. Endless animations leave the box at its base style.

A box scrolls with `overflow-y="auto"` or `"scroll"`, and so does a `scroll`. `scroll` moves the innermost one under the pixel that has not reached its end, and what a box cuts off takes no press and no `scroll`, also when the box is turned. No scroll bar is drawn. `showModal("id")`, or a button with `commandfor="id" command="show-modal"`, opens a `dialog` over a darkened picture. Until it closes, no press, key or `scroll` reaches what is under it. Escape closes it, unless its `closedby` is `none`. A `dialog` takes no `translate`, `scale`, `rotate`, `transition` or `animation`. Put them on a box inside it.

The CPU draws the picture, so a program that composites on a GPU uploads it. With a 900 by 140 pixel caption over a clear 1920 by 1080 frame, a step in which one number changes takes about 0.7 ms on one core of a laptop processor, and a step in which nothing changes takes less than 0.01 ms. A box that is turned, scaled or between two pixels is drawn on its own and then blended, so its cost grows with its area.

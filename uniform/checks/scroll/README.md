# A scrolled list in a Mac window

Two programs show one list of 400 product cards, five in a row, in a window of 1280 by 800 points,
and scroll it by one script of flings. They say what the uniform renderer costs beside AppKit
(LLP 1172.023.007, "What speed may be claimed").

- `scroll` draws it with the uniform renderer, on a thread of its own. Its second argument is
  `all` for a page given to the renderer once, or `near` for one whose rows are given again each
  time that a row comes near the screen. With a third, `tiles`, the page is kept as tiles that Core
  Animation moves (`tiled.rs`). Without it each frame is drawn whole (`window.rs`).
- `appkit.swift` is the list written by hand: a collection view that reuses its items, with each
  picture resampled off the main thread.

```sh
export RUSTFLAGS='--cfg exact_tier2_text --cfg exact_typography --cfg exact_canvas_images --cfg exact_native'
cargo build --release --manifest-path uniform/checks/Cargo.toml --example scroll
swiftc -O uniform/checks/scroll/appkit.swift -o appkit
```

The first argument of each is how many seconds to scroll. Each prints `start` and `stop` around
them, then the frames shown, the refreshes missed and the CPU time that a frame took on its thread.
What the process, WindowServer and the GPU used is for another process to read between the two
lines. `scroll` also prints its GPU memory, and with `GPU_TIME=1` how long the GPU took to draw a
whole frame. Core Animation does not say when it showed a frame, so `appkit`, and `scroll` with
tiles, count the refreshes that their display link left out. With tiles, `scroll` also counts the
refreshes at which a tile in view was not drawn yet.

With `PICTURE` set to a path, each writes what the window shows at the start: `appkit` as a PNG, and
`scroll`, drawing whole frames, as rows of blue, green, red and alpha bytes.

`scroll` bakes its shaders once, beside itself, so a copy of these files runs on a Mac without Xcode.
Off a Mac it only says how long the list takes to prepare. Measure on a Mac that does nothing else,
with the window in view on a real screen.

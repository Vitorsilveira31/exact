# LLP 1181: Shader: a WGSL fragment shader on a canvas, its uniforms bound by name

**Type:** RFC
**Status:** Draft, 2026-12-26
**Systems:** `modules/packages/shader/` (the package and its web canvas), `contract/cli/` (its canvas), `gpu/bake/` (reading the WGSL), `toolchain/shader/` (reading a canvas and holding its arguments to the WGSL), `gpu/ring/` (the web executor), `web/` (mounting it there), `gpu/shader/` (the native canvas), `android/tool/` and `android/hybrid/` (building and mounting it on Android)
**Governs:** `modules/packages/shader/`, `contract/cli/src/shader.rs`, `gpu/bake/src/canvas.rs`, `gpu/shader/`, `toolchain/shader/`, `web/src/world_shader.rs`
**Related:** LLP 1185.004 (D2: one GPU runtime); LLP 1172.008.000 (the package's row); LLP 1009 (GPU canvases); LLP 1187 (the shader bake)

## Properties

| Id | Statement | Check | Status |
|---|---|---|---|
| `1181/same-place-at-each-scale` | A shape keeps its place in the canvas at `renderScale` 1 and 0.5 (D3). | `bun test modules/packages/shader/tests/shader-browser.test.mjs -t "a gradient keeps its place"` | holds |
| `1181/rate-does-not-jump` | A changed `playbackRate` goes on from the `time` the shader has reached (D4). | `bun test modules/packages/shader/tests/shader-browser.test.mjs -t "time goes on"` | holds |
| `1181/still-shader-rests` | A shader without `time` draws one frame until something it reads changes (D5). | `bun test modules/packages/shader/tests/shader-browser.test.mjs -t "a still shader draws once"` | holds |
| `1181/uniforms-checked-at-build` | A build refuses a missing or unknown uniform and a second entry at the canvas's line (D2). | `cargo test -p exact-static-web --lib world::shader::tests::a_shaders_uniforms_are_held_to_the_canvas_arguments_at_its_line` | holds |
| `1181/other-hosts-refuse` | A host that cannot draw a shader canvas refuses it by name when the app is checked (D7). | `cargo test -p contract --test it shader::a_shader_canvas_is_named_by_its_id_and_drawn_on_the_web_and_android_only` | holds |
| `1181/native-time-and-frames` | The native canvas keeps `time` through a changed rate, a hidden view and removed animations, and draws a still shader once (D4, D5). | `cargo test --manifest-path gpu/Cargo.toml -p exact-gpu-shader` | holds |
| `1181/android-host` | The Android page gives a shader its buffer at `renderScale`, runs it only while the page shows it and the activity is started, and reports a failure in its state (D3, D4, D7). | `cargo test -p exact-android --test jvm_regressions -- --include-ignored an_app_surface` | holds |

## D1. A canvas names the shader

```contract
use shader, ShaderState from "@exact/shader"

canvas id="fog" surface=shader(src="assets/fog.wgsl", renderScale=0.5, brightness=0.5)
```

`shader` is a surface that `use` brings, as it brings an operation or a shape, so
an app's own game can still have a surface of that name. The compiler names the
plan's surface `@exact/shader:` and the canvas's `id`, or `shader` for a canvas
without one. The second canvas of one name is that name, a space and `2`, because a
native library has one drawer for each name. A host knows a shader's canvas by the prefix.
`exactSurface("fog") as shape ShaderState` reads the canvas `id="fog"`. A reader
needs one canvas: the build refuses a name that two shader canvases share, or a
canvas in a repeated region.

## D2. The build reads the shader

`src` is a literal path under `assets/`. The file has one `@fragment` entry and
no other, takes built-in inputs only, and returns one `@location(0) vec4f`. Its
one resource is a uniform struct at `@group(0) @binding(0)`, with members `f32`,
`i32`, `u32` or `vec2f` to `vec4f`. An `override` needs a default value. The
translator that bakes native shaders reads the file, with no optional WebGPU
feature granted.

The canvas fills in `time`, `resolution` and `devicePixelRatio`. Each other
member takes one argument of its name, and each other argument needs a member.
`src`, `renderScale`, `maxFps`, `playbackRate` and `alphaMode` belong to the
canvas and cannot name a member. The build holds each argument whose value it
knows to its range, also through a `derive` or arithmetic. The canvas holds a
value known only at run time to the same range when it is bound: a refused value
leaves the last good one in place and sets `error`.

## D3. The picture's size

The shader draws `renderScale` of the canvas's device pixels in each direction,
above 0 and at most 1, and the host stretches the picture to the canvas.
`resolution` and `devicePixelRatio` describe the picture that is drawn, so a
shader written against them needs no change. A new size keeps the last picture on
screen until its texture exists.

## D4. Time

`time` gains `playbackRate` seconds in each second between two frames that show
it. The sum is kept, not computed from a start time, so a changed rate cannot
move the time already passed. No time passes while the canvas is out of view or
the page is hidden, at rate 0, or under reduced motion, which on Android is the
system's *Remove animations*.

## D5. When it draws

A shader with `time` draws at the display's rate or `maxFps`, whichever is
lower, and a changed `maxFps` counts from the change. A shader whose time stands
draws when a uniform or its size changes, at once, whatever `maxFps` is. Nothing
asks for a frame at rest.

## D6. One GPU runtime

The web canvas records `gpu/device` frames and `gpu/ring` executes them on
[WebGPU](https://www.w3.org/TR/webgpu/). It does not use the `gpu/web` executor,
which carries `wgpu`. The text it compiles is the app's with one vertex entry
after it, a triangle that covers the canvas, so a browser's message has the line
of the app's file.

The page loads the runtime when a shader canvas mounts. A page without one has
none of its bytes. The shader canvases of a page share one device. The first asks for
it, the last to leave ends it, and after a loss they ask for one new device together.
A canvas that loses its device twice with no picture between gives up. A game or a
drawn surface has a device of its own, because it runs in a worker and WebGPU cannot
send a device to one.

`alphaMode="premultiplied"` is WebGPU's
[canvas alpha mode](https://www.w3.org/TR/webgpu/#enumdef-gpucanvasalphamode).
A canvas is given to the GPU only when the pipeline exists. Until then, or
without WebGPU, the canvas's `background-color` shows.

## D7. Hosts

The web and Android draw shader canvases. iOS, macOS, tvOS, Linux and Windows refuse
`@exact/shader` when the app is checked, and refuse a compiled plan that places
one.

On Android a shader canvas is a surface of LLP 1009 that the build writes. For each
canvas the build adds a type to the app's `libexact_surface.so` that holds the names,
kinds and offsets of its uniforms, over the one `Surface` in `gpu/shader`, and bakes
the WGSL to SPIR-V. The library holds no WGSL. An app without a shader canvas or a
surface of its own has no such library.

The picture is a [`TextureView`](https://developer.android.com/reference/android/view/TextureView)
that the page draws in its own order, so the page can clip, cover and move it, and its
buffer has the size of the view times `renderScale`. With `alphaMode="premultiplied"`
the view is not opaque. The frame thread draws only while the page's last frame showed
the canvas and the activity is started. A recreated activity mounts its canvases anew,
and `time` starts from 0.

At most four surfaces are mounted at a time (LLP 1009). A fifth one, or a device
without Vulkan 1.1, shows the canvas's background and puts the reason in `error`.
So an APK whose library holds only shader canvases marks its Vulkan
[`uses-feature`](https://developer.android.com/guide/topics/manifest/uses-feature-element)
as not required.
A shader canvas cannot be in a dialog or a sheet, in an app with an embedded game, or
in an app with signed updates, and the Windows build of an Android app refuses it.

## Not covered

Textures as inputs, several passes and compute belong to a game's canvas. The
shader canvas has no CSS color arguments and no play state: write a color as a
list, and pause with `playbackRate=0`.

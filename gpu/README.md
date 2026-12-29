# GPU runtime

This pure leaf workspace contains the session's GPU interface, build-time shader
baker, 2D GPU painter, and executors (LLP 1221.000 D1). It has zero dependencies
on the root or `game/` workspaces. The root reaches `gpu/` via `canvas-painter`
and, for shader canvases (LLP 1181), through `toolchain/shader`,
which uses `gpu/bake`, and `web/`, which uses `gpu/ring`. `game/` depends on `gpu/` too.
The design is LLP 1183 D0 to D2 and D14. The lifecycle follows the slice contract;
LLP 1172.018 has no public lifecycle definition in this checkout. For the
canonical shipping vs. dev/reference vs. deferred GPU pillar map (`gpu/device`,
`gpu/manifest`, `gpu/bake`, `gpu/metal`, `gpu/vulkan`, `gpu/ring`, `gpu/web`
versus dev/reference `gpu/wgpu` and deferred `gpu/painter`), see
[LLP 1233 §1.3](../llp/1233-text-2d-gpu-and-game-graphics-architecture.research.md#13-canonical-pillar-map-shipping-vs-legacy-copied-vs-deferred).

`exact-gpu-device` has no dependencies and forbids unsafe code. Its declarations
produce owned records, exhaustive codecs and generated test inputs. Required
fields cannot be removed; optional fields test `None`, and collections test empty
and populated forms. Test inputs vary each field independently of the codec.

`exact-gpu-wgpu` executes the records on wgpu 31. Native builds enable WGSL,
Metal, Vulkan and Direct3D 12. The iOS Simulator uses wgpu 30.0.2 with Metal
and WGSL until a release includes the [simulator fix](https://github.com/gfx-rs/wgpu/commit/041e89aec1b949a283e8568d9f0b9d20d3a7e82e).
The wasm build enables WGSL and WebGPU. Pollster is used only by tests. Both
crates forbid unsafe code and declare no Cargo features.

## Contract

- Handles use client allocated indices and a device generation. Retired indices
  cannot be reused in that generation. Recovery advances the generation.
- A frame owns its commands and byte arena. All commands are recordable, including
  resource creation, writes, draws, readbacks and presentation.
- Wire version 5 starts with `EGPU` and a little-endian u32 version. Enum tags are
  u32, collection lengths u64, and fields follow declaration order. An FNV-1a u64
  checksum follows the payload. It detects accidental corruption; it is not an
  authentication mechanism. Unknown tags, lengths beyond the input and trailing
  data are refused. Floating point values retain their IEEE bits through `Scalar`.
- Every submission carries a caller's `SubmissionId`. Replies carry that ID and the
  generation. `Committed` occurs once, in submission order, when commands have
  been submitted; it does not mean GPU completion. Readbacks keep their originating
  ID even when delivered later. Zero identifies unsolicited device events.
- Shared validation reads retained metadata through a frame-local changes record.
  Only that record is committed. Retired indices have keyed tombstones; neither
  live entries nor tombstones are walked per frame. Old generations are refused
  by comparing the handle generation before looking up its index.
- Creation commands execute in backend validation, internal-error and allocation
  scopes before any writes, passes, destruction or presentation. A refusal drops
  every created object and the metadata changes. A repaired frame can reuse those
  handles. Native scopes resolve within submit; on wasm32, the host must call
  poll on later browser turns. Submissions behind a staged frame wait in order.
- An execution error after shared validation is a `Fault`, with its command index
  when known. It identifies a gap to fix in shared validation, not a transactional
  refusal. Readback mapping errors are faults too.
- A nonzero `layers` gives the layer count for an array or the base depth for
  a texture with `VOLUME`. Array layers stay constant across mips. Volume depth
  halves down to one. Both use single-sample colour views for sampling or
  storage writes. Select a binding that matches the shape, even at depth one.
- Two storage formats, R8Unorm and Rg16Float, are optional for shader writes.
  Before selecting a shader, check `WgpuDevice::supports_storage_write`,
  `RingDevice.supportsStorageWrite('Rg16Float')` (in a build with compute
  commands) or `supports_extended_storage_formats()` on Vulkan. Without support,
  the executor refuses the storage texture and the bind group layout. Choose a
  wider format and matching shader there. Recovery refuses a device that lost
  a format. Metal has no query because [every GPU family](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf)
  can write both. In a browser the device needs `texture-formats-tier1`. A web
  game with compute requests it. Another page passes the name to
  `webGpuDeviceDescriptor`. The Rust wasm executor refuses both formats with its
  current wgpu version.
- Use `CopyBlocks` for the base level of a 2D texture or single-layer array.
  `CopyBlockRegion` takes a mip, layer, texel rectangle, aligned buffer offset
  and a 256-byte aligned row pitch. The source buffer must have `COPY_SRC`
  and the compressed texture must have `COPY_DST`. A browser build includes these
  copies with the compute commands and refuses them without compute.
- Passes declare sampled textures, including those referenced by bind groups.
  Attachments cannot also be sampled. Depth uses a zero clear and GreaterEqual
  comparison, with larger depths nearer the viewer. Choose `Depth32Float` or explicitly
  request `Depth16Unorm` for two-byte normalized depth. Both use `DepthTexture`
  for sampling and require disabled stencil. Draws must match the attachment
  format and sample count. A depth copy covers whole textures of the same format. Indexed strips
  require a matching strip index format. Four-sample color attachments may resolve
  into a single-sample view with matching format and size. A missing fragment
  entry requires a depth-only pipeline with no color targets.
- Indirect draws require IndirectFirstInstance even when their opaque arguments
  happen to contain zero. This avoids accepting uninspectable first-instance data
  without the capability. A future tracked argument representation could relax it.
- Surface presentation names a host-attached `SurfaceId`. Attach, resize and detach
  are host calls driven from Lifecycle actions, outside the Device trait. Browser
  targets are canvases; native targets retain offscreen textures. Detached ids are
  refused by name. Shared-texture and completed image targets are validated records only. Completed images must match the
  configured adapter, generation, format and dimensions, and supply ordered
  producer-completion and consumer-release tokens. Adapter identity currently
  uses backend, vendor and device identifiers, which can alias identical adapters.
- Attachment, resting, hidden, interrupted and lost are independent. Any reason
  prevents submission and capture; size changes while attached survive idle
  periods. Each reason can be set or cleared regardless of attachment. Repeating
  a set or clearing an absent reason is refused. Detach keeps handles and idle
  reasons; only Lose followed by Recover advances the device generation.
- Poll does not wait for GPU completion. It processes ready futures and callbacks;
  copying completed readbacks costs their byte count. Pass times use `None` when
  not measured. PipelineReady is emitted only after backend validation succeeds.
- Simulated loss exercises generation changes on the same physical device.
  Physical loss requires the asynchronous `recover_device` entry point.

## Native recording and texture storage

`record_passes` splits a slice among scoped CPU workers. Each callback emits one
complete render or compute pass. The returned frame keeps the slice order, even
when workers finish out of order. Submit it normally or pass it to
`MetalDevice::prepare` or `GraphicsQueue::prepare`.

Pass a frame by value to transfer ownership or call `prepare(&frame)` to keep
the recording for another bind. Both forms borrow the device exclusively.
Dropping a borrowed template releases the device without copying the recording.
Each new bind validates the frame against the current resources and generation.
Create resources first. Use `replay(id)` for each submission and `poll()` for replies.
Replays reuse validation and encode fresh native commands with the current
hazards and completion tracking. Use `into_frame()` to take back
an owned recording or clone a borrowed one before changing bindings,
residency or presentation. Prepare again after such changes.
Creation, destruction and presentation inside a template are refused.

Use `prepare_detached` to keep a checked recording while submitting other work.
Call `replay(&mut device, id)` on the original device and poll it for replies.
A device change or recovery invalidates the recording. Resource changes trigger
validation again. Metal also checks rate-map extents and sparse write coverage.
Prepare again after a pass gains, loses or resizes its rate map.

On native Metal, Vulkan and wgpu, `CreateDynamicBindGroupLayout` takes a
strictly increasing list of buffer binding numbers. Supply one byte offset
per number to `SetBindGroupOffsets` or `SetComputeBindGroupOffsets`. Align
the base and dynamic offsets to 256 bytes. The effective range starts at
their sum and retains the declared size. Ordinary setters reset all offsets
to zero. Check device limits before choosing the number of dynamic bindings.

For portable runtime buffer offsets, use `OffsetPlan` with a bounded set of tuples.
Save the next unused group handle before recording. Call `prepare` before the
pass and bind the returned groups in the pass. Each distinct tuple costs one
ordinary group across all executors. A cache hit emits no creation command.
Discard a refused recording with `discard_from` and the saved handle, or retry
the same commands. Keep the allocator monotonic and retire live groups after
their final use. Range selection preserves the buffer aliasing rules.

On Metal and Vulkan with `supports_texture_heap()`, `TextureHeap<N>` exposes
four array views per binding through one shader index. For eight views in
one binding, use `BindingKind::TextureHeap8`, `BindingResource::TextureHeap8`
and a WGSL `binding_array<texture_2d_array<f32>, 8>`. Include all views in the
pass read declarations. The ordinary `TextureTable<N>` works across executors.

Metal can share one rasterization rate map across pass IDs with
`share_rasterization_rate_map`. Rebinding one ID leaves the other IDs intact.
Convert coordinates with `rasterization_screen_to_physical` and
`rasterization_physical_to_screen` for that pass.
Mesh and tile pipelines staged together share loads of the same static library.
Metal also caches up to 128 committed ordinary render pipeline states per
device. Mesh, tile and archive pipelines bypass this cache.

Destroying a private texture within a frame releases its storage
for a later creation with the same descriptor and mip count. Metal reuses one
tracked texture per slot on the primary queue and skips reuse with asynchronous
compute enabled. Vulkan binds compatible images to one suballocation and orders
the transition before clearing the next image. Dedicated allocations and
memoryless or lazily allocated attachments keep their existing paths.
Presented textures and external layer memory are excluded individually.

### Sparse images and storage buffers

Metal and Vulkan expose `atlas_tile_size(format, usage)` for planning.
Call `create_texture_atlas(handle, AtlasDesc { texture, init }, budget)`
with a single-level, single-sample 2D texture. The budget counts hardware
tiles. `AtlasBacking::Sparse(tile)` starts unmapped. `Dense(reason)` explains
why the whole image was initialized. A zero budget forces dense backing.
The requested format and precision remain unchanged. Metal reserves one
extra heap page per sparse atlas for reliable mapping under load. A nonzero
initial value also uses one reusable tile of staging memory on Metal.
The caller's budget still limits the number of resident tiles.

Use RGBA8, R32Float or R32Uint for color, and Depth16Unorm or Depth32Float
for depth. The convenience methods `create_atlas` and `create_depth_atlas`
use zeroed RGBA8 and Depth32Float respectively. They return the tile size
or `None`. Metal's automatic sparse heaps require dense backing for
`STORAGE_BINDING`. Check the actual result before submitting page updates.

`AtlasInit::Word` repeats the raw 32-bit pattern in each newly mapped color
tile or the entire dense image. Depth requires zero bits (`AtlasInit::Zero` or `Word(0)`). Unmapped
texels read as zero and discard shader writes. CPU uploads and texture copies
require all destination tiles mapped. Depth copies cover the whole image.
Use depth load and store to preserve cached tiles across passes. A pass
clear affects all mapped tiles.

On Vulkan, check `supports_image_atomic32()` before binding
`StorageTextureAtomicR32Uint` to a compute shader's
`texture_storage_2d<r32uint,atomic>`. Declare the view as a pass write.
For minima of finite nonnegative depths in [0, 1], initialize with
`AtlasInit::Word(1.0_f32.to_bits())`, bitcast normalized positive depth to
u32, reduce with `textureAtomicMin` and bitcast back on load. Clear retained
pages explicitly when reusing them. The atomic image uses a compute pass.
Hardware depth tests still require a depth attachment.

If full allocation or a synchronous clear would exceed the caller's budget,
use `create_texture_atlas_with_policy(handle, atlas, budget, SparsePolicy::RequireSparse)`.
It refuses dense fallback before allocating the dense texture. The original
constructor allows dense fallback, which may wait for initialization.

Use `AtlasUpdate::Delta` to change a subset of mappings. Both
`update_atlas_tiles` and `set_atlas_tiles` wait for completion, even when an
earlier enqueue already scheduled the requested set. For streaming, call
`enqueue_atlas_tiles` before dependent uploads or draws. `AtlasEnqueue::Queued`
orders the change ahead of subsequent work. `Unchanged` needs no new work.
On `Busy`, poll and retry the same update before submitting dependent work. Poll for failures
and use `has_pending_work()` to observe the queue draining. At capacity Metal
returns `AtlasEnqueue::Busy`. Vulkan waits for a free slot instead. Vulkan
orders sparse binds on the GPU, with binary semaphores on devices without
timeline semaphores. Rebuild residency after device loss.

Vulkan requires sparse binding on the graphics queue, 2D sparse residency,
strict nonresident reads and support for the image's format and usage.
Images needing separate metadata bindings or a mip tail require dense storage.
Vulkan charges sparse address space across images, buffers, temporary probes
and allocations awaiting retirement. Without Vulkan 1.3 maintenance4 or
`VK_KHR_maintenance4`, images use the format's conservative size bound
and buffers require dense storage. The page-size query can return `None`
when there is too little free address space for the probe.

Vulkan storage buffers have an independent sparse residency feature.
Query `sparse_buffer_page_size(&desc)` for the stride in bytes. Use
`create_sparse_buffer(handle, desc, budget)` for zero initialization or
`create_sparse_buffer_with_init(handle, desc, budget, init)` for a repeated
word. Both return `None` for dense storage. To refuse dense allocation use
`create_sparse_buffer_with_policy(handle, desc, budget, init, SparsePolicy::RequireSparse)`.
Sparse storage uses the ordinary
buffer handle, limits and bindings. Map half-open page ranges with
`BufferPageUpdate::Replace` or `Delta`. Call `enqueue_buffer_pages` to order
the change before later work or `update_buffer_pages` to wait. Unmapped
buffer reads return zero and writes into holes disappear. Image uploads to
holes are refused. A page removed and added in the same delta keeps its
contents. Map pages before first use.

For Vulkan qualification, set `EXACT_VULKAN_REQUIRE_SPARSE=1` on a device
known to support sparse color images, R32Uint atomics and sparse buffers.
The tests then fail on a dense fallback for those paths. Sparse depth is
checked independently for each supported format.

## Checks and bounds

Run these with `CARGO_BUILD_JOBS=4`:

```sh
cargo test --manifest-path gpu/Cargo.toml
cargo fmt --manifest-path gpu/Cargo.toml --all -- --check
cargo clippy --manifest-path gpu/Cargo.toml --all-targets -- -D warnings
cargo build --manifest-path gpu/Cargo.toml -p exact-gpu-wgpu --target wasm32-unknown-unknown
```

The acceptance fixture draws 100 instanced quads into 256 by 256 RGBA8 with reversed
depth. Fifty near green quads are submitted before fifty larger far red quads.
The required counts are 52,736 black, 9,600 red and 3,200 green pixels, with zero
pixel tolerance. Every overlap center must be green. A recorded replay and a
rebuild after simulated loss must reproduce exactly the same bytes.

The cost laws are stated before measurement:

- An empty frame reads or copies zero metadata entries; one small buffer write
  reads one, at retained populations 100 and 6,400, both live and retired. Counts
  measure entry payloads accessed, not ordered-map key comparisons. A validator
  that clones retained state fails the same bounds.
- A write of k bytes to a retained 1 MiB buffer uploads exactly k bytes, at k = 64
  and 65,536. A repeated upload for the unchanged request fails both bounds.
- One device-owned upload belt fills mapped chunks in runs of at most 2 MiB.
  After the first completed frame, 100 completed steady frames writing 64 KiB
  each create zero staging buffers. Completion returns chunks for reuse; more
  concurrent in-flight uploads can require more chunks. Replacing the belt
  every frame fails the same zero-allocation bound. Counters sit at actual
  allocation and copy sites and are absent from release builds.

Non-test Rust ceilings are 1,900 lines for device and 1,620 for wgpu, including the surface attachment allowance. The codec,
lifecycle and invalid-frame checks run without a GPU. A missing GPU makes the
headless acceptance fail with a named NOT RUN diagnostic. The wasm32 build is
the portability check; browser execution is checked by `bun gpu/web/check.mjs`.

## Slice limits

Pipelines are created during submission. Portable wire v5 carries WGSL shader
commands. Native recordings also carry baked shader keys and can request
two-sample textures. The browser ring refuses these tags before calling WebGPU.
The explicit native wgpu comparison entry can resolve baked keys to WGSL and
requires adapter format support for two samples. Ordinary wgpu construction
keeps the portable capability mask. The shader command checks its declared
capabilities before creating the module. Metal additionally checks 256-byte
alignment for buffer binding offsets.

The frame still owns its byte arena. Lending client memory without that copy is
reserved for later measurement. No product selects the native Metal executor
or painter.

### Inspecting a native bake

Set `EXACT_SHADER_DUMP` to an output directory to save the MSL passed to
Metal or the little-endian SPIR-V passed to the Vulkan validator. Files use
the entry name and a digest of their contents, so different vertex layouts
can coexist. Each `.stats` file records bytes, source lines or SPIR-V
instructions, reflected bindings, workgroup dimensions and the sum of
reachable WGSL workgroup variable sizes. The latter excludes driver padding.

### Trusted native compute

Use `TrustedCompute` only in a trusted build script. The WGSL contract
declares a single compute entry and its resources. The author must verify
that the native code respects the declared bindings, access ranges, workgroup
size and feature requirements. A validated binary alone cannot establish that
contract. Never accept native source or modules from a recording.

### WGSL specialization

The ordinary bake uses WGSL defaults. For explicit values call
`SpecializedShader::new(wgsl, &[("7", 4.0)], mode)` in `exact-gpu-bake`.
Use the decimal ID for an `@id` override and the name otherwise. The shader
exposes its reflection and Metal and Vulkan bakes.

* `Specialization::Baked` resolves expressions before reflection. Use it
  for array sizes, workgroup dimensions and dependent defaults.
* `Specialization::Native` preserves independent scalar overrides (bool,
  i32, u32, f16 and f32) as Metal function constants and SPIR-V specialization
  constants. The bake values become the defaults. Explicit IDs are reserved
  first. Other declarations take the lowest free ID in Naga declaration
  order. Give overrides an explicit ID for a stable runtime interface.

Register a native bake normally to use its defaults. To reuse it with new
values, construct `PipelineConstants` from typed ID/value pairs, call the
device's `register_specialized` and use `constants.key(baked_key)` in
`CreateBakedShaderModule`. The Vulkan caller must supply validated modules
and matching scalar types. Compute subgroup operations require a grant of
`Capabilities::COMPUTE_SUBGROUPS`. Select a portable variant when unavailable.
The grant covers basic, vote, arithmetic, ballot, shuffle and relative shuffle
operations and makes no promise about the number of lanes.

Rebake Metal shaders that use compute subgroups before deploying the grant
check. The bake records the requirement in the sealed manifest. Older
manifests lack that information and decode as portable shaders.

### Selecting Vulkan resources

Query `storage_limits()` on the selected adapter or open queue. Size each
allocation against `max_buffer_size` and each binding against
`max_storage_buffer_binding_size`. Partitioning one stage into smaller
descriptor windows leaves the range bound by other stages unchanged.
Check every stage, its offset alignment and the combined layout.

Use `atomic_capabilities()` to select a buffer or image shader before
registration. Keep a 32-bit path for adapters without 64-bit atomics.
`depth_atlas_tile_size()` estimates the tile budget before allocation.
The result of `create_depth_atlas` is authoritative for the requested extent.

`VulkanAdapter::with_mesh_program_for_shader` pairs the portable draw and
grid producer with their respective shader keys. The native storage group
still needs a distinct layout because descriptor sets precede pipeline
selection. The replacement producer must preserve the portable workgroup
size. The application supplies trusted modules and valid grid bounds.

### Metal scheduling and pipeline keys

Use `set_async_compute_passes(&[pass_id])` to nominate a pass even if
several passes use the same kernel. An empty slice restores serial execution.
This replaces any entry-based selection. Resource conflicts can still force a
join. Compare `submission_metrics` for the same frame under both policies.

Register mesh and tile replacements before pipeline creation with
`set_mesh_programs_for_shader` and `set_tile_programs_for_shader`.
The first keyed registration clears global entry-name matches. A global
setter replaces all keyed registrations of its kind. A mesh replacement
specifies both the draw key and the key of the compute producer.
Indirect mesh draws require Apple9 or later. Earlier families keep the
portable producer and draw. Sparse depth uses an automatically backed heap
and requires Apple8 or later. Sparse color requires Apple6 or later.
Use `depth_atlas_tile_size()` before sizing a depth atlas budget and handle
the dense fallback when creating the atlas.

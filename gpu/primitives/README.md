# Parallel compute primitives

Use `exact-gpu-primitives` with Exact storage buffers. A plan fixes the number
and layout of records. Their contents can change every frame. All offsets,
strides and keys use unsigned 32-bit words.

## Compact page requests

Suppose a page table has a four-word header and four words per page. The
third word of each page is nonzero when requested. Keep the header in the
source and write the selected records in order after a count in the output.

```rust
use exact_gpu_primitives::{Operation, Plan, Records};

let pages = Records { start: 4, stride: 4, field: 2, count: capacity };
let plan = Plan::new(pages, Operation::Compact { count_word: 0 }, 1)?;
let prepared = plan.prepare(&mut setup, scan_shader, first, page_table, requests)?;
```

The caller supplies distinct STORAGE buffers of at least `plan.input_bytes()`
and `plan.output_bytes()`. Reserve fresh handle indices starting at `first`
for two buffers, a bind group layout, a pipeline layout, a compute pipeline
and `plan.dispatches()` bind groups. Each resource kind has its own index space.

Call `prepared.dispatch(&mut frame)` inside a compute pass after producing
the flags. Subsequent GPU work can read the count at word zero and the
records starting at word one. The unused tail retains its previous contents.
Call `prepared.destroy(&mut frame)` outside a pass when retiring the plan.
The caller owns the shader and both storage buffers throughout.

## Shader selection

Bake `Kernel::Scan.wgsl()` for exclusive and inclusive scans, compaction
and stable radix sorting. Scans write one packed prefix per input record.
Sorting uses the selected field's low 1 to 32 bits and copies whole records.
A scan visits each level of 128-lane blocks upward, propagates offsets
through intermediate levels and adds each block's offset during scatter.
Up to 128 records fit in one dispatch including scatter. Sorting repeats
the scan once per bit. Compaction and sorting retain each selection bit
with the local rank so scatter can skip a second key lookup.

`Plan::new` sorts with `RadixStrategy::Retained`. `Plan::radix_sort` takes a
strategy: `AncestorReads` needs fewer dispatches above 16,384 records, and
`DirectKeys` carries the keys of one-word records instead of their indices.
Each has its own shader, which `plan.kernel()` names. Measure them on the
intended adapter before choosing one.

For `Operation::Reduce`, pass `device.capabilities()` as `granted`.
Bake both `Kernel::Tree` and `Kernel::Subgroup` for targets with varying
support. Register only the selected variant for the device. The tree has
no subgroup requirement. Both variants write one sum, minimum or maximum.

On Metal and Vulkan, use the normal Exact shader bake with empty vertex
layouts. Create the shader module with the registered key for
`plan.kernel()` and its `requires()` flags. Source access is compiled out
under `exact_baked_shaders`. The native tests in `tests/compute.rs` show
registration and readback. Linux execution requires a Vulkan adapter and
the pinned SPIRV-Tools 2025.1 validator.

Plans distribute groups of 128 records across rows of up to 65,535 groups.
The record span, output and scratch offsets must each fit in 32-bit words.
Check device buffer limits as well. Each plan allocates `scratch_bytes()`
for intermediate values and 256 bytes of parameters per dispatch.

## Portable texture tables

Use `TextureTable::new(0, [3, 7, 4, 8, 2])?` for five ordinary sampled
2D array bindings in group zero. The order defines the texture index.
Include `table.wgsl()` in the shader at bake time. Use
`table.layout(Stages::Compute)` and `table.bindings(views)` when recording.
Each binding counts toward the stage's sampled texture limit.

The group and first binding determine the two helper names. In this example,
`exact_load_0_3(index, xy, layer, mip)` loads a texel, and
`exact_sample_0_3(index, sampler_handle, uv, layer, mip)` samples with an
explicit floating-point level. Either returns zero for an invalid table index.
Different lanes can select different views without descriptor indexing.

Metal and Vulkan can also use the four-view `TextureHeap` with a
matching native shader when `supports_texture_heap()` is true. Select the
shader and binding layout together.

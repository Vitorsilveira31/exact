struct Params {
    count: u32,
    start: u32,
    stride: u32,
    field: u32,
    output: u32,
    operation: u32,
    argument: u32,
    stage: u32,
    length: u32,
    base: u32,
    parent: u32,
    total: u32,
}

@group(0) @binding(0) var<storage, read> src: array<u32>;
@group(0) @binding(1) var<storage, read_write> dst: array<u32>;
@group(0) @binding(2) var<storage, read_write> scratch: array<u32>;
@group(0) @binding(3) var<uniform> p: Params;

fn field(i: u32) -> u32 {
    return src[p.start + i * p.stride + p.field];
}

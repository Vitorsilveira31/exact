fn identity() -> u32 {
    return select(0u, 0xffffffffu, p.operation == 1u);
}

@compute @workgroup_size(128)
fn run(@builtin(workgroup_id) id: vec3u, @builtin(num_workgroups) grid: vec3u,
       @builtin(local_invocation_index) lane: u32) {
    let group = id.y * grid.x + id.x;
    // Discard padding uniformly before barriers and before multiplying by 128.
    // Empty input still needs group zero to publish a count or identity.
    if group > (max(p.length, 1u) - 1u) / 128u { return; }
    let i = group * 128u + lane;
    var value = identity();
    if i < p.length {
        if p.stage == 0u {
            value = field(i);
        } else {
            value = scratch[p.base + i];
        }
    }
    let result = reduce_block(lane, value);
    if lane == 0u {
        if p.length <= 128u {
            dst[p.output] = result;
        } else {
            scratch[p.parent + i / 128u] = result;
        }
    }
}

var<workgroup> accumulator: atomic<u32>;

fn reduce_block(lane: u32, value: u32) -> u32 {
    if lane == 0u { atomicStore(&accumulator, identity()); }
    workgroupBarrier();
    // Elect one active lane without assuming a width or contiguous lane mapping.
    let leader = subgroupBroadcastFirst(lane) == lane;
    switch p.operation {
        case 1u: {
            let part = subgroupMin(value);
            if leader { atomicMin(&accumulator, part); }
        }
        case 2u: {
            let part = subgroupMax(value);
            if leader { atomicMax(&accumulator, part); }
        }
        default: {
            let part = subgroupAdd(value);
            if leader { atomicAdd(&accumulator, part); }
        }
    }
    workgroupBarrier();
    return atomicLoad(&accumulator);
}

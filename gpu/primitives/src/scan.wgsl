var<workgroup> sums: array<u32, 256>;

fn contribution(i: u32) -> u32 {
    if p.base != 0u { return scratch[p.base + i]; }
    if p.operation >= 3u { return u32(zero_bit(i)); }
    let value = field(i);
    if p.operation == 2u { return u32(value != 0u); }
    return value;
}

fn scatter(i: u32, rank: u32, selected: bool, total: u32) {
    if p.operation >= 3u {
        radix_scatter(i, rank, selected, total);
    } else if p.operation == 2u {
        if selected { copy_record(i, rank); }
    } else {
        dst[p.output + i] = rank;
    }
}

@compute @workgroup_size(128)
fn run(@builtin(workgroup_id) id: vec3u, @builtin(num_workgroups) grid: vec3u,
       @builtin(local_invocation_index) lane: u32) {
    let group = id.y * grid.x + id.x;
    // Discard padding uniformly before barriers and before multiplying by 128.
    // Empty input still needs group zero to publish a count or identity.
    if group > (max(p.length, 1u) - 1u) / 128u { return; }
    let i = group * 128u + lane;
    if p.stage == 1u {
        if i < p.length { scratch[p.base + i] += scratch[p.parent + i / 128u]; }
        return;
    }
    if p.stage == 2u {
        if i == 0u && p.operation == 2u { dst[p.argument] = scratch[p.total]; }
        if i < p.count {
            let local = scratch[i];
            let rank = select(local, local >> 1u, p.operation >= 2u);
            var offset = scratch[p.parent + group];
            if ANCESTOR_READS {
                // Each packed level follows the preceding level's local ranks.
                var block = group;
                var base = p.parent;
                var length = (p.count - 1u) / 128u + 1u;
                // A u32 count has at most five levels of seven bits each.
                for (var level = 0u; level < 3u; level++) {
                    if length <= 128u { break; }
                    base += length;
                    block /= 128u;
                    offset += scratch[base + block];
                    length = (length - 1u) / 128u + 1u;
                }
            }
            var total = 0u;
            if p.operation >= 3u { total = scratch[p.total]; }
            scatter(i, rank + offset, (local & 1u) != 0u, total);
        }
        return;
    }

    var value = 0u;
    if i < p.length { value = contribution(i); }
    // Alternate halves so no lane overwrites a neighbor's input before
    // the next barrier. Keep the running sum local, including the last step.
    var sum = value;
    var bank = 0u;
    for (var k = 0u; k < 7u; k++) {
        let step = 1u << k;
        sums[bank + lane] = sum;
        workgroupBarrier();
        if lane >= step { sum += sums[bank + lane - step]; }
        bank ^= 128u;
    }
    var rank = sum - value;
    if p.base == 0u {
        if p.operation == 1u { rank = sum; }
        if p.count <= 128u {
            // The last barrier published the two half-block sums in bank zero.
            let total = sums[63] + sums[127];
            if i == 0u && p.operation == 2u { dst[p.argument] = total; }
            if i < p.count { scatter(i, rank, value != 0u, total); }
            return;
        }
        // A local predicate rank fits in seven bits. Carry its flag through
        // scatter so compaction and radix partition never gather the key twice.
        if p.operation >= 2u { rank = (rank << 1u) | value; }
    }
    if i < p.length { scratch[p.base + i] = rank; }
    if lane == 127u { scratch[p.parent + i / 128u] = sum; }
}

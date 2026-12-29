var<workgroup> partials: array<u32, 128>;

fn reduce_block(lane: u32, value: u32) -> u32 {
    partials[lane] = value;
    workgroupBarrier();
    for (var k = 0u; k < 7u; k++) {
        let step = 64u >> k;
        if lane < step {
            let a = partials[lane];
            let b = partials[lane + step];
            switch p.operation {
                case 1u: { partials[lane] = min(a, b); }
                case 2u: { partials[lane] = max(a, b); }
                default: { partials[lane] = a + b; }
            }
        }
        workgroupBarrier();
    }
    return partials[0];
}

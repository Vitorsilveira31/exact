// Two arrays after the scan hierarchy alternate as input and output.
fn items(parity: u32) -> u32 {
    return p.total + 1u + parity * p.count;
}

// For one-word records the key is the entire payload. Carry it directly
// to avoid gathering through a permutation on each subsequent bit.
fn radix_item(i: u32) -> u32 {
    if p.argument == 0u {
        if DIRECT_KEYS { return field(i); }
        return i;
    }
    return scratch[items(p.argument & 1u) + i];
}

fn zero_bit(i: u32) -> bool {
    var key = radix_item(i);
    if !DIRECT_KEYS { key = field(key); }
    return ((key >> p.argument) & 1u) == 0u;
}

fn copy_record(index: u32, rank: u32) {
    for (var j = 0u; j < p.stride; j++) {
        dst[p.output + rank * p.stride + j] = src[p.start + index * p.stride + j];
    }
}

fn radix_scatter(i: u32, zeros_before: u32, zero: bool, total: u32) {
    let item = radix_item(i);
    let ones_before = i - zeros_before;
    let rank = select(total + ones_before, zeros_before, zero);
    if p.operation == 4u {
        if DIRECT_KEYS { dst[p.output + rank] = item; }
        else { copy_record(item, rank); }
    } else {
        scratch[items(1u - (p.argument & 1u)) + rank] = item;
    }
}

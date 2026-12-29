if (pat >= 12u) {
    // Texels or tiles on each face of a box, faded where one is smaller than a pixel.
    let an = abs(n_in);
    var face = world.xy;
    if (an.y > max(an.x, an.z)) {
        face = world.xz;
    } else if (an.x > an.z) {
        face = world.zy;
    }
    let across = select(1.0, 16.0, pat == 12u) * inv_s;
    let square = floor(face * across);
    let near = square - 256.0 * floor(square / 256.0);
    var shade = 0.72 + 0.4 * abs(near.x + near.y - 2.0 * floor((near.x + near.y) * 0.5));
    if (pat == 12u) {
        let grain = floor(fx_hash2(near) * 4.0) / 3.0;
        let clump = floor(fx_hash2(floor(near * 0.25) + vec2f(31.0, 17.0)) * 3.0) / 2.0;
        shade = 0.78 + 0.28 * grain + 0.16 * clump;
    }
    let width = max(footprint.x, max(footprint.y, footprint.z)) * across;
    s.base *= mix(1.0, shade, pat_strength * (1.0 - smoothstep(0.7, 2.5, width)));
}

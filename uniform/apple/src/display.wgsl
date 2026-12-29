// Draws a tile in the colours of a display (LLP 1172.023.007 D11).
@group(0) @binding(0) var tile: texture_2d<f32>;
// The colours of `SIDE` parts of each channel: red to the right, green down, and a square for each
// blue, beside one another.
@group(0) @binding(1) var colours: texture_2d<f32>;
@group(0) @binding(2) var linear: sampler;

const SIDE = 33.0;

// One triangle over all of the target.
@vertex
fn vs_display(@builtin(vertex_index) vertex: u32) -> @builtin(position) vec4f {
    let far = vec2f(f32(vertex & 1u), f32(vertex >> 1u));
    return vec4f(far * 4.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_display(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let colour = textureLoad(tile, vec2i(position.xy), 0);
    let at = colour.rgb / max(colour.a, 1.0 / 255.0) * (SIDE - 1.0);
    let square = min(floor(at.b), SIDE - 2.0);
    let place = vec2f(square * SIDE + at.r + 0.5, at.g + 0.5);
    let size = vec2f(SIDE * SIDE, SIDE);
    let low = textureSampleLevel(colours, linear, place / size, 0.0).rgb;
    let high = textureSampleLevel(colours, linear, (place + vec2f(SIDE, 0.0)) / size, 0.0).rgb;
    return vec4f(mix(low, high, at.b - square) * colour.a, colour.a);
}

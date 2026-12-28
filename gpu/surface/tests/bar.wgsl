struct Corner {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
}

@vertex
fn corner(
    @builtin(vertex_index) index: u32,
    @location(0) rect: vec4f,
    @location(1) color: vec4f,
) -> Corner {
    let at = vec2f(f32(index & 1u), f32(index >> 1u));
    return Corner(vec4f(mix(rect.xy, rect.zw, at), 0.0, 1.0), color);
}

@fragment
fn fill(in: Corner) -> @location(0) vec4f {
    return in.color;
}

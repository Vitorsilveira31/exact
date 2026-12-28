enable wgpu_binding_array;
@group(0) @binding(0) var heap: binding_array<texture_2d_array<f32>, 8>;
@vertex fn vertex(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    return vec4f(f32(i & 1u) * 4.0 - 1.0, f32(i >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}
// Each of the eight pixels reads the view with its own index.
@fragment fn color(@builtin(position) p: vec4f) -> @location(0) vec4f {
    return textureLoad(heap[u32(p.x)], vec2i(0), 0, 0);
}

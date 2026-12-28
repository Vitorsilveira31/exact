struct Uniforms { time: f32, level: f32, resolution: vec2f, tint: vec3f, count: i32, devicePixelRatio: f32 }
@group(0) @binding(0) var<uniform> u: Uniforms;
@fragment fn fog(@builtin(position) at: vec4f) -> @location(0) vec4f {
    let place = at.xy / (u.resolution * u.devicePixelRatio);
    return vec4f(u.tint * (u.level + place.x), fract(u.time) + f32(u.count));
}

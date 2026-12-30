// game/3d/src/particles.wgsl
#ifndef EXACT_PARTICLE_SHADER_H
#define EXACT_PARTICLE_SHADER_H
#include "sprite-shader.h"

#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 1
#error Select the vertex or fragment stage for particles
#endif

#ifdef __METAL_VERSION__
struct ParticleOut {
    vec4 position [[position]];
    vec2 uv [[user(locn0)]];
    vec4 colour [[user(locn1)]];
    uint shape [[user(locn2), flat]];
};
#else
struct ParticleOut {
    vec4 position;
    vec2 uv;
    vec4 colour;
    uint shape;
};
#endif

// The WGSL uses reversed smoothstep edges. GLSL only defines ascending edges.
float fade(float end, float x) {
    float t = clamp((x - 1.0f) / (end - 1.0f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

#if EXACT_ENTRY == 0
struct ParticleGlobals {
    mat4 view_proj;
    vec2 viewport;
    float phase;
    uint instance_base;
    mat4 reads[4];
    uvec4 clock_tick;
};
struct ParticlePayload {
    vec4 v[10];
};

float particle_rand(uint seed, uint index, uint channel) {
    uint x = seed ^ (index * 747796405u + channel * 2891336453u + 1u);
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return float(x & 0x00ffffffu) / 16777216.0f;
}

float particle_elapsed(uvec4 k, uint lo, uint hi, float hz) {
    uint delta_lo = k.x - lo;
    uint delta_hi = k.y - hi - uint(k.x < lo);
    if (delta_hi >= 0x80000000u)
        return -1.0f;
    float ticks = float(delta_lo) + float(delta_hi) * 4294967296.0f + float(k.z) / 256.0f;
    return ticks / max(hz, 1.0f);
}

ParticleOut particle_vertex(uint index, mat4 m, uvec4 clock_tick, vec3 translation, ParticlePayload p) {
    ParticleOut result;
    result.position = vec4(0, 0, 0, 1);
    result.uv = vec2(0);
    result.colour = vec4(0);
    result.shape = 0u;

    uint particle = index / 6u;
    if (particle >= uint(p.v[7].z))
        return result;
    uint flags = uint(p.v[8].x);
    uvec4 bits = floatBitsToUint(p.v[7]);
    uint seed = bits.w;
    float elapsed = particle_elapsed(clock_tick, bits.x, bits.y, p.v[6].z);
    if (elapsed < 0.0f)
        return result;

    float r0 = particle_rand(seed, particle, 0u);
    float r1 = particle_rand(seed, particle, 1u);
    float r2 = particle_rand(seed, particle, 2u);
    float r3 = particle_rand(seed, particle, 3u);
    float r4 = particle_rand(seed, particle, 4u);
    float r5 = particle_rand(seed, particle, 5u);
    float r6 = particle_rand(seed, particle, 6u);
    float r7 = particle_rand(seed, particle, 7u);
    float life_min = max(p.v[6].x, 0.05f);
    float life = mix(life_min, max(p.v[6].y, life_min), r0);
    float age = elapsed;
    uint cycle = 0u;
    if ((flags & 1u) != 0u) {
        float phase_t = elapsed + r1 * life;
        cycle = uint(floor(phase_t / life));
        age = fract(phase_t / life) * life;
    } else if (age >= life) {
        return result;
    }
    float u = clamp(age / life, 0.0f, 1.0f);

    uint spawn = uint(p.v[0].w);
    vec3 extent = p.v[0].xyz;
    vec3 offset;
    if (spawn == 1u) {
        float theta = r2 * 6.2831853f;
        float z = r3 * 2.0f - 1.0f;
        float h = pow(r4, 0.3333333f);
        float radius = sqrt(max(1.0f - z * z, 0.0f)) * h;
        offset = vec3(radius * cos(theta), z * h, radius * sin(theta)) * extent;
    } else if (spawn == 2u) {
        float theta = r2 * 6.2831853f;
        float radius = sqrt(r3);
        offset = vec3(radius * cos(theta) * extent.x, 0.0f, radius * sin(theta) * extent.z);
    } else {
        uint s = seed ^ (cycle * 1597334677u);
        vec3 r = vec3(particle_rand(s, particle, 10u), particle_rand(s, particle, 11u),
                      particle_rand(s, particle, 12u));
        offset = (r * 2.0f - 1.0f) * extent;
    }

    vec3 direction = normalize(vec3(r5, r6, r7) * 2.0f - 1.0f + vec3(1e-4f));
    vec3 v0 = p.v[1].xyz + direction * (p.v[1].w * (0.35f + 0.65f * r2));
    vec3 accel = p.v[2].xyz;
    float drag = max(p.v[2].w, 0.0f);
    float decay = drag > 0.001f ? exp(-drag * age) : 1.0f;
    float travel = drag > 0.001f ? (1.0f - decay) / drag : age;
    vec3 displacement = v0 * travel + accel * (0.5f * age * age);
    vec3 velocity = v0 * decay + accel * age;
    if (p.v[5].w > 0.001f) {
        float wt = age * 2.4f + r1 * 6.2831853f;
        displacement += vec3(sin(wt + r2 * 6.28f), cos(wt * 0.8f + r3 * 6.28f) * 0.5f,
                             cos(wt + r4 * 6.28f)) * p.v[5].w;
    }

    vec3 origin = (flags & 2u) != 0u ? p.v[8].yzw : translation;
    vec3 world = origin + offset + displacement;
    vec3 right = normalize(vec3(m[0].x, m[1].x, m[2].x));
    vec3 up = normalize(vec3(m[0].y, m[1].y, m[2].y));
    vec3 axis_x = right;
    vec3 axis_y = up;
    float half_x = mix(p.v[5].x, p.v[5].y, u) * 0.5f;
    float half_y = half_x;
    float stretch = max(p.v[5].z, 1.0f);
    if (stretch > 1.01f) {
        vec2 projected = vec2(dot(velocity, right), dot(velocity, up));
        float speed = length(projected);
        if (speed > 1e-4f) {
            vec2 dir = projected / speed;
            axis_y = right * dir.x + up * dir.y;
            axis_x = right * dir.y - up * dir.x;
            half_y *= stretch;
        }
    }
    const vec2 corners[6] = {vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1)};
    vec2 corner = corners[index % 6u];
    vec3 vertex_world = world + axis_x * (corner.x * half_x) + axis_y * (corner.y * half_y);
    result.position = m * vec4(vertex_world, 1.0f);
    result.uv = corner;
    result.colour = mix(p.v[3], p.v[4], u);
    result.colour.a *= (flags & 4u) != 0u ? smoothstep(0.0f, 0.14f, u) * fade(0.72f, u) : fade(0.65f, u);
    result.shape = uint(p.v[6].w);
    return result;
}
#else
vec4 particle_fragment(vec2 p, vec4 colour, uint shape) {
    float r2 = dot(p, p);
    float mask;
    if (shape == 0u) {
        mask = exp(-r2 * 3.4f) * fade(0.15f, r2);
    } else if (shape == 1u) {
        mask = fade(0.35f, r2);
    } else if (shape == 2u) {
        mask = fade(0.15f, abs(p.x)) * fade(0.1f, abs(p.y));
    } else {
        float core = exp(-r2 * 6.0f);
        float horizontal = exp(-abs(p.y) * 9.0f) * fade(0.0f, abs(p.x));
        float vertical = exp(-abs(p.x) * 9.0f) * fade(0.0f, abs(p.y));
        mask = clamp(core + 0.75f * max(horizontal, vertical), 0.0f, 1.0f);
    }
    float alpha = colour.a * mask;
    if (alpha <= 0.004f) {
#ifdef __METAL_VERSION__
        discard_fragment();
#else
        discard;
#endif
    }
    return vec4(min(colour.rgb, vec3(60000.0f)), alpha);
}
#endif
#endif

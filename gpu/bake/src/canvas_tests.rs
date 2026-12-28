use super::*;

const FOG: &str = "struct Uniforms { time: f32, resolution: vec2f, tint: vec4f }
@group(0) @binding(0) var<uniform> u: Uniforms;
@fragment
fn main(@builtin(position) at: vec4f) -> @location(0) vec4f {
    return u.tint * vec4f(at.xy / u.resolution, u.time, 1.0);
}
";

#[test]
fn a_fragment_shader_names_its_entry_and_uniform_layout() {
    let fog = fragment(FOG).unwrap();
    let members: Vec<_> = fog
        .members
        .iter()
        .map(|m| (m.name.as_str(), m.kind, m.offset))
        .collect();
    assert_eq!(
        members,
        [
            ("time", "f32", 0),
            ("resolution", "vec2f", 8),
            ("tint", "vec4f", 16)
        ]
    );
    assert_eq!((fog.entry.as_str(), fog.size), ("main", 32));
    let plain = fragment("override level = 0.5;\n@fragment fn plain() -> @location(0) vec4f { return vec4f(level); }").unwrap();
    assert_eq!((plain.entry.as_str(), plain.size), ("plain", 0));
}

#[test]
fn a_shader_the_canvas_cannot_draw_is_refused_at_its_place() {
    let second = "@fragment fn other() -> @location(0) vec4f { return vec4f(); }";
    let group = "@group(0) @binding(0)";
    for (source, line, expected) in [
        (format!("{FOG}{second}"), 7, "found `main`, `other`"),
        (
            format!("{FOG}@compute @workgroup_size(1) fn work() {{}}"),
            7,
            "found `main`, `work`",
        ),
        ("const a = 1;".into(), 1, "found none"),
        (FOG.replace("u.time,", "u.speed,"), 5, "speed"),
        (
            FOG.replace("at: vec4f)", "at: vec4f, @location(0) uv: vec2f)"),
            4,
            "built-in values only",
        ),
        (
            FOG.replace("-> @location(0)", "-> @location(1)"),
            4,
            "@location(0) vec4f",
        ),
        (
            FOG.replace(group, "@group(1) @binding(0)"),
            2,
            "`u` must be a uniform struct",
        ),
        (
            FOG.replace("tint: vec4f", "tint: mat4x4f"),
            1,
            "uniform `tint` must be f32",
        ),
        (
            FOG.replace("time: f32", "time: i32")
                .replace("u.time", "f32(u.time)"),
            1,
            "must be f32",
        ),
        (FOG.replace("tint", "maxFps"), 1, "rename it"),
        (
            format!("{FOG}override level: f32;"),
            7,
            "needs a default value",
        ),
    ] {
        let refusal = fragment(&source).err().expect(expected);
        assert!(
            refusal.message.contains(expected),
            "{expected}: {refusal:?}"
        );
        assert_eq!(refusal.line, line, "{refusal:?}");
    }
}

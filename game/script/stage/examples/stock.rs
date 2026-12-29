//! Writes what the picture a check draws on the CPU shares with the page: a line of
//! JSON with the lights and the finishes, then each shape's counts, its vertices as
//! position and normal, and its indices.
use exact_game_stage::{finishes, haze, lighting, shapes};
use std::io::Write;

fn main() -> std::io::Result<()> {
    let lights: Vec<String> = (0..5)
        .map(|light| {
            let (rig, look) = lighting(light);
            let (sun, fill, sky, air) = (&rig.sun, &rig.fill, &rig.environment, &rig.atmosphere);
            let grade = look(rig.exposure).grade;
            format!(
                r#"{{"sun":{:?},"sunColour":{:?},"sunLux":{},"fill":{:?},"fillColour":{:?},"fillLux":{},"zenith":{:?},"horizon":{:?},"ground":{:?},"disc":{},"ambient":{},"fog":[{},{},{}],"rim":{:?},"rimStrength":{},"dusk":{:?},"duskStrength":{},"haze":{:?},"exposure":{},"contrast":{},"saturation":{},"lift":{},"gain":{}}}"#,
                [sun.direction.x, sun.direction.y, sun.direction.z],
                sun.colour,
                sun.illuminance,
                [fill.direction.x, fill.direction.y, fill.direction.z],
                fill.colour,
                fill.illuminance,
                sky.zenith,
                sky.horizon,
                sky.ground,
                sky.sun_disc,
                sky.ambient,
                sky.fog.density,
                sky.fog.falloff,
                sky.fog.base,
                air.rim_colour,
                air.rim_strength,
                air.dusk_colour,
                air.dusk_strength,
                haze(&rig),
                grade.exposure,
                grade.contrast,
                grade.saturation,
                grade.lift,
                grade.gain,
            )
        })
        .collect();
    let finishes: Vec<String> = finishes()
        .iter()
        .map(|finish| {
            format!(
                r#"{{"base":{:?},"metallic":{},"roughness":{}}}"#,
                finish.base, finish.metallic, finish.roughness
            )
        })
        .collect();
    let mut out = std::io::stdout().lock();
    writeln!(
        out,
        r#"{{"lights":[{}],"finishes":[{}],"shapes":{:?}}}"#,
        lights.join(","),
        finishes.join(","),
        shapes().iter().map(|(name, _)| *name).collect::<Vec<_>>()
    )?;
    for (_, shape) in shapes() {
        out.write_all(&(shape.vertices.len() as u32).to_le_bytes())?;
        out.write_all(&(shape.indices.len() as u32).to_le_bytes())?;
        for vertex in &shape.vertices {
            let (p, n) = (vertex.position, vertex.normal);
            for value in [p.x, p.y, p.z, n.x, n.y, n.z] {
                out.write_all(&value.to_le_bytes())?;
            }
        }
        for index in &shape.indices {
            out.write_all(&index.to_le_bytes())?;
        }
    }
    Ok(())
}

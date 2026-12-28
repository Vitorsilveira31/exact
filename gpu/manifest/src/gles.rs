//! One shader stage compiled for OpenGL ES 3.1: GLSL text, then a comment line for each unit
//! that the device binds. The comments follow the text because `#version` must come first, so a
//! device may hand the whole artifact to the driver.
use exact_gpu_device::Stages;

/// Texels in one row of a storage buffer's texture. At 16 bytes a texel, the 2,048 rows that
/// ES 3.1 promises (`GL_MAX_TEXTURE_SIZE`) hold 32 MiB.
pub const STORAGE_ROW: u32 = 1024;
/// Texture units that ES 3.1 promises each stage (`GL_MAX_*_TEXTURE_IMAGE_UNITS`).
pub const TEXTURE_UNITS: u32 = 16;
/// Uniform blocks that ES 3.1 promises each stage (`GL_MAX_*_UNIFORM_BLOCKS`).
pub const UNIFORM_BLOCKS: u32 = 12;

/// A resource's group and binding in the WGSL source.
pub type Place = (u32, u32);

/// What a texture unit or a uniform buffer binding point holds. Each starts with the unit.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Slot {
    Uniform(u32, Place),
    /// A read-only storage buffer as an `RGBA32UI` texture, `STORAGE_ROW` texels wide. Its
    /// filters must be nearest: an integer texture has no other.
    Storage(u32, Place),
    /// A texture and the one sampler it is read through. A texture read through two samplers
    /// has two units.
    Texture(u32, Place, Option<Place>),
    /// The uniform block of `facts`.
    Facts(u32),
}

/// A number ES 3.1 cannot ask the driver for. The device writes the facts of a stage in order,
/// four `u32`s to a `vec4`, into the block that `Slot::Facts` names.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Fact {
    /// Mip levels of the bound view.
    Levels(Place),
    /// Bytes of the bound storage range.
    Bytes(Place),
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct GlesShader {
    pub glsl: String,
    pub slots: Vec<Slot>,
    pub facts: Vec<Fact>,
}

/// The first texture unit and uniform binding point of a stage, so that the two stages of a
/// program never share one.
pub fn first_units(stage: Stages) -> (u32, u32) {
    match stage {
        Stages::Fragment => (TEXTURE_UNITS, UNIFORM_BLOCKS),
        _ => (0, 0),
    }
}

impl GlesShader {
    pub fn encode(&self) -> Vec<u8> {
        let slots = self.slots.iter().map(|slot| match *slot {
            Slot::Uniform(unit, (g, b)) => format!("uniform {unit} {g} {b}"),
            Slot::Storage(unit, (g, b)) => format!("storage {unit} {g} {b}"),
            Slot::Texture(unit, (g, b), None) => format!("texture {unit} {g} {b}"),
            Slot::Texture(unit, (g, b), Some((sg, sb))) => {
                format!("texture {unit} {g} {b} {sg} {sb}")
            }
            Slot::Facts(unit) => format!("facts {unit}"),
        });
        let facts = self.facts.iter().map(|fact| match *fact {
            Fact::Levels((g, b)) => format!("levels {g} {b}"),
            Fact::Bytes((g, b)) => format!("bytes {g} {b}"),
        });
        let lines = slots.chain(facts).map(|line| format!("//@ {line}\n"));
        (self.glsl.clone() + &lines.collect::<String>()).into_bytes()
    }

    /// Reads an artifact of `stage` and refuses one that a device with the least that ES 3.1
    /// promises could not bind.
    pub fn decode(stage: Stages, artifact: &[u8]) -> Result<Self, String> {
        let text = std::str::from_utf8(artifact).map_err(|_| "GLSL is not UTF-8; fix: rebake")?;
        if !text.starts_with("#version 310 es\n") {
            return Err("not GLSL ES 3.10; fix: rebake".into());
        }
        let end = text.find("\n//@ ").map_or(text.len(), |at| at + 1);
        let mut shader = Self {
            glsl: text[..end].into(),
            ..Self::default()
        };
        for line in text[end..].lines() {
            let wrong = || format!("unknown GLES slot `{line}`; fix: rebake");
            let mut words = line.strip_prefix("//@ ").ok_or_else(wrong)?.split(' ');
            let kind = words.next().unwrap_or_default();
            let numbers: Vec<u32> = words
                .map(str::parse)
                .collect::<Result<_, _>>()
                .map_err(|_| wrong())?;
            match (kind, &numbers[..]) {
                ("uniform", &[unit, g, b]) => shader.slots.push(Slot::Uniform(unit, (g, b))),
                ("storage", &[unit, g, b]) => shader.slots.push(Slot::Storage(unit, (g, b))),
                ("texture", &[unit, g, b]) => shader.slots.push(Slot::Texture(unit, (g, b), None)),
                ("texture", &[unit, g, b, sg, sb]) => {
                    shader
                        .slots
                        .push(Slot::Texture(unit, (g, b), Some((sg, sb))));
                }
                ("facts", &[unit]) => shader.slots.push(Slot::Facts(unit)),
                ("levels", &[g, b]) => shader.facts.push(Fact::Levels((g, b))),
                ("bytes", &[g, b]) => shader.facts.push(Fact::Bytes((g, b))),
                _ => return Err(wrong()),
            }
        }
        shader.check(stage)?;
        Ok(shader)
    }

    fn check(&self, stage: Stages) -> Result<(), String> {
        let (textures, blocks) = first_units(stage);
        let mut used = std::collections::BTreeSet::new();
        for slot in &self.slots {
            let (unit, first, most, what) = match *slot {
                Slot::Uniform(unit, _) | Slot::Facts(unit) => {
                    (unit, blocks, UNIFORM_BLOCKS, "uniform blocks")
                }
                Slot::Storage(unit, _) | Slot::Texture(unit, ..) => {
                    (unit, textures, TEXTURE_UNITS, "texture units")
                }
            };
            if !(first..first + most).contains(&unit) {
                return Err(format!(
                    "{stage:?} stage needs more than the {most} {what} ES 3.1 promises; fix: bind fewer resources"
                ));
            }
            if !used.insert((what, unit)) {
                return Err(format!("two of the {what} share unit {unit}; fix: rebake"));
            }
        }
        let block = self.slots.iter().any(|s| matches!(s, Slot::Facts(_)));
        if block == self.facts.is_empty() {
            return Err("GLES facts and their block disagree; fix: rebake".into());
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn shader(units: std::ops::Range<u32>) -> GlesShader {
        let mut slots: Vec<_> = units.map(|unit| Slot::Storage(unit, (1, unit))).collect();
        slots.extend([Slot::Uniform(0, (0, 0)), Slot::Facts(1)]);
        GlesShader {
            glsl: "#version 310 es\nvoid main() {}\n".into(),
            slots,
            facts: vec![Fact::Levels((2, 3)), Fact::Bytes((1, 0))],
        }
    }

    #[test]
    fn an_artifact_reads_back() {
        let mut shader = shader(0..14);
        shader.slots.extend([
            Slot::Texture(14, (1, 2), None),
            Slot::Texture(15, (1, 2), Some((1, 9))),
        ]);
        assert_eq!(
            GlesShader::decode(Stages::Vertex, &shader.encode()),
            Ok(shader)
        );
    }

    #[test]
    fn seeded_artifacts_a_device_cannot_bind_are_refused() {
        let refused = |stage, bytes: &[u8]| GlesShader::decode(stage, bytes).unwrap_err();
        let many = refused(Stages::Vertex, &shader(0..17).encode());
        assert!(many.contains("16 texture units"), "{many}");
        // A vertex stage's units are not a fragment stage's.
        let stage = refused(Stages::Fragment, &shader(0..1).encode());
        assert!(stage.contains("texture units"), "{stage}");
        let mut twice = shader(0..1);
        twice.slots.push(Slot::Storage(0, (1, 1)));
        assert!(refused(Stages::Vertex, &twice.encode()).contains("share unit 0"));
        let mut lone = shader(0..1);
        lone.facts.clear();
        assert!(refused(Stages::Vertex, &lone.encode()).contains("disagree"));
        let mut odd = shader(0..1).encode();
        odd.extend(b"//@ image 0 0 0\n");
        assert!(refused(Stages::Vertex, &odd).contains("`//@ image 0 0 0`"));
        assert!(refused(Stages::Vertex, b"#version 300 es\n").contains("3.10"));
    }
}

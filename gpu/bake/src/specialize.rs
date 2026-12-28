//! Pipeline overrides are resolved before reflection so structural changes
//! (including workgroup dimensions) agree with the compiled artifact.
use crate::reflect::Shader;
use exact_gpu_device::{ShaderReflection, VertexLayout};
use exact_gpu_manifest::{BakedMetalVariant, MetalMathMode, MetalTarget};
use naga::{
    Expression, Literal, Module,
    back::pipeline_constants::process_overrides,
    valid::{Capabilities, ValidationFlags, Validator},
};
use std::collections::{BTreeMap, BTreeSet};

pub struct SpecializedShader(pub(crate) Shader);

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Specialization {
    /// Resolve all expressions at bake time, including array and workgroup sizes.
    Baked,
    /// Keep independent scalar values as native function or specialization constants.
    Native,
}

impl SpecializedShader {
    /// Use decimal IDs for declarations with @id, and names for the rest.
    pub fn new(wgsl: &str, values: &[(&str, f64)], mode: Specialization) -> Result<Self, String> {
        let module = naga::front::wgsl::parse_str(wgsl).map_err(|e| e.emit_to_string(wgsl))?;
        let info = Validator::new(ValidationFlags::all(), Capabilities::all())
            .validate(&module)
            .map_err(|e| e.emit_to_string(wgsl))?;
        if mode == Specialization::Native {
            // process_overrides folds dependencies into literals. A later
            // driver override cannot update the folded dependent value.
            let kinds = naga::proc::ExpressionKindTracker::from_arena(&module.global_expressions);
            for (_, constant) in module.overrides.iter() {
                if constant.init.is_some_and(|init| !kinds.is_const(init)) {
                    let name = constant.name.as_deref().unwrap_or("<unnamed>");
                    return Err(format!(
                        "{name}: use baked specialization for dependent defaults"
                    ));
                }
            }
        }
        let mut sorted = BTreeMap::new();
        for &(key, value) in values {
            if !value.is_finite() || sorted.insert(key, value).is_some() {
                return Err(format!("invalid or duplicate override {key}"));
            }
        }
        let constants = sorted.iter().map(|(&k, &v)| (k.to_owned(), v)).collect();
        let (resolved, info) =
            process_overrides(&module, &info, None, &constants).map_err(|e| e.to_string())?;
        let mut shader = match mode {
            Specialization::Baked => {
                Shader::reflect(wgsl, resolved.into_owned(), info.into_owned())?
            }
            Specialization::Native => native(wgsl, &module, &resolved)?,
        };
        let mut identity = vec![match mode {
            Specialization::Native => 1,
            Specialization::Baked => 0,
        }];
        identity.extend(exact_gpu_manifest::shader_text_key(wgsl).0);
        for (key, value) in sorted {
            identity.extend(key.as_bytes());
            identity.push(0);
            identity.extend(value.to_bits().to_le_bytes());
        }
        shader.reflection.key.0 = exact_gpu_manifest::sha256(&identity);
        Ok(Self(shader))
    }
    pub fn reflection(&self) -> &ShaderReflection {
        &self.0.reflection
    }
    pub fn translate_metal(
        &self,
        layouts: &[VertexLayout],
    ) -> Result<crate::MetalTranslation, String> {
        let (sources, stages) = crate::metal::translate(&self.0, layouts)?;
        Ok(crate::MetalTranslation {
            sources,
            stages,
            reflection: self.0.reflection.clone(),
        })
    }
    pub fn bake_metal(
        &self,
        layouts: &[VertexLayout],
        target: MetalTarget,
        math: MetalMathMode,
    ) -> Result<BakedMetalVariant, String> {
        crate::metal::bake_metal_parsed(&self.0, layouts, target, math)
    }
    #[cfg(feature = "vulkan")]
    pub fn bake_vulkan(
        &self,
        layouts: &[&[VertexLayout]],
        validator: &crate::SpirvValidator,
    ) -> Result<exact_gpu_manifest::vulkan::BakedVulkanShader, String> {
        crate::vulkan::bake_parsed(&self.0, layouts, validator)
    }
}

pub(crate) struct Constant {
    pub name: String,
    pub id: u16,
    pub value: Literal,
    pub handle: naga::Handle<naga::GlobalVariable>,
}

// Naga requires resolved overrides and folds equal literals together. Private
// globals preserve distinct identities and uses through both writers. Replace
// only parser-reported declarations, then validate the resulting module.
fn native(wgsl: &str, module: &Module, resolved: &Module) -> Result<Shader, String> {
    let mut ids: BTreeSet<_> = module.overrides.iter().filter_map(|(_, o)| o.id).collect();
    let mut edits = Vec::new();
    let mut bindings = BTreeMap::new();
    let mut prefix = String::from("exactOverride");
    while wgsl.contains(&prefix) {
        prefix.push('X');
    }
    for (h, o) in module.overrides.iter() {
        let name = o
            .name
            .as_deref()
            .ok_or("use baked specialization for structural overrides")?;
        let id = match o.id {
            Some(id) => id,
            None => (0..=u16::MAX)
                .find(|id| ids.insert(*id))
                .ok_or("too many overrides")?,
        };
        let ty = match module.types[o.ty].inner {
            naga::TypeInner::Scalar(naga::Scalar::U32) => "u32",
            naga::TypeInner::Scalar(naga::Scalar::I32) => "i32",
            naga::TypeInner::Scalar(naga::Scalar::F32) => "f32",
            naga::TypeInner::Scalar(naga::Scalar::F16) => "f16",
            naga::TypeInner::Scalar(naga::Scalar::BOOL) => "bool",
            _ => {
                return Err(format!(
                    "{name}: native override requires bool, u32, i32, f16 or f32"
                ));
            }
        };
        let span = module
            .overrides
            .get_span(h)
            .to_range()
            .ok_or("missing override declaration")?;
        edits.push((span, format!("var<private> {name}: {ty};")));
        if let Some((_, c)) = resolved
            .constants
            .iter()
            .find(|(_, c)| c.name.as_deref() == Some(name))
        {
            let Expression::Literal(value) = resolved.global_expressions[c.init] else {
                return Err(format!(
                    "{name}: native specialization requires a scalar literal after folding"
                ));
            };
            bindings.insert(name, (id, value));
        }
    }
    let mut source = wgsl.to_owned();
    edits.sort_by_key(|(range, _)| range.start);
    for (span, replacement) in edits.into_iter().rev() {
        source.replace_range(span, &replacement);
    }
    let mut lowered = naga::front::wgsl::parse_str(&source).map_err(|e| {
        format!(
            "use baked specialization for structural overrides: {}",
            e.emit_to_string(&source)
        )
    })?;
    let mut constants = Vec::new();
    for (handle, var) in lowered.global_variables.iter_mut() {
        if let Some((id, value)) = var.name.as_deref().and_then(|name| bindings.remove(name)) {
            let name = format!("{prefix}{id}Value");
            var.name = Some(name.clone());
            constants.push(Constant {
                name,
                id,
                value,
                handle,
            });
        }
    }
    if !bindings.is_empty() {
        return Err("missing native override".into());
    }
    let info = Validator::new(ValidationFlags::all(), Capabilities::all())
        .validate(&lowered)
        .map_err(|e| e.emit_to_string(&source))?;
    let mut shader = Shader::reflect(wgsl, lowered, info)?;
    shader.constants = constants;
    Ok(shader)
}

pub(crate) fn metal(shader: &Shader, index: usize, mut source: String) -> Result<String, String> {
    for c in shader
        .constants
        .iter()
        .filter(|c| !shader.info.get_entry_point(index)[c.handle].is_empty())
    {
        let (ty, default) = match c.value {
            Literal::U32(v) => ("uint", format!("{v}u")),
            Literal::I32(v) => ("int", format!("as_type<int>({}u)", v as u32)),
            Literal::F32(v) => ("float", format!("as_type<float>({}u)", v.to_bits())),
            Literal::F16(v) => ("half", format!("as_type<half>(ushort({}u))", v.to_bits())),
            Literal::Bool(v) => ("bool", v.to_string()),
            _ => return Err("unsupported Metal function constant".into()),
        };
        let name = &c.name;
        let pattern = format!(" {name} = {{}};");
        let (head, tail) = source
            .split_once(&pattern)
            .ok_or_else(|| format!("missing Metal initializer for {name}"))?;
        source = format!(
            "constant {ty} {name}Arg [[function_constant({})]];\n{head} {name} = is_function_constant_defined({name}Arg) ? {name}Arg : {default};{tail}",
            c.id
        );
    }
    Ok(source)
}

// Patch only the pinned writer's output, before spirv-val. A private variable
// can take an OpSpecConstant initializer even when the default is also used
// as an unrelated literal elsewhere in the module.
#[cfg(feature = "vulkan")]
pub(crate) fn spirv(shader: &Shader, index: usize, words: &mut Vec<u32>) -> Result<(), String> {
    use ::spirv::{Decoration, Op, StorageClass};
    if shader.constants.is_empty() {
        return Ok(());
    }
    let mut pending: BTreeMap<_, _> = shader
        .constants
        .iter()
        .filter(|c| !shader.info.get_entry_point(index)[c.handle].is_empty())
        .map(|c| (c.name.as_str(), c))
        .collect();
    let mut variables = BTreeMap::new();
    let mut types = BTreeMap::new();
    let mut annotations = Vec::new();
    let mut insert = None;
    let mut at = 5;
    while at < words.len() {
        let len = (words[at] >> 16) as usize;
        let op = Op::from_u32(words[at] & 0xffff);
        let args = &words[at + 1..at + len];
        match (op, args) {
            (Some(Op::Name), [id, label @ ..]) => {
                let bytes: Vec<_> = label
                    .iter()
                    .flat_map(|w| w.to_le_bytes())
                    .take_while(|b| *b != 0)
                    .collect();
                if let Ok(name) = std::str::from_utf8(&bytes)
                    && let Some(c) = pending.remove(name)
                {
                    variables.insert(*id, c);
                }
            }
            (
                Some(Op::TypeVoid | Op::TypeBool | Op::TypeFloat | Op::TypeInt | Op::TypeStruct),
                _,
            ) => {
                insert.get_or_insert(at);
            }
            (Some(Op::TypePointer), [id, space, ty]) if *space == StorageClass::Private as u32 => {
                types.insert(*id, *ty);
            }
            (Some(Op::Variable), [ptr, id, space, ..])
                if *space == StorageClass::Private as u32 && variables.contains_key(id) =>
            {
                let c = variables.remove(id).unwrap();
                let ty = *types
                    .get(ptr)
                    .ok_or("missing specialization pointer type")?;
                let fresh = words[3];
                let mut spec = match c.value {
                    Literal::Bool(v) => vec![
                        3 << 16
                            | if v {
                                Op::SpecConstantTrue
                            } else {
                                Op::SpecConstantFalse
                            } as u32,
                        ty,
                        fresh,
                    ],
                    value => {
                        let bits = match value {
                            Literal::U32(v) => v,
                            Literal::I32(v) => v as u32,
                            Literal::F32(v) => v.to_bits(),
                            Literal::F16(v) => u32::from(v.to_bits()),
                            _ => return Err("unsupported specialization constant".into()),
                        };
                        vec![4 << 16 | Op::SpecConstant as u32, ty, fresh, bits]
                    }
                };
                annotations.extend([
                    4 << 16 | Op::Decorate as u32,
                    fresh,
                    Decoration::SpecId as u32,
                    u32::from(c.id),
                ]);
                spec.extend([5 << 16 | Op::Variable as u32, *ptr, *id, *space, fresh]);
                words[3] += 1;
                words.splice(at..at + len, spec.iter().copied());
                at += spec.len();
                continue;
            }
            _ => {}
        }
        at += len;
    }
    if !pending.is_empty() || !variables.is_empty() {
        return Err("missing SPIR-V override variable".into());
    }
    let insert = insert.ok_or("missing SPIR-V type section")?;
    words.splice(insert..insert, annotations);
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    const SOURCE: &str = "@id(8) override a:u32=1; override b:u32=1;
        override tint:f32=0.5; override enabled:bool=true;
        @group(0) @binding(0) var<storage,read_write> output:u32;
        @compute @workgroup_size(1) fn main(){if enabled {output=a+b+1u+u32(tint);}}";
    #[test]
    fn dependent_defaults_require_baked_specialization() {
        let source = "override a:u32=1u; override b:u32=a+1u;
            @group(0) @binding(0) var<storage,read_write> data:u32;
            @compute @workgroup_size(1) fn main(){data=b;}";
        let values = [("a", 5.)];
        assert!(SpecializedShader::new(source, &values, Specialization::Native).is_err());
        let baked = SpecializedShader::new(source, &values, Specialization::Baked).unwrap();
        let module = &baked.0.module;
        let (_, b) = module
            .constants
            .iter()
            .find(|(_, c)| c.name.as_deref() == Some("b"))
            .unwrap();
        assert!(matches!(
            module.global_expressions[b.init],
            Expression::Literal(Literal::U32(6))
        ));
    }

    #[test]
    fn structural_overrides_and_identity() {
        let src = "override width:u32; @compute @workgroup_size(width) fn main(){}";
        let shader = SpecializedShader::new(src, &[("width", 8.)], Specialization::Baked).unwrap();
        assert_eq!(
            shader.translate_metal(&[]).unwrap().stages[0].workgroup_size,
            [8, 1, 1]
        );
        for values in [
            &[][..],
            &[("bad", 1.)],
            &[("width", 0.)],
            &[("width", 1.), ("width", 2.)],
        ] {
            assert!(SpecializedShader::new(src, values, Specialization::Baked).is_err());
        }
        assert!(SpecializedShader::new(src, &[("width", 8.)], Specialization::Native).is_err());
        let key = |v: &[(&str, f64)]| {
            SpecializedShader::new(SOURCE, v, Specialization::Native)
                .unwrap()
                .reflection()
                .key
        };
        assert_eq!(key(&[("8", 1.), ("b", 2.)]), key(&[("b", 2.), ("8", 1.)]));
        assert_ne!(key(&[("8", 1.)]), key(&[("8", 2.)]));
    }
    #[test]
    fn native_function_constants_stay_distinct() {
        let shader = SpecializedShader::new(SOURCE, &[], Specialization::Native).unwrap();
        let source = &shader.translate_metal(&[]).unwrap().sources[0];
        assert_eq!(
            source.matches("[[function_constant(").count(),
            4,
            "{source}"
        );
        assert!(source.contains("function_constant(8)"));
        #[cfg(target_os = "macos")]
        shader
            .bake_metal(&[], MetalTarget::MacOs, MetalMathMode::Safe)
            .unwrap();
    }
    #[cfg(feature = "vulkan")]
    #[test]
    #[ignore = "requires pinned SPIR-V validator"]
    fn native_spirv_specialization() {
        let shader = SpecializedShader::new(SOURCE, &[], Specialization::Native).unwrap();
        let validator =
            crate::SpirvValidator::open(std::env::var_os("EXACT_SPIRV_VAL").unwrap()).unwrap();
        // A sampler can precede every user-defined scalar type. Specialization
        // annotations still belong before the first declaration.
        let sampler_first = "@group(0) @binding(0) var smp: sampler;
            @group(0) @binding(1) var tex: texture_2d<f32>;
            override gain:f32=0.5;
            @fragment fn shade() -> @location(0) vec4f {
                return textureSample(tex, smp, vec2f(0.5)) * gain;
            }";
        SpecializedShader::new(sampler_first, &[], Specialization::Native)
            .unwrap()
            .bake_vulkan(&[&[]], &validator)
            .unwrap();
        let artifact = shader.bake_vulkan(&[&[]], &validator).unwrap();
        let words = &artifact.modules[0];
        assert_eq!(
            words
                .windows(4)
                .filter(|w| w[0] == 4 << 16 | spirv::Op::Decorate as u32
                    && w[2] == spirv::Decoration::SpecId as u32)
                .count(),
            4
        );
    }
}

#[test]
fn half_constants_keep_full_precision_storage() {
    let source = "enable f16; @id(7) override gain:f16=0.5h;
        @group(0) @binding(0) var<storage,read_write> data:vec2f;
        @compute @workgroup_size(1) fn scale(){data=vec2f(vec2h(data)*gain);}";
    let shader = SpecializedShader::new(source, &[], Specialization::Native).unwrap();
    assert_eq!(
        shader.reflection().entries[0].bindings[0].min_binding_size,
        8
    );
    let msl = &shader.translate_metal(&[]).unwrap().sources[0];
    assert!(
        msl.contains("constant half") && msl.contains("function_constant(7)"),
        "{msl}"
    );
    #[cfg(feature = "vulkan")]
    {
        let words = &crate::vulkan::translate_modules(&shader.0).unwrap()[0];
        assert!(exact_gpu_manifest::vulkan::spirv_uses_f16(words));
        assert!(
            words
                .windows(4)
                .any(|w| w[0] == 4 << 16 | spirv::Op::SpecConstant as u32 && w[3] == 0x3800)
        );
    }
    #[cfg(target_os = "macos")]
    shader
        .bake_metal(&[], MetalTarget::MacOs, MetalMathMode::Safe)
        .unwrap();
}

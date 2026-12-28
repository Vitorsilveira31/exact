use crate::{BindingLayout, Refusal, Topology, VertexFormat};
use exact_gpu_device::{
    BlendComponent, BlendFactor, BlendOp, BlendState, ShaderKey, VertexAttribute, VertexLayout,
    VertexStep,
};

/// One render pipeline. The canvas's pixel format is the host's, so it is not named here.
#[derive(Clone, Copy, Debug)]
pub struct Pipeline {
    /// [`wgsl!`](crate::wgsl) with a file beside the source that names it.
    pub wgsl: Shader,
    pub vertex: &'static str,
    pub fragment: &'static str,
    /// What each instance reads from the vertex buffer, packed in this order at
    /// `@location(0)` and up. A pipeline that reads none derives its corners from
    /// `@builtin(vertex_index)`.
    pub instance: &'static [VertexFormat],
    /// What `@group(0)` binds.
    pub bindings: &'static [BindingLayout],
    pub topology: Topology,
    pub blend: Blend,
}

/// How a fragment meets the picture below it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Blend {
    /// It replaces the picture.
    Replace,
    /// It covers the picture by its alpha. The shader returns premultiplied colour.
    Over,
}

/// A WGSL file. A native release build holds its name alone.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Shader {
    pub file: &'static str,
    pub text: Option<&'static str>,
}

/// Names a WGSL file by its path from the source file that calls this.
#[cfg(not(exact_baked_shaders))]
#[macro_export]
macro_rules! wgsl {
    ($file:literal) => {
        $crate::Shader {
            file: $file,
            text: ::core::option::Option::Some(::core::include_str!($file)),
        }
    };
}
/// Names a WGSL file whose shaders the build has compiled.
#[cfg(exact_baked_shaders)]
#[macro_export]
macro_rules! wgsl {
    ($file:literal) => {
        $crate::Shader {
            file: $file,
            text: ::core::option::Option::None,
        }
    };
}

impl Blend {
    pub(crate) fn state(self) -> Option<BlendState> {
        let over = BlendComponent {
            src: BlendFactor::One,
            dst: BlendFactor::OneMinusSrcAlpha,
            operation: BlendOp::Add,
        };
        (self == Self::Over).then(|| BlendState {
            color: over.clone(),
            alpha: over,
        })
    }
}

impl Pipeline {
    /// The layout of the vertex buffer that [`Self::instance`] describes.
    pub fn vertices(&self) -> Vec<VertexLayout> {
        let mut stride = 0;
        let attributes: Vec<_> = (0..)
            .zip(self.instance)
            .map(|(location, &format)| {
                let offset = stride;
                stride += match format {
                    VertexFormat::Float32 | VertexFormat::Uint32 | VertexFormat::Unorm8x4 => 4,
                    VertexFormat::Float32x2 => 8,
                    VertexFormat::Float32x3 => 12,
                    VertexFormat::Float32x4 => 16,
                };
                VertexAttribute {
                    format,
                    offset,
                    location,
                }
            })
            .collect();
        if attributes.is_empty() {
            return Vec::new();
        }
        vec![VertexLayout {
            stride,
            step: VertexStep::Instance,
            attributes,
        }]
    }
}

/// What a bake writes for one surface: a key for each of its pipelines, then the executor's
/// shader manifest.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Bundle<'a> {
    pub keys: Vec<ShaderKey>,
    pub manifest: &'a [u8],
}
impl<'a> Bundle<'a> {
    pub fn encode(&self) -> Vec<u8> {
        let mut out = (self.keys.len() as u32).to_le_bytes().to_vec();
        out.extend(self.keys.iter().flat_map(|key| key.0));
        out.extend(self.manifest);
        out
    }
    /// Refuses a bundle that was baked for other pipelines than `pipelines`.
    pub fn decode(bytes: &'a [u8], pipelines: usize) -> Result<Self, Refusal> {
        let stale = "The baked shaders are not those of PIPELINES. Build the app again.";
        let (count, rest) = bytes.split_first_chunk::<4>().ok_or(stale)?;
        let length = pipelines * 32;
        if u32::from_le_bytes(*count) as usize != pipelines || rest.len() < length {
            return Err(stale.into());
        }
        let (keys, manifest) = rest.split_at(length);
        Ok(Self {
            keys: keys
                .as_chunks::<32>()
                .0
                .iter()
                .map(|k| ShaderKey(*k))
                .collect(),
            manifest,
        })
    }
}

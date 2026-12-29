//! Native selection among sampled 2D array textures.
use crate::TextureTable;
#[cfg(not(exact_baked_shaders))]
use crate::table::append_helpers;
use exact_gpu_device::*;

/// A flat index over N four-view bindings. Use only when the Metal or Vulkan
/// device reports `supports_texture_heap()`. Budget one Metal argument buffer
/// or four Vulkan sampled images per binding, alongside other stage resources.
/// Declare reads for every texture in all N bindings, including unselected views.
#[derive(Clone, Copy, Debug)]
pub struct TextureHeap<const N: usize> {
    group: u32,
    slots: [u32; N],
}

impl<const N: usize> TextureHeap<N> {
    /// Supply distinct binding numbers in index order, with gaps if needed.
    pub fn new(group: u32, slots: [u32; N]) -> Result<Self, &'static str> {
        TextureTable::new(group, slots)?;
        Ok(Self { group, slots })
    }

    pub fn group(&self) -> u32 {
        self.group
    }

    pub fn layout(&self, visibility: Stages) -> [BindingLayout; N] {
        self.slots.map(|binding| BindingLayout {
            binding,
            visibility,
            kind: BindingKind::TextureHeap,
        })
    }

    /// Shader index `4 * i + j` selects `views[i][j]`.
    pub fn bindings(&self, views: [[Handle<TextureView>; 4]; N]) -> [Binding; N] {
        std::array::from_fn(|i| Binding {
            binding: self.slots[i],
            resource: BindingResource::TextureHeap(views[i]),
        })
    }

    /// Emit exact_heap_load_G_B and exact_heap_sample_G_B for group G and
    /// first binding B. Explicit levels allow nonuniform indices. Out-of-range
    /// indices return transparent black.
    #[cfg(not(exact_baked_shaders))]
    pub fn wgsl(&self) -> String {
        let mut src = String::from("enable wgpu_binding_array;\n");
        self.append_wgsl(&mut src);
        src
    }

    /// Append another heap to a shader that already enables wgpu_binding_array.
    #[cfg(not(exact_baked_shaders))]
    pub fn append_wgsl(&self, src: &mut String) {
        use std::fmt::Write;
        let g = self.group;
        for b in self.slots {
            writeln!(src, "@group({g}) @binding({b}) var exact_heap_{g}_{b}: binding_array<texture_2d_array<f32>, 4>;").unwrap();
        }
        append_helpers(src, "exact_heap", g, &self.slots, "index / 4u", |b| {
            format!("exact_heap_{g}_{b}[index % 4u]")
        });
    }
}

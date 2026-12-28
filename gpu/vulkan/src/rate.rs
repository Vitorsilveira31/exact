//! Single-sample pipeline shading rates. The driver lists supported sizes
//! separately for each rasterization sample count.
use ash::vk;

pub(crate) fn supported(rates: &[vk::PhysicalDeviceFragmentShadingRateKHR<'_>]) -> bool {
    rates.iter().any(|r| {
        r.sample_counts.contains(vk::SampleCountFlags::TYPE_1)
            && r.fragment_size
                == vk::Extent2D {
                    width: 2,
                    height: 2,
                }
    })
}

pub(crate) fn pipeline(
    samples: vk::SampleCountFlags,
    stages: &[(vk::ShaderStageFlags, vk::ShaderModule, std::ffi::CString)],
    entry: Option<&str>,
) -> bool {
    samples == vk::SampleCountFlags::TYPE_1
        && entry.is_some_and(|entry| {
            stages.iter().any(|(stage, _, name)| {
                *stage == vk::ShaderStageFlags::FRAGMENT && name.as_bytes() == entry.as_bytes()
            })
        })
}

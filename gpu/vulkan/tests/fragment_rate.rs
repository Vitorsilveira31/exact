#[path = "../src/rate.rs"]
mod rate;
use ash::vk::{self, SampleCountFlags as Samples};

#[test]
fn coarse_rate_requires_a_single_sample_and_an_opted_in_fragment() {
    let mut size = vk::PhysicalDeviceFragmentShadingRateKHR::default()
        .fragment_size(vk::Extent2D {
            width: 2,
            height: 2,
        })
        .sample_counts(Samples::TYPE_4);
    assert!(!rate::supported(&[size]));
    size.sample_counts |= Samples::TYPE_1;
    assert!(rate::supported(&[size]));
    size.fragment_size.width = 1;
    assert!(!rate::supported(&[size]));
    let stages = [(
        vk::ShaderStageFlags::FRAGMENT,
        vk::ShaderModule::null(),
        c"far".to_owned(),
    )];
    assert!(rate::pipeline(Samples::TYPE_1, &stages, Some("far")));
    assert!(!rate::pipeline(Samples::TYPE_4, &stages, Some("far")));
    assert!(!rate::pipeline(Samples::TYPE_1, &stages, Some("near")));
    assert!(!rate::pipeline(Samples::TYPE_1, &stages, None));
}

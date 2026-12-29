#![cfg(any(target_os = "windows", target_os = "linux"))]
#[path = "../../wgpu/tests/fixtures/dynamic.rs"]
mod dynamic;
use exact_gpu_device::*;

#[test]
#[ignore = "requires Vulkan and SPIRV-Tools 2025.1"]
fn dynamic_offsets_select_and_reset_each_dispatch_and_draw() {
    use std::time::{Duration, Instant};
    let mut device = exact_gpu_vulkan::VulkanDevice::new(Capabilities::default()).unwrap();
    let validator = exact_gpu_bake::SpirvValidator::open(
        std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()),
    )
    .unwrap();
    let shader = exact_gpu_bake::bake_vulkan(dynamic::SOURCE, &[&[]], &validator).unwrap();
    let mut frame = dynamic::frame();
    frame.commands[0] =
        Command::CreateBakedShaderModule(Handle::new(0, 1), shader.reflection.key, Capabilities(0));
    // SAFETY: The pinned validator checked these exact words during baking.
    unsafe { device.register_shaders(vec![shader]) }.unwrap();
    device.submit(SubmissionId(1), &frame);
    let mut replies = Vec::new();
    let deadline = Instant::now() + Duration::from_secs(15);
    loop {
        replies.extend(device.poll());
        if !device.has_pending_work() {
            break;
        }
        assert!(Instant::now() < deadline);
        std::thread::yield_now();
    }
    dynamic::verify(&replies);
}

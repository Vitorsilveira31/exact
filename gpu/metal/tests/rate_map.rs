#![cfg(target_os = "macos")]
#[allow(dead_code)]
mod support;
use exact_gpu_device::{Command::*, *};
use exact_gpu_metal::MetalDevice;

#[test]
fn rasterization_rate_map_pass() {
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let size = Size {
        width: 512,
        height: 512,
    };
    let rates = [0.5, 1., 1., 0.5];
    let map = device.set_rasterization_rate_map(7, size, &rates, &rates);
    if !device.supports_rasterization_rate_map() {
        assert!(map.is_err());
        return;
    }
    let physical = map.unwrap();
    assert!(physical.width > 0 && physical.width < size.width);
    assert_eq!(device.share_rasterization_rate_map(7, 8).unwrap(), physical);
    let screen = [64.5, 256.25];
    let mapped = device.rasterization_screen_to_physical(7, screen).unwrap();
    let uniform_x = screen[0] * physical.width as f32 / size.width as f32;
    assert!(mapped[0] < uniform_x - 1.0, "{mapped:?} vs {uniform_x}");
    assert_eq!(
        device.rasterization_screen_to_physical(8, screen).unwrap(),
        mapped
    );
    for point in [[f32::NAN, 0.], [0., f32::INFINITY], [-1., 0.], [513., 0.]] {
        assert!(device.rasterization_screen_to_physical(7, point).is_err());
    }
    assert!(
        device
            .rasterization_physical_to_screen(7, [512., 0.])
            .is_err()
    );
    assert_eq!(
        device
            .rasterization_screen_to_physical(7, [0., 0.])
            .unwrap(),
        [0., 0.]
    );
    device.lose_device();
    assert!(device.rasterization_physical_to_screen(8, mapped).is_err());
    device.recover_device().unwrap();
    device.poll();
    device.clear_rasterization_rate_map(7);
    assert!(device.share_rasterization_rate_map(7, 8).is_err());
    assert!(device.rasterization_screen_to_physical(7, screen).is_err());
    let restored = device.rasterization_physical_to_screen(8, mapped).unwrap();
    for (actual, expected) in restored.into_iter().zip(screen) {
        assert!((actual - expected).abs() < 0.01, "{restored:?}");
    }
    assert_eq!(device.share_rasterization_rate_map(8, 7).unwrap(), physical);
    device.clear_rasterization_rate_map(8);
    let texture = Handle::new(0, device.generation());
    let view = Handle::new(0, device.generation());
    let frame = Frame {
        bytes: vec![],
        commands: vec![
            CreateTexture(
                texture,
                TextureDesc {
                    size,
                    format: Format::Rgba8Unorm,
                    usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
                    samples: SampleCount::One,
                    layers: 0,
                },
            ),
            CreateTextureView(view, texture),
            BeginRenderPass(PassDesc {
                pass: 7,
                colors: vec![ColorAttachment {
                    view,
                    resolve: None,
                    load: ColorLoad::Clear([Scalar::new(1.); 4]),
                    store: Store::Store,
                }],
                depth: None,
                reads: vec![],
            }),
            EndRenderPass,
            ReadTexture { texture, into: 1 },
        ],
    };
    let replies = support::replay(&mut device, &[frame]);
    assert!(
        replies
            .iter()
            .any(|r| matches!(&r.body,ReplyBody::Readback{bytes,..} if bytes[..4]==[255;4]))
    );
    device.clear_rasterization_rate_map(7);
}

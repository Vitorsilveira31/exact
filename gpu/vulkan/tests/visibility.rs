#[path = "../src/visibility.rs"]
mod visibility;
use ash::vk::FormatFeatureFlags as F;
use visibility::VisibilityReduction as Path;

#[test]
fn visibility_reduction_falls_back_for_each_missing_feature() {
    let features = F::STORAGE_IMAGE | F::STORAGE_IMAGE_ATOMIC | F::TRANSFER_DST;
    assert_eq!(Path::select(true, true, true, features), Path::Image64);
    for missing in [F::STORAGE_IMAGE, F::STORAGE_IMAGE_ATOMIC, F::TRANSFER_DST] {
        let path = Path::select(true, true, true, features & !missing);
        assert!(path.supports_buffer_atomic64());
        assert!(!path.supports_image_atomic64());
    }
    assert_eq!(Path::select(true, true, false, features), Path::Buffer64);
    assert_eq!(Path::select(false, true, true, features), Path::Dual32);
    assert_eq!(Path::select(true, false, true, features), Path::Dual32);
}

#[test]
fn atomic_capabilities_track_the_enabled_device_paths() {
    for (path, buffer, image) in [
        (Path::Dual32, false, false),
        (Path::Buffer64, true, false),
        (Path::Image64, true, true),
    ] {
        let caps = visibility::AtomicCapabilities::from(path);
        assert_eq!((caps.buffer_atomic64, caps.image_atomic64), (buffer, image));
    }
}

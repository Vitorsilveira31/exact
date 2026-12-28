use super::*;
use objc2::AnyThread;
use std::ptr::NonNull;

pub(crate) fn supports_rate_map(device: &ProtocolObject<dyn MTLDevice>) -> bool {
    // SAFETY: This query always asks for one layer.
    unsafe { device.supportsRasterizationRateMapWithLayerCount(1) }
}

pub(crate) fn rate_map(
    device: &ProtocolObject<dyn MTLDevice>,
    screen: Size,
    horizontal: &[f32],
    vertical: &[f32],
) -> Result<(Obj<dyn MTLRasterizationRateMap>, Size), String> {
    let count = MTLSize {
        width: horizontal.len(),
        height: vertical.len(),
        depth: 1,
    };
    let size = MTLSize {
        width: screen.width as usize,
        height: screen.height as usize,
        depth: 1,
    };
    // SAFETY: Both validated, nonempty arrays are copied by the initializer.
    // The descriptor has one layer and a nonempty logical extent.
    unsafe {
        let layer = MTLRasterizationRateLayerDescriptor::initWithSampleCount_horizontal_vertical(
            MTLRasterizationRateLayerDescriptor::alloc(),
            count,
            NonNull::from(&horizontal[0]),
            NonNull::from(&vertical[0]),
        );
        let desc =
            MTLRasterizationRateMapDescriptor::rasterizationRateMapDescriptorWithScreenSize_layer(
                size, &layer,
            );
        let map = device
            .newRasterizationRateMapWithDescriptor(&desc)
            .ok_or("Metal refused rasterization rate map")?;
        let physical = map.physicalSizeForLayer(0);
        if physical.width > size.width || physical.height > size.height {
            return Err("Metal physical rate map exceeds attachment size".into());
        }
        Ok((
            map,
            Size {
                width: physical.width as u32,
                height: physical.height as u32,
            },
        ))
    }
}

pub(crate) enum RateSpace {
    Screen,
    Physical,
}

pub(crate) fn rate_coordinates(
    map: &ProtocolObject<dyn MTLRasterizationRateMap>,
    [x, y]: [f32; 2],
    from: RateSpace,
) -> [f32; 2] {
    let point = MTLCoordinate2D { x, y };
    // SAFETY: rate_map creates a single-layer map. Layer zero always exists.
    let mapped = unsafe {
        match from {
            RateSpace::Screen => map.mapScreenToPhysicalCoordinates_forLayer(point, 0),
            RateSpace::Physical => map.mapPhysicalToScreenCoordinates_forLayer(point, 0),
        }
    };
    [mapped.x, mapped.y]
}

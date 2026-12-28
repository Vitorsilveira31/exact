use super::*;
use std::rc::Rc;

pub(super) type RateMap = Rc<RateMapData>;

pub(super) struct RateMapData {
    physical: Size,
    pub screen: Size,
    pub raw: Obj<dyn MTLRasterizationRateMap>,
    horizontal: Vec<f32>,
    vertical: Vec<f32>,
}

fn validate(screen: Size, horizontal: &[f32], vertical: &[f32]) -> Result<(), String> {
    for (axis, extent) in [(horizontal, screen.width), (vertical, screen.height)] {
        if axis.is_empty()
            || axis.len() > extent as usize
            || extent > 16384
            || !axis.iter().all(|&x| x > 0. && x <= 1.)
        {
            return Err("Metal rate map requires a nonempty screen and positive rates up to one, at most one per pixel".into());
        }
    }
    Ok(())
}

impl MetalDevice {
    pub fn supports_rasterization_rate_map(&self) -> bool {
        ffi::supports_rate_map(&self.raw)
    }

    /// Apply a single-layer map to this pass ID. Attachments retain their
    /// logical screen size. The returned size bounds the physical output
    /// that a subsequent reconstruction pass should sample.
    pub fn set_rasterization_rate_map(
        &mut self,
        pass: u32,
        screen: Size,
        horizontal: &[f32],
        vertical: &[f32],
    ) -> Result<Size, String> {
        validate(screen, horizontal, vertical)?;
        if !self.supports_rasterization_rate_map() {
            return Err("Metal rasterization rate maps unavailable".into());
        }
        let (raw, physical) = ffi::native("create rasterization rate map", || {
            ffi::rate_map(&self.raw, screen, horizontal, vertical)
        })??;
        self.rate_maps.insert(
            pass,
            Rc::new(RateMapData {
                physical,
                screen,
                raw,
                horizontal: horizontal.to_vec(),
                vertical: vertical.to_vec(),
            }),
        );
        Ok(physical)
    }

    /// Bind the current map of `source_pass` to `pass` and return its physical
    /// size. Clearing or replacing either binding leaves the other intact.
    pub fn share_rasterization_rate_map(
        &mut self,
        source_pass: u32,
        pass: u32,
    ) -> Result<Size, String> {
        let map = self
            .rate_maps
            .get(&source_pass)
            .ok_or("Metal source pass has no rasterization rate map")?
            .clone();
        let physical = map.physical;
        self.rate_maps.insert(pass, map);
        Ok(physical)
    }

    /// Map a top-left-relative logical pixel position through this pass's
    /// rate map. The result is in physical fragments, before normalization.
    pub fn rasterization_screen_to_physical(
        &self,
        pass: u32,
        point: [f32; 2],
    ) -> Result<[f32; 2], String> {
        self.rate_coordinates(pass, point, ffi::RateSpace::Screen)
    }

    /// Map a physical fragment position back to logical screen pixels.
    /// Both coordinate systems include the outer edges of their extent.
    pub fn rasterization_physical_to_screen(
        &self,
        pass: u32,
        point: [f32; 2],
    ) -> Result<[f32; 2], String> {
        self.rate_coordinates(pass, point, ffi::RateSpace::Physical)
    }

    fn rate_coordinates(
        &self,
        pass: u32,
        point: [f32; 2],
        from: ffi::RateSpace,
    ) -> Result<[f32; 2], String> {
        if self.lost {
            return Err("recover the Metal device before querying rate maps".into());
        }
        let map = self
            .rate_maps
            .get(&pass)
            .ok_or("bind a Metal rate map to this pass first")?;
        let extent = match from {
            ffi::RateSpace::Screen => map.screen,
            ffi::RateSpace::Physical => map.physical,
        };
        if !(0.0..=extent.width as f32).contains(&point[0])
            || !(0.0..=extent.height as f32).contains(&point[1])
        {
            return Err("use finite coordinates inside the rate map's source extent".into());
        }
        ffi::native("map rasterization coordinates", || {
            ffi::rate_coordinates(&map.raw, point, from)
        })
    }

    pub fn clear_rasterization_rate_map(&mut self, pass: u32) {
        self.rate_maps.remove(&pass);
    }

    pub(super) fn restore_rate_maps(&mut self, previous: &Self) -> Result<(), String> {
        let mut restored = BTreeMap::new();
        for (&pass, map) in &previous.rate_maps {
            let source = *restored.entry(Rc::as_ptr(map)).or_insert(pass);
            if source == pass {
                self.set_rasterization_rate_map(pass, map.screen, &map.horizontal, &map.vertical)?;
            } else {
                self.share_rasterization_rate_map(source, pass)?;
            }
        }
        Ok(())
    }
}

#[test]
fn rasterization_rate_map_limits() {
    let screen = Size {
        width: 8,
        height: 2,
    };
    validate(screen, &[0.5, 1., 0.5], &[1.]).unwrap();
    for invalid in [&[][..], &[f32::NAN], &[0.], &[-0.1], &[1.01], &[1.; 3]] {
        assert!(validate(screen, &[1.], invalid).is_err());
    }
}

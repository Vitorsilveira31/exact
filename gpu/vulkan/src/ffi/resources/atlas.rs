use super::*;
use crate::sparse::Pages;
use exact_gpu_device::{AtlasFallback, Size, TextureDesc};

// Distinguish a supported dense fallback from a device failure.
type AtlasAllocation = std::result::Result<(Image, Size), AtlasFallback>;

impl Context {
    pub(crate) fn sparse_atlas_image(
        self: &Rc<Self>,
        desc: &TextureDesc,
        budget: usize,
        word: u32,
    ) -> std::result::Result<AtlasAllocation, Error> {
        if budget == 0 {
            return Ok(Err(AtlasFallback::Disabled));
        }
        let tile = match self.atlas_tile_size(desc.format, desc.usage) {
            Ok(tile) => tile,
            Err(reason) => return Ok(Err(reason)),
        };
        let count = u64::from(desc.size.width.div_ceil(tile.width))
            * u64::from(desc.size.height.div_ceil(tile.height));
        if budget as u64 >= count {
            return Ok(Err(AtlasFallback::BudgetCoversImage));
        }
        let info = vk::ImageCreateInfo::default()
            .flags(vk::ImageCreateFlags::SPARSE_BINDING | vk::ImageCreateFlags::SPARSE_RESIDENCY)
            .image_type(vk::ImageType::TYPE_2D)
            .format(crate::convert::format(desc.format))
            .extent(crate::resources::extent(desc.size))
            .mip_levels(1)
            .array_layers(1)
            .samples(vk::SampleCountFlags::TYPE_1)
            .tiling(vk::ImageTiling::OPTIMAL)
            .usage(crate::convert::texture_usage(
                desc,
                self.platform().is_some(),
            ));
        // SAFETY: Query the selected adapter with the exact sparse image flags and usage.
        let limits = unsafe {
            self.instance
                .raw
                .get_physical_device_image_format_properties(
                    self.physical,
                    info.format,
                    info.image_type,
                    info.tiling,
                    info.usage,
                    info.flags,
                )
        };
        let limits = match limits {
            Err(vk::Result::ERROR_FORMAT_NOT_SUPPORTED) => {
                return Ok(Err(AtlasFallback::UnsupportedFormat));
            }
            other => other?,
        };
        if info.extent.width > limits.max_extent.width
            || info.extent.height > limits.max_extent.height
            || !limits.sample_counts.contains(info.samples)
            || u64::from(desc.size.width) * u64::from(desc.size.height)
                > limits
                    .max_resource_size
                    .min(self.properties.limits.sparse_address_space_size)
                    / u64::from(desc.format.bytes_per_pixel())
        {
            return Ok(Err(AtlasFallback::UnsupportedLayout));
        }
        // SAFETY: The enabled sparse features and image limits cover this descriptor.
        // Maintenance4 reports the padded address range before creation. Older
        // drivers report only a bound for the format, which can exceed the whole
        // address space, so whole tiles decide whether the image fits.
        let (handle, mut needs, requirements, reservation) = unsafe {
            let reservation = if let Some(query) = self.extensions.sparse_image {
                let mut out = vk::MemoryRequirements2::default();
                query(
                    self.raw.handle(),
                    &vk::DeviceImageMemoryRequirements::default().create_info(&info),
                    &mut out,
                );
                self.sparse_space.reserve(out.memory_requirements.size)
            } else {
                let tile = u64::from(tile.width) * u64::from(tile.height);
                let least = count * tile * u64::from(desc.format.bytes_per_pixel());
                self.sparse_space
                    .reserve_between(least, limits.max_resource_size)
            };
            let Some(reservation) = reservation else {
                return Ok(Err(AtlasFallback::Allocation));
            };
            let handle = Owned::new(self.raw.create_image(&info, None)?, self);
            let needs = self.raw.get_image_memory_requirements(handle.raw);
            let requirements = self.raw.get_image_sparse_memory_requirements(handle.raw);
            (handle, needs, requirements, reservation)
        };
        let Some(reserved) = reservation.hold(handle, needs.size) else {
            return Ok(Err(AtlasFallback::Allocation));
        };
        let Some(pages) = Pages::new(
            desc.size,
            budget,
            needs.alignment,
            desc.format,
            word,
            &requirements,
        ) else {
            return Ok(Err(AtlasFallback::UnsupportedLayout));
        };
        needs.size = needs
            .alignment
            .checked_mul(budget as u64)
            .ok_or_else(|| "sparse atlas budget overflow".to_string())?;
        let memory = self.allocate(
            needs,
            MemoryLocation::GpuOnly,
            false,
            AllocationScheme::GpuAllocatorManaged,
        )?;
        let tile = pages.state.tile_size();
        let (handle, pages) = reserved.with_pages(pages)?;
        Ok(Ok((
            Image {
                handle,
                backing: Backing::Own(Rc::new(memory)),
                shareable: None,
                reused: false,
                pages: Some(pages),
            },
            tile,
        )))
    }

    pub(crate) fn bind_image_pages(
        &self,
        image: &Image,
        remove: &mut [vk::SparseImageMemoryBind],
        add: &mut [vk::SparseImageMemoryBind],
        prior: u64,
    ) -> Result<Option<vk::Semaphore>> {
        let sync = image.pages.as_ref().unwrap();
        let allocation = image.owned_memory().allocation.as_ref().unwrap();
        if !add.is_empty() {
            // SAFETY: The image retains this allocation until its last bind and use retire.
            let memory = unsafe { allocation.memory() };
            for bind in add.iter_mut() {
                bind.memory = memory;
                bind.memory_offset += allocation.offset();
            }
        }
        let binds = |slice| {
            vk::SparseImageMemoryBindInfo::default()
                .image(image.raw())
                .binds(slice)
        };
        let removals = [binds(remove)];
        let additions = [binds(add)];
        self.submit_sparse_binds(
            sync,
            prior,
            (!remove.is_empty()).then(|| vk::BindSparseInfo::default().image_binds(&removals)),
            (!add.is_empty()).then(|| vk::BindSparseInfo::default().image_binds(&additions)),
        )
    }

    /// The previous upload consumed the bound signal before its serial completed.
    /// Removal must complete before a new page can reuse the same physical slot.
    pub(super) fn submit_sparse_binds<T>(
        &self,
        sync: &Sparse<T>,
        prior: u64,
        unmap: Option<vk::BindSparseInfo<'_>>,
        map: Option<vk::BindSparseInfo<'_>>,
    ) -> Result<Option<vk::Semaphore>> {
        let mut batches = [unmap.unwrap_or_default(), map.unwrap_or_default()];
        let active = &mut batches[usize::from(unmap.is_none())..2 - usize::from(map.is_none())];
        let semaphore = [sync.unmapped.raw];
        if let [remove, add] = active {
            *remove = remove.signal_semaphores(&semaphore);
            *add = add.wait_semaphores(&semaphore);
        }
        let timeline = [self.semaphore];
        let prior_value = [prior];
        // A binary signal still needs an entry in the timeline value array.
        let mut values = vk::TimelineSemaphoreSubmitInfo::default()
            .wait_semaphore_values(&prior_value)
            .signal_semaphore_values(&[0]);
        let ready = [sync.bound.raw];
        if let Some(signal) = &sync.prior {
            self.signal_sparse_prior(signal)?;
            active[0] = active[0].wait_semaphores(std::slice::from_ref(&signal.raw));
        } else {
            active[0] = active[0].wait_semaphores(&timeline).push_next(&mut values);
        }
        let last = active.last_mut().unwrap();
        *last = last.signal_semaphores(&ready);
        // SAFETY: The caller owns the nonempty binding delta. All slots and
        // semaphores remain live through the upload that waits for bound.
        unsafe {
            self.raw
                .queue_bind_sparse(self.queue, active, vk::Fence::null())?;
        }
        self.sparse_bind_pending.set(true);
        Ok(Some(sync.bound.raw))
    }
}

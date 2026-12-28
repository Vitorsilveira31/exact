use super::*;
use crate::sparse::Pages;
use exact_gpu_device::TextureDesc;

impl Context {
    pub(crate) fn sparse_depth_image(
        self: &Rc<Self>,
        desc: &TextureDesc,
        budget: usize,
    ) -> std::result::Result<Option<Image>, Error> {
        if self.sparse_depth.is_none() || budget == 0 {
            return Ok(None);
        }
        let info = vk::ImageCreateInfo::default()
            .flags(vk::ImageCreateFlags::SPARSE_BINDING | vk::ImageCreateFlags::SPARSE_RESIDENCY)
            .image_type(vk::ImageType::TYPE_2D)
            .format(vk::Format::D32_SFLOAT)
            .extent(crate::resources::extent(desc.size))
            .mip_levels(1)
            .array_layers(1)
            .samples(vk::SampleCountFlags::TYPE_1)
            .tiling(vk::ImageTiling::OPTIMAL)
            .usage(crate::convert::texture_usage(desc, false));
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
            Err(vk::Result::ERROR_FORMAT_NOT_SUPPORTED) => return Ok(None),
            other => other?,
        };
        if info.extent.width > limits.max_extent.width
            || info.extent.height > limits.max_extent.height
            || !limits.sample_counts.contains(info.samples)
            || u64::from(desc.size.width) * u64::from(desc.size.height)
                > limits
                    .max_resource_size
                    .min(self.properties.limits.sparse_address_space_size)
                    / 4
        {
            return Ok(None);
        }
        // SAFETY: The enabled sparse features and image limits cover this descriptor.
        // Both queries use the new image before any memory is bound.
        let (handle, mut needs, requirements) = unsafe {
            let handle = Owned::new(self.raw.create_image(&info, None)?, self);
            let needs = self.raw.get_image_memory_requirements(handle.raw);
            let requirements = self.raw.get_image_sparse_memory_requirements(handle.raw);
            (handle, needs, requirements)
        };
        let Some(pages) = Pages::new(desc.size, budget, needs.alignment, &requirements) else {
            return Ok(None);
        };
        needs.size = needs
            .alignment
            .checked_mul(budget as u64)
            .ok_or_else(|| "sparse depth budget overflow".to_string())?;
        let memory = self.allocate(
            needs,
            MemoryLocation::GpuOnly,
            false,
            AllocationScheme::GpuAllocatorManaged,
        )?;
        Ok(Some(Image {
            handle,
            backing: Backing::Own(Rc::new(memory)),
            shareable: None,
            reused: false,
            pages: Some(Box::new(SparseDepth {
                pages: RefCell::new(pages),
                unmapped: self.binary()?,
                bound: self.binary()?,
                prior: (self.semaphore == vk::Semaphore::null())
                    .then(|| self.binary())
                    .transpose()?,
            })),
        }))
    }

    pub(crate) fn bind_depth_pages(
        &self,
        image: &Image,
        old: &Pages,
        next: &Pages,
        prior: u64,
    ) -> Result<Option<vk::Semaphore>> {
        let sync = image.pages.as_ref().unwrap();
        let allocation = image.owned_memory().allocation.as_ref().unwrap();
        let mut remove = old.binds_except(next);
        let mut add = next.binds_except(old);
        for bind in &mut remove {
            bind.memory_offset = 0;
        }
        // SAFETY: Slots belong to this image. Both paths order the previous
        // upload's wait on bound before reusing any slot or binary semaphore.
        unsafe {
            for bind in &mut add {
                bind.memory = allocation.memory();
                bind.memory_offset += allocation.offset();
            }
            let binds = |slice| {
                vk::SparseImageMemoryBindInfo::default()
                    .image(image.raw())
                    .binds(slice)
            };
            let removals = [binds(&remove)];
            let additions = [binds(&add)];
            let mut unmap = vk::BindSparseInfo::default().image_binds(&removals);
            let mut map = vk::BindSparseInfo::default().image_binds(&additions);
            let semaphore = [sync.unmapped.raw];
            if !remove.is_empty() && !add.is_empty() {
                unmap = unmap.signal_semaphores(&semaphore);
                map = map.wait_semaphores(&semaphore);
            }
            let timeline = [self.semaphore];
            let prior_value = [prior];
            // A binary signal still needs an entry in the timeline value array.
            let mut values = vk::TimelineSemaphoreSubmitInfo::default()
                .wait_semaphore_values(&prior_value)
                .signal_semaphore_values(&[0]);
            let ready = [sync.bound.raw];
            let mut batches = [unmap, map];
            let active =
                &mut batches[usize::from(remove.is_empty())..2 - usize::from(add.is_empty())];
            if let Some(signal) = &sync.prior {
                self.signal_sparse_prior(signal)?;
                active[0] = active[0].wait_semaphores(std::slice::from_ref(&signal.raw));
            } else {
                active[0] = active[0].wait_semaphores(&timeline).push_next(&mut values);
            }
            let last = active.last_mut().unwrap();
            *last = last.signal_semaphores(&ready);
            self.raw
                .queue_bind_sparse(self.queue, active, vk::Fence::null())?;
            self.sparse_bind_pending.set(true);
            Ok(Some(sync.bound.raw))
        }
    }
}

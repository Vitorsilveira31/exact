use super::*;
use crate::sparse_buffer::Pages;

pub(crate) struct Unbound {
    handle: Owned<vk::Buffer>,
    needs: vk::MemoryRequirements,
    size: u64,
}

impl Unbound {
    pub fn stride(&self) -> u64 {
        self.needs.alignment
    }

    pub fn allocate(
        mut self,
        budget: usize,
        word: u32,
    ) -> std::result::Result<Option<Buffer>, Error> {
        let Some(pages) = Pages::new(self.size, self.stride(), budget, word) else {
            return Ok(None);
        };
        let cx = &self.handle.cx;
        self.needs.size = self.stride() * budget as u64;
        let memory = cx.allocate(
            self.needs,
            MemoryLocation::GpuOnly,
            true,
            AllocationScheme::GpuAllocatorManaged,
        )?;
        let pages = Some(cx.sparse(pages)?);
        Ok(Some(Buffer {
            handle: self.handle,
            memory,
            size: self.size,
            pages,
        }))
    }
}

impl Context {
    pub(crate) fn sparse_storage(
        self: &Rc<Self>,
        size: u64,
        usage: vk::BufferUsageFlags,
    ) -> std::result::Result<Option<Unbound>, Error> {
        if !self.sparse_buffer || size > self.properties.limits.sparse_address_space_size {
            return Ok(None);
        }
        let flags = vk::BufferCreateFlags::SPARSE_BINDING | vk::BufferCreateFlags::SPARSE_RESIDENCY;
        let (handle, needs, dedicated) = self.unbound_buffer(size, usage, flags)?;
        if dedicated
            || !needs.alignment.is_multiple_of(4)
            || size.div_ceil(needs.alignment) > u64::from(u32::MAX)
        {
            return Ok(None);
        }
        Ok(Some(Unbound {
            handle,
            needs,
            size,
        }))
    }

    pub(crate) fn bind_buffer_pages(
        &self,
        buffer: &Buffer,
        old: &Pages,
        next: &Pages,
        prior: u64,
    ) -> Result<Option<vk::Semaphore>> {
        let sync = buffer.pages.as_ref().unwrap();
        let allocation = buffer.memory.allocation.as_ref().unwrap();
        let mut remove = old.binds_except(next);
        for bind in &mut remove {
            bind.memory_offset = 0;
        }
        let mut add = next.binds_except(old);
        // SAFETY: The buffer owns the allocation until its last use retires.
        let memory = unsafe { allocation.memory() };
        for bind in &mut add {
            bind.memory = memory;
            bind.memory_offset += allocation.offset();
        }
        let binds = |slice| {
            vk::SparseBufferMemoryBindInfo::default()
                .buffer(buffer.raw())
                .binds(slice)
        };
        let removals = [binds(&remove)];
        let additions = [binds(&add)];
        self.submit_sparse_binds(
            sync,
            prior,
            (!remove.is_empty()).then(|| vk::BindSparseInfo::default().buffer_binds(&removals)),
            (!add.is_empty()).then(|| vk::BindSparseInfo::default().buffer_binds(&additions)),
        )
    }
}

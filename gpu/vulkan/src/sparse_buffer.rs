//! Page-backed storage buffers retain the normal handle and descriptor paths.
use super::*;
#[path = "buffer_pages.rs"]
mod buffer_pages;
pub use buffer_pages::BufferPageUpdate;
pub(crate) use buffer_pages::Pages;

impl<M: Mode> GraphicsQueue<M> {
    /// Query the hardware page size in bytes without allocating backing memory.
    /// A temporary buffer with the requested usage is created and released.
    pub fn sparse_buffer_page_size(&mut self, desc: &BufferDesc) -> Result<Option<u64>, String> {
        self.heed();
        self.surface_live()?;
        if !desc.usage.contains(BufferUsage::STORAGE)
            || desc.usage.0 & !127 != 0
            || desc.size == 0
            || desc.size > self.storage_limits().max_buffer_size
        {
            return Err(
                "invalid sparse buffer; fix: provide a supported nonempty storage buffer".into(),
            );
        }
        self.cx
            .sparse_storage(desc.size.next_multiple_of(4), convert::buffer_usage(desc))
            .map(|buffer| buffer.map(|b| b.stride()))
            .map_err(|e| self.stopped(0, e).reason)
    }

    /// Allocate a storage buffer with a budget in hardware pages. Returns the
    /// page size in bytes, or None for dense zeroed storage when sparse binding
    /// is unavailable or the budget is zero or covers the whole buffer.
    /// Sparse buffers start empty. Unmapped reads return zero and writes vanish.
    pub fn create_sparse_buffer(
        &mut self,
        handle: Handle<Buffer>,
        desc: BufferDesc,
        budget: usize,
    ) -> Result<Option<u64>, String> {
        self.create_sparse_buffer_with_init(handle, desc, budget, AtlasInit::Zero)
    }

    /// Fill newly mapped pages with a repeated word. Retained pages keep
    /// their contents and holes still read as zero. A dense fallback receives
    /// the same word across the whole allocation, including its final padding.
    pub fn create_sparse_buffer_with_init(
        &mut self,
        handle: Handle<Buffer>,
        desc: BufferDesc,
        budget: usize,
        init: AtlasInit,
    ) -> Result<Option<u64>, String> {
        self.heed();
        let word = init.word();
        let frame = Frame {
            commands: vec![Command::CreateBuffer(handle, desc.clone())],
            bytes: vec![],
        };
        let changes = self.check(&frame).map_err(|e| e.reason)?;
        if !desc.usage.contains(BufferUsage::STORAGE) {
            return Err(
                "sparse buffers require STORAGE usage; fix: include BufferUsage::STORAGE".into(),
            );
        }
        let size = desc.size.next_multiple_of(4);
        let usage = convert::buffer_usage(&desc);
        let sparse = if budget == 0 {
            None
        } else {
            self.cx
                .sparse_storage(size, usage)
                .and_then(|b| b.map_or(Ok(None), |b| b.allocate(budget, word)))
                .map_err(|e| self.stopped(0, e).reason)?
        };
        let key = (Kind::Buffer as u32, handle.index);
        let stride = if let Some(buffer) = sparse {
            let stride = buffer.pages.as_ref().unwrap().pages.borrow().stride;
            // No transfer touches an empty allocation. A later bind clears
            // each page before the queue can observe it.
            self.objects.insert(key, Object::Buffer(Rc::new(buffer)));
            Some(stride)
        } else {
            let buffer = self
                .cx
                .buffer(size, usage, ffi::MemoryLocation::GpuOnly)
                .map_err(|e| self.stopped(0, e).reason)?;
            let mut staged = Objects::default();
            staged.insert(key, Object::Buffer(Rc::new(buffer)));
            self.atlas_work(&frame, staged, encode::Work::InitializeAtlas(word))?;
            self.wait_atlas()?;
            None
        };
        self.table.commit(changes);
        Ok(stride)
    }

    /// Wait until all earlier updates and this change have completed.
    pub fn update_buffer_pages(
        &mut self,
        handle: Handle<Buffer>,
        update: BufferPageUpdate<'_>,
    ) -> Result<(), String> {
        self.enqueue_buffer_pages(handle, update)?;
        self.wait_atlas()
    }

    /// Reserve pages and clear newly mapped bytes before later queue work.
    /// The queue may wait for a free submission slot. Retained pages keep data.
    pub fn enqueue_buffer_pages(
        &mut self,
        handle: Handle<Buffer>,
        update: BufferPageUpdate<'_>,
    ) -> Result<AtlasEnqueue, String> {
        self.settle();
        self.surface_live()?;
        if handle.generation != self.generation() {
            return Err("stale buffer generation; fix: recreate after recovery".into());
        }
        let Some(Object::Buffer(b)) = self.objects.get(&(Kind::Buffer as u32, handle.index)) else {
            return Err("unknown buffer; fix: create a sparse storage buffer first".into());
        };
        let buffer = b.clone();
        let mut old = buffer
            .pages
            .as_ref()
            .ok_or("dense buffer; fix: skip residency updates for dense storage")?
            .pages
            .borrow_mut();
        let Some((next, clear)) = old.plan(update)? else {
            return Ok(AtlasEnqueue::Unchanged);
        };
        let serial = self.reserve_submission()?;
        // Evictions require a completion serial even without a clear. The
        // allocation and binary semaphores must outlive the sparse bind.
        let result = self
            .cx
            .bind_buffer_pages(&buffer, &old, &next, self.serial)
            .map_err(|e| self.stopped(0, e.into()).reason)
            .and_then(|wait| {
                self.atlas_work(
                    &Frame {
                        commands: vec![],
                        bytes: vec![],
                    },
                    Objects::default(),
                    encode::Work::BufferPages {
                        serial,
                        wait,
                        index: handle.index,
                        word: next.word,
                        clear,
                    },
                )
            });
        if let Err(reason) = result {
            self.lose(reason.clone());
            return Err(reason);
        }
        self.cx.sparse_bind_pending.set(false);
        *old = next;
        Ok(AtlasEnqueue::Queued)
    }
}

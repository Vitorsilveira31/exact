use super::*;
use resources::{Texture as ImageTexture, TextureImage};

impl<M: Mode> GraphicsQueue<M> {
    /// Create a sampled Depth32Float attachment. None selects zeroed dense storage.
    pub fn create_depth_atlas(
        &mut self,
        handle: Handle<Texture>,
        size: Size,
        budget: usize,
    ) -> Result<Option<Size>, String> {
        self.heed();
        #[cfg(target_os = "android")]
        if self.layer_memory.contains_key(&handle.index) {
            return Err("layer memory cannot back a depth atlas".into());
        }
        let desc = depth_atlas_texture(size);
        let frame = Frame {
            commands: vec![Command::CreateTexture(handle, desc.clone())],
            bytes: vec![],
        };
        let changes = self.check(&frame).map_err(|e| e.reason)?;
        let sparse = self
            .cx
            .sparse_depth_image(&desc, budget)
            .map_err(|e| self.stopped(0, e).reason)?;
        let texture = match sparse {
            Some(image) => ImageTexture {
                raw: TextureImage::Allocated(image),
                desc,
                levels: 1,
            },
            None => ImageTexture::new(&self.cx, &desc, 1, false, None)
                .map_err(|e| self.stopped(0, e).reason)?,
        };
        let tile = texture
            .raw
            .allocated()
            .pages
            .as_ref()
            .map(|p| p.pages.borrow().state.tile_size());
        let mut staged = Objects::default();
        staged.insert(
            (Kind::Texture as u32, handle.index),
            Object::Texture(Rc::new(texture)),
        );
        self.atlas_work(&frame, staged, encode::Work::Commands)?;
        self.wait_atlas()?;
        self.table.commit(changes);
        Ok(tile)
    }

    /// Replace the working set synchronously. Surviving tiles keep their depth.
    pub fn set_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        tiles: &[AtlasTile],
    ) -> Result<(), String> {
        self.update_atlas_tiles(handle, AtlasUpdate::Replace(tiles))
    }

    /// Update residency synchronously. New tiles start at zero.
    pub fn update_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        update: AtlasUpdate<'_>,
    ) -> Result<(), String> {
        self.enqueue_atlas_tiles(handle, update)?;
        // Even an unchanged working set may still be queued by an earlier call.
        self.wait_atlas()
    }

    /// Queue residency changes and zero new tiles before subsequent graphics work.
    /// Poll until [Self::has_pending_work] clears to observe completion. A full
    /// queue waits for a free slot. This backend never returns `AtlasEnqueue::Busy`.
    /// Devices without timelines order binding with binary semaphores.
    pub fn enqueue_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        update: AtlasUpdate<'_>,
    ) -> Result<AtlasEnqueue, String> {
        self.settle();
        self.surface_live()?;
        if handle.generation != self.generation() {
            return Err("atlas generation is no longer live".into());
        }
        let Some(Object::Texture(t)) = self.objects.get(&(Kind::Texture as u32, handle.index))
        else {
            return Err("unknown atlas texture".into());
        };
        let texture = t.clone();
        let TextureImage::Allocated(image) = &texture.raw else {
            return Err("texture is not a sparse atlas".into());
        };
        let sparse = image
            .pages
            .as_ref()
            .ok_or("texture is not a sparse atlas")?;
        let mut old = sparse.pages.borrow_mut();
        let Some(state) = old.state.plan(update)? else {
            return Ok(AtlasEnqueue::Unchanged);
        };

        let next = old.replace(state);
        let clear = next.clear_except(&old, handle.index)?;
        let empty = Frame {
            commands: vec![],
            bytes: vec![],
        };
        let serial = self.reserve_submission()?;
        let result = self
            .cx
            .bind_depth_pages(image, &old, &next, self.serial)
            .map_err(|e| self.stopped(0, e.into()).reason)
            // Eviction-only updates need a serial too. Destroying the atlas
            // must retire its image, memory and semaphores behind the bind.
            .and_then(|wait| {
                self.atlas_work(
                    &empty,
                    Objects::default(),
                    encode::Work::Atlas {
                        serial,
                        wait,
                        clear,
                    },
                )
            });
        if let Err(reason) = result {
            // The driver may have applied only part of the binding delta.
            self.lose(reason.clone());
            return Err(reason);
        }
        self.cx.sparse_bind_pending.set(false);
        *old = next;
        Ok(AtlasEnqueue::Queued)
    }

    fn atlas_work(
        &mut self,
        frame: &Frame,
        staged: Objects,
        work: encode::Work,
    ) -> Result<(), String> {
        if let Err((refusal, submitted)) = self.submit_work(
            SubmissionId(0),
            frame,
            work,
            #[cfg(feature = "borrowed-presentation")]
            None,
            &staged,
            &mut legacy::Cache::default(),
        ) {
            if submitted {
                self.retired
                    .extend(staged.into_values().map(|o| (self.serial, o)));
            }
            return Err(refusal.reason);
        }
        self.objects.extend(staged);
        Ok(())
    }

    fn wait_atlas(&mut self) -> Result<(), String> {
        if !self.flight.is_empty()
            && let Err(e) = self.cx.wait(self.serial)
        {
            let reason = self.stopped(0, e.into()).reason;
            self.lose(reason.clone());
            return Err(reason);
        }
        self.settle();
        self.surface_live()
    }
}

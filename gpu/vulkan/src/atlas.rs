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
        self.create_texture_atlas(handle, AtlasDesc::depth(size), budget)
            .map(AtlasBacking::tile_size)
    }

    /// Create a sampled RGBA8 atlas. A zero page budget requests dense storage.
    pub fn create_atlas(
        &mut self,
        handle: Handle<Texture>,
        size: Size,
        budget: usize,
    ) -> Result<Option<Size>, String> {
        self.create_texture_atlas(handle, AtlasDesc::color(size), budget)
            .map(AtlasBacking::tile_size)
    }

    /// Create a single-level atlas. New sparse pages and the entire dense
    /// fallback receive the requested initial texel before their first use.
    pub fn create_texture_atlas(
        &mut self,
        handle: Handle<Texture>,
        atlas: AtlasDesc,
        budget: usize,
    ) -> Result<AtlasBacking, String> {
        self.create_texture_atlas_with_policy(handle, atlas, budget, SparsePolicy::AllowDense)
    }

    /// Require sparse backing to refuse a dense fallback before allocation.
    pub fn create_texture_atlas_with_policy(
        &mut self,
        handle: Handle<Texture>,
        atlas: AtlasDesc,
        budget: usize,
        policy: SparsePolicy,
    ) -> Result<AtlasBacking, String> {
        self.settle();
        atlas.validate()?;
        #[cfg(target_os = "android")]
        if self.layer_memory.contains_key(&handle.index) {
            return Err("layer memory cannot back an atlas".into());
        }
        let desc = atlas.texture;
        let word = atlas.init.word();
        let frame = Frame {
            commands: vec![Command::CreateTexture(handle, desc.clone())],
            bytes: vec![],
        };
        let changes = self.check(&frame).map_err(|e| e.reason)?;
        let candidate = self
            .cx
            .sparse_atlas_image(&desc, budget, word)
            .map_err(|e| self.stopped(0, e).reason)?;
        let (texture, backing, work) = match candidate {
            Ok((image, tile)) => (
                ImageTexture {
                    raw: TextureImage::Allocated(image),
                    desc,
                    levels: 1,
                },
                AtlasBacking::Sparse(tile),
                encode::Work::Commands,
            ),
            Err(reason) => {
                policy.check_dense()?;
                let texture = ImageTexture::new(&self.cx, &desc, 1, false, None)
                    .map_err(|e| self.stopped(0, e).reason)?;
                let work = if word == 0 {
                    encode::Work::Commands
                } else {
                    encode::Work::InitializeAtlas(word)
                };
                (texture, AtlasBacking::Dense(reason), work)
            }
        };
        let mut staged = Objects::default();
        staged.insert(
            (Kind::Texture as u32, handle.index),
            Object::Texture(Rc::new(texture)),
        );
        self.atlas_work(&frame, staged, work)?;
        self.wait_atlas()?;
        self.table.commit(changes);
        Ok(backing)
    }

    /// Replace the working set synchronously. Surviving tiles keep their contents.
    pub fn set_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        tiles: &[AtlasTile],
    ) -> Result<(), String> {
        self.update_atlas_tiles(handle, AtlasUpdate::Replace(tiles))
    }

    /// Update residency synchronously. New tiles receive the atlas's initial texel.
    pub fn update_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        update: AtlasUpdate<'_>,
    ) -> Result<(), String> {
        self.enqueue_atlas_tiles(handle, update)?;
        // Even an unchanged working set may still be queued by an earlier call.
        self.wait_atlas()
    }

    /// Queue residency changes and initialize new tiles before subsequent graphics work.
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
        let Some(mut plan) = old.plan(update, handle.index)? else {
            return Ok(AtlasEnqueue::Unchanged);
        };

        let clear = std::mem::take(&mut plan.clear);
        let empty = Frame {
            commands: vec![],
            bytes: vec![],
        };
        let serial = self.reserve_submission()?;
        let result = self
            .cx
            .bind_image_pages(image, &mut plan.remove, &mut plan.add, self.serial)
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
        plan.commit();
        self.replay_state.invalidate();
        Ok(AtlasEnqueue::Queued)
    }

    pub(super) fn atlas_work(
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

    pub(super) fn wait_atlas(&mut self) -> Result<(), String> {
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

use super::*;

impl MetalDevice {
    /// Create a sampled RGBA8 atlas for normal views, uploads and destruction.
    /// Returns the sparse tile dimensions, or None for a zeroed dense texture.
    /// A zero budget explicitly selects dense storage.
    pub fn create_atlas(
        &mut self,
        handle: Handle<Texture>,
        size: Size,
        budget: usize,
    ) -> Result<Option<Size>, String> {
        self.create_atlas_texture(handle, atlas_texture(size), budget)
    }

    /// Sparse Depth32Float tile dimensions in texels, without allocating an atlas.
    /// Allocation can still fall back to dense storage for a particular size or budget.
    pub fn depth_atlas_tile_size(&self) -> Option<Size> {
        if self.lost {
            return None;
        }
        ffi::native("query depth atlas tile size", || {
            ffi::atlas_tile_size(&self.raw, Format::Depth32Float, self.zeros.length())
        })
        .ok()
        .flatten()
    }

    /// Like create_atlas, for a sampled Depth32Float render attachment.
    pub fn create_depth_atlas(
        &mut self,
        handle: Handle<Texture>,
        size: Size,
        budget: usize,
    ) -> Result<Option<Size>, String> {
        self.create_atlas_texture(handle, depth_atlas_texture(size), budget)
    }

    fn create_atlas_texture(
        &mut self,
        handle: Handle<Texture>,
        desc: TextureDesc,
        budget: usize,
    ) -> Result<Option<Size>, String> {
        if self.layer_memory.contains_key(&handle.index) {
            return Err("layer memory cannot back an atlas".into());
        }
        let frame = Frame {
            commands: vec![Command::CreateTexture(handle, desc.clone())],
            bytes: vec![],
        };
        let (changes, ..) = self.check(&frame).map_err(|r| r.reason)?;
        let sparse = if budget == 0 {
            None
        } else {
            ffi::native("create sparse atlas", || {
                ffi::sparse_atlas(&self.raw, &desc, budget, self.zeros.length())
            })
            .ok()
            .flatten()
        };
        if sparse.is_none() && self.flight.len() >= IN_FLIGHT_LIMIT {
            self.wait_atlas(self.flight[0].serial)?;
        }
        let (texture, clear) = ffi::native("create atlas", || -> Result<_, String> {
            if let Some((raw, state)) = sparse {
                return Ok((
                    TextureData {
                        layer_backed: false,
                        raw,
                        desc,
                        levels: 1,
                        sparse: Some(Box::new(state)),
                    },
                    None,
                ));
            }
            let raw = ffi::texture(&self.raw, &desc, 1).ok_or("dense atlas allocation failed")?;
            let t = TextureData {
                layer_backed: false,
                raw,
                desc,
                levels: 1,
                sparse: None,
            };
            let cmd = self
                .queue
                .commandBuffer()
                .ok_or("atlas command buffer unavailable")?;
            let blit = cmd.blitCommandEncoder().ok_or("atlas clear unavailable")?;
            transfer::clear_texture_mip(&blit, &self.zeros, &t, 0);
            blit.endEncoding();
            Ok((t, Some(cmd)))
        })??;
        if let Some(cmd) = clear {
            self.submit_atlas(cmd)?;
            self.wait_atlas(self.serial)?;
        }
        let tile = texture.sparse.as_ref().map(|r| r.residency.tile_size());
        self.resources.insert(
            (Kind::Texture as u32, handle.index),
            Object::Texture(texture),
        );
        self.table.commit(changes);
        self.count.allocations(1);
        Ok(tile)
    }

    /// Replace the entire sparse working set. This maintenance operation waits
    /// for the queue. A successful return makes newly mapped tiles zero-filled.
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
        if self.enqueue_atlas_tiles(handle, update)? == AtlasEnqueue::Busy {
            self.wait_atlas(self.flight[0].serial)?;
            if self.enqueue_atlas_tiles(handle, update)? == AtlasEnqueue::Busy {
                return Err("atlas queue full; poll and retry".into());
            }
        }
        // Even an unchanged working set can still be waiting for an earlier enqueue.
        let Some(flight) = self.flight.iter().rev().find(|f| f.atlas) else {
            return Ok(());
        };
        self.wait_atlas(flight.serial)
    }

    fn wait_atlas(&mut self, serial: u64) -> Result<(), String> {
        let limit = std::time::Instant::now() + std::time::Duration::from_secs(10);
        loop {
            match ffi::native("wait for atlas", || {
                self.event.waitUntilSignaledValue_timeoutMS(serial, 20)
            }) {
                Ok(true) => break,
                Ok(false) => {}
                Err(reason) => {
                    self.lose_device();
                    return Err(reason);
                }
            }
            // A failed command buffer never signals its serial. Reaping reports it.
            self.reap_atlas()?;
            if std::time::Instant::now() >= limit {
                let oldest = self
                    .flight
                    .front()
                    .map_or(SubmissionId(0), |f| f.submission);
                self.fault(
                    oldest,
                    "Metal completion timed out; fix: recover the device".into(),
                );
                self.lose_device();
                return Err("Metal atlas update timed out".into());
            }
        }
        // The event can precede the final timestamps, and a measured command
        // buffer keeps its slot until it has them.
        if self.measure_elapsed || self.completion.is_some() {
            ffi::native("wait for atlas timestamps", || {
                for f in self.flight.iter().take_while(|f| f.serial <= serial) {
                    f.wait_for_timestamps();
                }
            })?;
        }
        self.reap_atlas()
    }

    fn reap_atlas(&mut self) -> Result<(), String> {
        ffi::native("poll atlas", || self.reap(&mut None))??;
        if self.lost {
            return Err("device lost during atlas update".into());
        }
        Ok(())
    }

    /// Schedule mapping and zeroing before subsequent work on this device.
    /// Poll as for normal submissions. On AtlasEnqueue::Busy, retry after
    /// progress. A failed command buffer invalidates the device generation.
    pub fn enqueue_atlas_tiles(
        &mut self,
        handle: Handle<Texture>,
        update: AtlasUpdate<'_>,
    ) -> Result<AtlasEnqueue, String> {
        self.reap_atlas()?;
        if self.lost || handle.generation != self.generation() {
            return Err("atlas generation is no longer live".into());
        }
        let Some(Object::Texture(t)) = self
            .resources
            .get_mut(&(Kind::Texture as u32, handle.index))
        else {
            return Err("unknown atlas texture".into());
        };
        let atlas = t.sparse.as_mut().ok_or("texture is not a sparse atlas")?;
        let current = &mut atlas.residency;
        let Some(next) = current.plan(update)? else {
            return Ok(AtlasEnqueue::Unchanged);
        };
        if self.flight.len() >= IN_FLIGHT_LIMIT {
            return Ok(AtlasEnqueue::Busy);
        }
        if self.serial == u64::MAX {
            return Err("completion serial exhausted".into());
        }
        let cmd = ffi::native("update atlas", || -> Result<_, String> {
            let cmd = self
                .queue
                .commandBuffer()
                .ok_or("atlas command buffer unavailable")?;
            if self.serial != 0 {
                cmd.encodeWaitForEvent_value(ProtocolObject::from_ref(&*self.event), self.serial);
            }
            let remove = current.resident().difference(next.resident()).copied();
            let add = next.resident().difference(current.resident()).copied();
            // Resource-state encoders do not track texture hazards. Reuse
            // evicted pages only after unmapping, and clear only after mapping.
            let mut has_mapping_change = false;
            for (mode, delta) in [
                (MTLSparseTextureMappingMode::Unmap, remove),
                (MTLSparseTextureMappingMode::Map, add.clone()),
            ] {
                if delta.clone().next().is_none() {
                    continue;
                }
                let encoder = cmd
                    .resourceStateCommandEncoder()
                    .ok_or("atlas mapping unavailable")?;
                if has_mapping_change {
                    encoder.waitForFence(&atlas.fence);
                }
                ffi::map_tiles(&encoder, &t.raw, mode, delta);
                encoder.updateFence(&atlas.fence);
                encoder.endEncoding();
                has_mapping_change = true;
            }
            if add.clone().next().is_some() {
                let blit = cmd.blitCommandEncoder().ok_or("atlas clear unavailable")?;
                blit.waitForFence(&atlas.fence);
                for tile in add {
                    let rect = next.region(tile).unwrap();
                    let pitch = (rect.width as usize * 4).next_multiple_of(256);
                    ffi::TextureCopy {
                        buffer: &self.zeros,
                        offset: 0,
                        pitch,
                        texture: &t.raw,
                        rect,
                        layer: 0,
                        level: 0,
                    }
                    .encode(&blit, false);
                }
                blit.endEncoding();
            }
            Ok(cmd)
        })??;
        // A failed submit invalidates the whole generation, including this snapshot.
        *current = next;
        self.submit_atlas(cmd)?;
        Ok(AtlasEnqueue::Queued)
    }

    fn submit_atlas(&mut self, cmd: Obj<dyn MTLCommandBuffer>) -> Result<(), String> {
        let serial = self
            .serial
            .checked_add(1)
            .ok_or("completion serial exhausted")?;
        if let Err(reason) = ffi::native("submit atlas", || {
            cmd.encodeSignalEvent_value(ProtocolObject::from_ref(&*self.event), serial);
            cmd.commit();
        }) {
            self.lose_device();
            return Err(reason);
        }
        self.serial = serial;
        self.count.command_buffers_created(1);
        self.count.command_buffers_committed(1);
        self.count.events_signaled(1);
        self.flight.push_back(InFlight {
            atlas: true,
            serial,
            submission: SubmissionId(0),
            cmd,
            transfers: self.transfers_pool.pop().unwrap_or_default(),
        });
        Ok(())
    }
}

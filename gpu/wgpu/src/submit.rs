use super::*;
pub(crate) struct Staged {
    submission: SubmissionId,
    frame: Frame,
    changes: ResourceChanges,
    scopes: Vec<(u32, ErrorFuture)>,
    refusal: Option<Refusal>,
}
fn resolve(
    scopes: &mut Vec<(u32, ErrorFuture)>,
    refusal: &mut Option<Refusal>,
    explain: impl Fn(u32, &wgpu::Error) -> Option<String>,
) -> bool {
    let mut cx = Context::from_waker(Waker::noop());
    scopes.retain_mut(|(index, future)| match future.as_mut().poll(&mut cx) {
        Poll::Pending => true,
        Poll::Ready(error) => {
            if let Some(e) = error
                && refusal.as_ref().is_none_or(|r| *index < r.command_index)
            {
                *refusal = Some(Refusal {
                    command_index: *index,
                    reason: explain(*index, &e).unwrap_or_else(|| {
                        format!("wgpu validation: {e}; fix: repair this command's descriptor")
                    }),
                });
            }
            false
        }
    });
    scopes.is_empty()
}
fn buffer_kind(usage: BufferUsage) -> &'static str {
    [
        (BufferUsage::VERTEX, "vertex buffer"),
        (BufferUsage::INDEX, "index buffer"),
        (BufferUsage::STORAGE, "storage buffer"),
        (BufferUsage::UNIFORM, "uniform buffer"),
        (BufferUsage::INDIRECT, "indirect buffer"),
    ]
    .into_iter()
    .find_map(|(flag, kind)| usage.contains(flag).then_some(kind))
    .unwrap_or("buffer")
}
fn outside_core(format: Format) -> String {
    format!(
        "{format:?} storage textures are outside core WebGPU; fix: use Rgba16Float, Rgba8Unorm, R32Float or R32Uint"
    )
}
impl WgpuDevice {
    #[cfg(not(target_arch = "wasm32"))]
    fn has_window(&self, surface: &SurfaceId) -> bool {
        #[cfg(test)]
        if self.test_windows.contains(surface) {
            return true;
        }
        self.windows.contains_key(surface)
    }
    pub(crate) fn check_limits(&self, frame: &Frame, limits: &wgpu::Limits) -> Result<(), Refusal> {
        let max_bytes = limits.max_buffer_size;
        let mut textures = BTreeMap::new();
        for (index, c) in frame.commands.iter().enumerate() {
            // Both layout commands have the same format and heap restrictions.
            let layout = match c {
                Command::CreateBindGroupLayout(_, entries) => Some(entries),
                #[cfg(not(target_arch = "wasm32"))]
                Command::CreateDynamicBindGroupLayout(_, entries, _) => Some(entries),
                _ => None,
            };
            if let Some(entries) = layout {
                for entry in entries {
                    let kind = entry.kind;
                    #[cfg(not(target_arch = "wasm32"))]
                    if matches!(
                        kind,
                        BindingKind::StorageTextureAtomicR64Uint
                            | BindingKind::StorageTextureAtomicR32Uint
                    ) {
                        return Err(Refusal {
                            command_index: index as u32,
                            reason: "image atomics require native Vulkan; fix: keep the values in a storage buffer".into(),
                        });
                    }
                    if kind.texture_heap_width().is_some() {
                        return Err(Refusal {
                            command_index: index as u32,
                            reason: "texture heaps require native Metal or Vulkan; fix: bind each texture array on its own".into(),
                        });
                    }
                    if let Some(format) = kind
                        .storage_format()
                        .filter(|&f| !self.supports_storage_write(f))
                    {
                        return Err(Refusal {
                            command_index: index as u32,
                            reason: outside_core(format),
                        });
                    }
                }
            }
            let refused = match c {
                #[cfg(not(target_arch = "wasm32"))]
                Command::CreateTexture(_, d) | Command::CreateMipTexture(_, d, _) if d.format.is_atomic_image() => Some("R64Uint requires native Vulkan; fix: keep the keys in a storage buffer".into()),
                Command::CreateTexture(_,d) | Command::CreateMipTexture(_,d,_)
                    if d.usage.contains(TextureUsage::STORAGE_BINDING) && !self.supports_storage_write(d.format) =>
                    Some(outside_core(d.format)),
                // Native storage grants enable adapter-specific format features globally.
                // Keep color attachments within the browser contract.
                Command::CreateRenderPipeline(_, d) if d.targets.iter().any(|t|
                    t.blend.is_some() && matches!(t.format, Format::R32Float | Format::R32Uint)) =>
                    Some("unsupported color blending; fix: disable blending or choose a blendable format".into()),
                Command::CreateRenderPipeline(_, d) if d.samples == SampleCount::Four
                    && d.targets.iter().any(|t| t.format == Format::R32Uint) =>
                    Some("R32Uint multisampling; fix: use a single sample".into()),
                Command::CreateTexture(_, d) | Command::CreateMipTexture(_, d, _)
                    if d.format == Format::R32Uint && d.samples == SampleCount::Four =>
                    Some("R32Uint multisampling; fix: use a single sample".into()),
                Command::CreateBuffer(_, d) => (d.size > max_bytes).then(|| {
                    format!(
                        "{} of {} bytes exceeds the device's limit of {max_bytes} bytes; fix: put at most {max_bytes} bytes in one buffer, counting everything that shares it",
                        buffer_kind(d.usage),
                        d.size
                    )
                }),
                Command::ReadBuffer { size, .. } => (*size > max_bytes).then(|| {
                    format!(
                        "buffer readback of {size} bytes exceeds the device's limit of {max_bytes} bytes; fix: read at most {max_bytes} bytes at a time"
                    )
                }),
                Command::CreateTexture(h, d) | Command::CreateMipTexture(h, d, _) => {
                    textures.insert(h.index, d);
                    let limit = limits.max_texture_array_layers;
                    if d.array_layers() > limit {
                        return Err(Refusal {
                            command_index: index as u32,
                            reason: format!(
                                "texture array layers exceed the device's {limit}; fix: ask for at most {limit} layers"
                            ),
                        });
                    }
                    #[cfg(test)]
                    if self.limit_create_by_readback
                        && (u64::from(d.size.width) * u64::from(d.format.bytes_per_pixel()))
                            .div_ceil(256)
                            * 256
                            * u64::from(d.size.height)
                            > limits.max_buffer_size
                    {
                        return Err(Refusal {
                            command_index: index as u32,
                            reason: "seeded readback limit on creation; fix: check readback only"
                                .into(),
                        });
                    }
                    let Size { width, height } = d.size;
                    let side = if d.shape()==TextureShape::Volume {limits.max_texture_dimension_3d} else {limits.max_texture_dimension_2d};
                    (width.max(height).max(d.depth(0)) > side).then(|| {
                        format!(
                            "texture of {width}x{height} pixels exceeds the device's limit of {side} pixels per side; fix: make each side at most {side} pixels"
                        )
                    })
                }
                Command::ReadTexture { texture, .. } => {
                    let d = textures
                        .get(&texture.index)
                        .copied()
                        .or_else(|| self.resources.textures.get(&texture.index).map(|(_, d)| d))
                        .expect("validated texture");
                    let Size { width, height } = d.size;
                    let pitch = (u64::from(width) * u64::from(d.format.bytes_per_pixel()))
                        .next_multiple_of(256);
                    match pitch.checked_mul(u64::from(height)) {
                        Some(bytes) if bytes <= max_bytes => None,
                        Some(bytes) => Some(format!(
                            "readback of a {width}x{height} texture needs {bytes} bytes ({pitch} per row with 256-byte alignment), above the device's limit of {max_bytes} bytes; fix: read a smaller texture"
                        )),
                        None => Some(format!(
                            "readback of a {width}x{height} texture at {pitch} bytes per row exceeds the device's limit of {max_bytes} bytes; fix: read a smaller texture"
                        )),
                    }
                }
                #[cfg(target_arch = "wasm32")]
                Command::Present {
                    target:
                        PresentTarget::Surface {
                            surface,
                            texture: h,
                        },
                } => {
                    let d = textures
                        .get(&h.index)
                        .copied()
                        .or_else(|| self.resources.textures.get(&h.index).map(|(_, d)| d))
                        .expect("validated texture");
                    let copies = self
                        .surfaces
                        .get(surface)
                        .is_some_and(|(_, size)| *size == d.size)
                        && d.format == Format::Rgba8Unorm
                        && d.usage.contains(TextureUsage::COPY_SRC);
                    (!copies).then(|| {
                        "cannot copy texture to canvas; fix: present a canvas-sized RGBA8 texture with COPY_SRC"
                            .into()
                    })
                }
                #[cfg(not(target_arch = "wasm32"))]
                Command::Present {
                    target:
                        PresentTarget::Surface {
                            surface,
                            texture: h,
                        },
                } => {
                    if self.has_window(surface) {
                        let d = textures
                            .get(&h.index)
                            .copied()
                            .or_else(|| self.resources.textures.get(&h.index).map(|(_, d)| d))
                            .expect("validated texture");
                        if !d.usage.contains(TextureUsage::TEXTURE_BINDING) {
                            return Err(Refusal {
                                command_index: index as u32,
                                reason: "window present texture lacks TEXTURE_BINDING; fix: declare TEXTURE_BINDING on textures presented to a window".into(),
                            });
                        }
                    }
                    None
                }
                _ => None,
            };
            if let Some(reason) = refused {
                return Err(Refusal {
                    command_index: index as u32,
                    reason,
                });
            }
        }
        Ok(())
    }
    /// Submits a native frame. Only a failed WGSL compilation asks for its
    /// source label and the number of generated lines before the authored text.
    #[cfg(not(target_arch = "wasm32"))]
    pub fn submit_with_shader_origin(
        &mut self,
        submission: SubmissionId,
        frame: &Frame,
        origin: &ShaderOrigin<'_>,
    ) {
        self.start(submission, frame, origin);
    }

    pub(crate) fn start(
        &mut self,
        submission: SubmissionId,
        frame: &Frame,
        #[cfg(not(target_arch = "wasm32"))] origin: &ShaderOrigin<'_>,
    ) {
        if self.staged.is_some() {
            self.waiting.push_back((submission, frame.clone()));
            return;
        }
        self.current = submission;
        if self.lost {
            self.reply(ReplyBody::Refused(Refusal {
                command_index: 0,
                reason: "device lost; fix: recover and rebuild resources".into(),
            }));
            return;
        }
        #[cfg(not(target_arch = "wasm32"))]
        let checked = match self.shader_sources.as_ref() {
            Some(sources) => {
                validate_native(frame, &self.table, |command, _| {
                    if let Command::CreateBakedShaderModule(_, key, _) = command
                        && !sources.contains_key(key)
                    {
                        return Err("unknown baked shader key; fix: register_shaders before creating module".into());
                    }
                    Ok(())
                })
            }
            None => validate(frame, &self.table),
        };
        #[cfg(target_arch = "wasm32")]
        let checked = validate(frame, &self.table);
        let changes = match checked.and_then(|changes| {
            self.check_limits(frame, &self.raw.limits())
                .map(|()| changes)
        }) {
            Ok(changes) => changes,
            Err(e) => {
                self.reply(ReplyBody::Refused(e));
                return;
            }
        };
        let mut scopes = vec![];
        #[cfg(not(target_arch = "wasm32"))]
        let mut pending_pipelines: Vec<(usize, Handle<RenderPipeline>, &PipelineDesc)> = Vec::new();
        for (index, command) in frame.commands.iter().enumerate() {
            #[cfg(not(target_arch = "wasm32"))]
            if let Command::CreateRenderPipeline(h, d) = command {
                pending_pipelines.push((index, *h, d));
                continue;
            }
            if create_key(command).is_some() {
                let guards = error_scopes(&self.raw);
                self.command(frame, index);
                for scope in guards {
                    scopes.push((index as u32, Box::pin(scope.pop()) as ErrorFuture));
                }
            }
        }
        #[cfg(not(target_arch = "wasm32"))]
        if !pending_pipelines.is_empty() {
            #[cfg(debug_assertions)]
            let serial = self.seed_serial_pipelines;
            #[cfg(not(debug_assertions))]
            let serial = false;
            if pending_pipelines.len() == 1 || serial {
                for (index, _, _) in pending_pipelines {
                    let guards = error_scopes(&self.raw);
                    self.command(frame, index);
                    for scope in guards {
                        scopes.push((index as u32, Box::pin(scope.pop()) as ErrorFuture));
                    }
                }
            } else {
                // Shader modules and pipeline layouts created earlier in the frame are resident.
                // With the std feature, wgpu keys error scopes by thread. Each worker
                // pushes and pops its own scopes so refusals carry exact command indices.
                let workers = std::thread::available_parallelism()
                    .map(|n| n.get())
                    .unwrap_or(4)
                    .clamp(2, 6)
                    .min(pending_pipelines.len());
                let chunk_size = pending_pipelines.len().div_ceil(workers);
                let built: Vec<(u32, u32, wgpu::RenderPipeline, [Option<wgpu::Error>; 3])> =
                    std::thread::scope(|scope| {
                        let raw = &self.raw;
                        let layouts = &self.resources.pipeline_layouts;
                        let shaders = &self.resources.shaders;
                        let zero_bias = self.zero_bias();
                        let mut handles = Vec::with_capacity(workers);
                        for chunk in pending_pipelines.chunks(chunk_size) {
                            handles.push(scope.spawn(move || {
                                chunk
                                    .iter()
                                    .map(|&(cmd_idx, h, d)| {
                                        let guards = error_scopes(raw);
                                        let pipeline = crate::execute::build_render_pipeline(
                                            raw, layouts, shaders, zero_bias, frame, d,
                                        );
                                        let errors = guards.map(|s| poll_native_error(s.pop()));
                                        (cmd_idx as u32, h.index, pipeline, errors)
                                    })
                                    .collect::<Vec<_>>()
                            }));
                        }
                        handles
                            .into_iter()
                            .flat_map(|t| t.join().expect("pipeline compile worker"))
                            .collect()
                    });
                for (cmd_idx, handle_idx, pipeline, errors) in built {
                    self.resources.pipelines.insert(handle_idx, pipeline);
                    for err in errors.into_iter().flatten() {
                        scopes.push((
                            cmd_idx,
                            Box::pin(std::future::ready(Some(err))) as ErrorFuture,
                        ));
                    }
                }
                #[cfg(debug_assertions)]
                {
                    self.parallel_pipeline_batches += 1;
                }
            }
        }
        let mut refusal = None;
        #[cfg(not(target_arch = "wasm32"))]
        let explain = |index, error: &wgpu::Error| match error {
            wgpu::Error::Validation { .. } => self.shader_error(frame, index, origin),
            _ => None,
        };
        #[cfg(target_arch = "wasm32")]
        let explain = |_, _: &wgpu::Error| None;
        let ready = resolve(&mut scopes, &mut refusal, explain);
        #[cfg(not(target_arch = "wasm32"))]
        assert!(ready, "native error scope did not resolve inside submit");
        #[cfg(test)]
        let ready = ready && !self.defer_scopes;
        if ready {
            self.finish(frame, changes, refusal);
        } else {
            self.staged = Some(Staged {
                submission,
                frame: frame.clone(),
                changes,
                scopes,
                refusal,
            });
        }
    }
    fn submit_pass_encoder(&mut self, start: u32, encoder: wgpu::CommandEncoder) {
        let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
        self.queue.submit([encoder.finish()]);
        self.uploads.submitted();
        self.errors
            .push((self.current, start, Box::pin(scope.pop())));
        #[cfg(debug_assertions)]
        {
            self.pass_submits += 1;
        }
    }
    fn open_pass_encoder(
        &self,
        encoder: &mut Option<(u32, wgpu::CommandEncoder)>,
        start: u32,
    ) -> (u32, wgpu::CommandEncoder) {
        encoder.take().unwrap_or_else(|| {
            (
                start,
                self.raw
                    .create_command_encoder(&wgpu::CommandEncoderDescriptor::default()),
            )
        })
    }
    fn park_pass_encoder(
        &mut self,
        encoder: &mut Option<(u32, wgpu::CommandEncoder)>,
        batch_start: u32,
        enc: wgpu::CommandEncoder,
    ) {
        #[cfg(debug_assertions)]
        let flush_each = self.seed_unbatched_passes;
        #[cfg(not(debug_assertions))]
        let flush_each = false;
        if flush_each {
            self.submit_pass_encoder(batch_start, enc);
        } else {
            *encoder = Some((batch_start, enc));
        }
    }
    /// Records a run of buffer writes ahead of the passes that follow it. Commands of one
    /// encoder run in order, so a write after a pass needs no submission of its own.
    #[cfg(not(target_arch = "wasm32"))]
    fn write_run(
        &mut self,
        frame: &Frame,
        run: std::ops::Range<usize>,
        encoder: &mut Option<(u32, wgpu::CommandEncoder)>,
    ) {
        let start = run.start as u32;
        #[cfg(debug_assertions)]
        if self.uploads.stats.unpacked && run.len() > 1 {
            for i in run {
                if matches!(frame.commands[i], Command::WriteBuffer { .. }) {
                    self.write_run(frame, i..i + 1, encoder);
                    let (start, enc) = encoder.take().expect("the write's encoder");
                    self.submit_pass_encoder(start, enc);
                }
            }
            return;
        }
        let (batch_start, mut enc) = self.open_pass_encoder(encoder, start);
        let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
        let writes = frame.commands[run].iter().filter_map(|c| match c {
            Command::WriteBuffer {
                buffer,
                offset,
                bytes,
            } => {
                let data = arena(frame, *bytes).expect("validated range");
                Some((buffer.index, *offset, data))
            }
            _ => None,
        });
        self.uploads
            .record(&self.raw, &mut enc, &self.resources.buffers, writes);
        self.errors
            .push((self.current, start, Box::pin(scope.pop())));
        *encoder = Some((batch_start, enc));
    }
    /// The queue writes at its next submission, so the passes before a write go first.
    #[cfg(target_arch = "wasm32")]
    fn write_run(
        &mut self,
        frame: &Frame,
        run: std::ops::Range<usize>,
        encoder: &mut Option<(u32, wgpu::CommandEncoder)>,
    ) {
        if let Some((batch_start, enc)) = encoder.take() {
            self.submit_pass_encoder(batch_start, enc);
        }
        let start = run.start as u32;
        let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
        for c in &frame.commands[run] {
            if let Command::WriteBuffer {
                buffer,
                offset,
                bytes,
            } = c
            {
                let data = arena(frame, *bytes).expect("validated range");
                let target = &self.resources.buffers[&buffer.index];
                self.uploads.write(&self.queue, target, *offset, data);
            }
        }
        self.errors
            .push((self.current, start, Box::pin(scope.pop())));
    }
    fn finish(&mut self, frame: &Frame, changes: ResourceChanges, refusal: Option<Refusal>) {
        if let Some(refusal) = refusal {
            #[cfg(test)]
            if self.leak_refused {
                self.table.commit(changes);
                self.reply(ReplyBody::Refused(refusal));
                return;
            }
            for command in &frame.commands {
                if let Some((kind, index)) = create_key(command) {
                    self.resources.remove(kind, index);
                }
            }
            self.reply(ReplyBody::Refused(refusal));
            return;
        }
        for command in &frame.commands {
            if let Command::CreateRenderPipeline(h, _) = command {
                self.reply(ReplyBody::PipelineReady(*h));
            }
        }
        let mut picture = None;
        let mut encoder: Option<(u32, wgpu::CommandEncoder)> = None;
        let timers_requested = self.table.capabilities.has(Capability::TimestampQueries);
        let mut timestamps = None;
        let mut need_slot = timers_requested;
        #[cfg(debug_assertions)]
        if self.seed_drop_timestamps {
            need_slot = false;
        }
        let mut i = 0;
        while i < frame.commands.len() {
            if create_key(&frame.commands[i]).is_some() {
                i += 1;
                continue;
            }
            let start = i;
            let pass = match &frame.commands[i] {
                Command::BeginRenderPass(d) => Some((d.pass, Some(d))),
                Command::BeginComputePass(d) => Some((d.pass, None)),
                _ => None,
            };
            if let Some((id, render)) = pass {
                let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
                let commands = &frame.commands[i + 1..];
                let len = commands
                    .iter()
                    .position(|c| matches!(c, Command::EndRenderPass | Command::EndComputePass))
                    .expect("validated pass end");
                let (batch_start, mut enc) = self.open_pass_encoder(&mut encoder, start as u32);
                if need_slot {
                    need_slot = false;
                    timestamps = self
                        .timestamps
                        .iter()
                        .position(|ts| !ts.pending())
                        .map(|i| self.timestamps.swap_remove(i));
                }
                let timer = timestamps.as_mut().and_then(|ts| ts.alloc(id));
                if let Some(desc) = render {
                    self.render(&mut enc, desc, &commands[..len], timer);
                } else {
                    self.compute(&mut enc, &commands[..len], timer);
                }
                if timestamps.is_none() && (render.is_some() || timers_requested) {
                    self.reply(ReplyBody::PassTime {
                        pass: id,
                        nanos: None,
                    });
                }
                self.errors
                    .push((self.current, start as u32, Box::pin(scope.pop())));
                self.park_pass_encoder(&mut encoder, batch_start, enc);
                i += len + 1;
            } else if matches!(
                frame.commands[i],
                Command::CopyBlocks { .. } | Command::CopyBlockRegion { .. }
            ) {
                // Buffer copies are ordered in the encoder. Queue writes still
                // flush the batch before changing any source data.
                let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
                let (batch_start, mut enc) = self.open_pass_encoder(&mut encoder, start as u32);
                // One recording scope for the run, plus the existing scope around
                // finish() for errors deferred by native encoders.
                loop {
                    self.copy_blocks(&mut enc, &frame.commands[i]);
                    if !matches!(
                        frame.commands.get(i + 1),
                        Some(Command::CopyBlocks { .. } | Command::CopyBlockRegion { .. })
                    ) {
                        break;
                    }
                    i += 1;
                }
                self.errors
                    .push((self.current, start as u32, Box::pin(scope.pop())));
                self.park_pass_encoder(&mut encoder, batch_start, enc);
            } else if matches!(frame.commands[i], Command::Destroy(_, _)) {
                // Resources::remove drops wgpu handles without calling Buffer::destroy or
                // Texture::destroy; recorded passes retain references until submit. If remove
                // ever destroys backing buffers or textures directly, flush encoder first.
                let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
                self.command(frame, i);
                self.errors
                    .push((self.current, start as u32, Box::pin(scope.pop())));
            } else if matches!(frame.commands[i], Command::WriteBuffer { .. }) {
                let run = frame.commands[i..]
                    .iter()
                    .position(|c| {
                        !matches!(c, Command::WriteBuffer { .. }) && create_key(c).is_none()
                    })
                    .map_or(frame.commands.len(), |n| i + n);
                self.write_run(frame, i..run, &mut encoder);
                i = run - 1;
            } else {
                if let Some((batch_start, enc)) = encoder.take() {
                    self.submit_pass_encoder(batch_start, enc);
                }
                let scope = self.raw.push_error_scope(wgpu::ErrorFilter::Validation);
                picture = self.command(frame, i).or(picture);
                self.errors
                    .push((self.current, start as u32, Box::pin(scope.pop())));
            }
            i += 1;
        }
        if let Some(ts) = timestamps.as_ref()
            && self.adapter.backend != wgpu::Backend::Metal
        {
            let (batch_start, mut enc) =
                self.open_pass_encoder(&mut encoder, frame.commands.len().saturating_sub(1) as u32);
            ts.encode_resolve(&mut enc);
            self.submit_pass_encoder(batch_start, enc);
        } else if let Some((batch_start, enc)) = encoder.take() {
            self.submit_pass_encoder(batch_start, enc);
        }
        if let Some(ts) = timestamps {
            self.map_timestamps(ts);
        }
        self.table.commit(changes);
        self.reply(ReplyBody::Committed);
        if let Some(answer) = picture {
            self.reply(ReplyBody::Presentation(answer));
        }
    }
    pub(crate) fn advance(&mut self) {
        #[cfg(test)]
        if self.defer_scopes {
            return;
        }
        if let Some(mut pending) = self.staged.take() {
            if !resolve(&mut pending.scopes, &mut pending.refusal, |_, _| None) {
                self.staged = Some(pending);
                return;
            }
            self.current = pending.submission;
            self.finish(&pending.frame, pending.changes, pending.refusal);
        }
        while self.staged.is_none() {
            #[cfg(debug_assertions)]
            if self.reverse_queue {
                self.waiting.make_contiguous().reverse();
                self.reverse_queue = false;
            }
            let Some((id, frame)) = self.waiting.pop_front() else {
                break;
            };
            self.start(
                id,
                &frame,
                #[cfg(not(target_arch = "wasm32"))]
                &|_| None,
            );
        }
    }
    pub(crate) fn cancel_pending(&mut self) {
        let pending = self
            .staged
            .take()
            .map(|p| p.submission)
            .into_iter()
            .chain(self.waiting.drain(..).map(|(s, _)| s))
            .collect::<Vec<_>>();
        self.errors.clear();
        self.uploads = UploadBelt::new();
        for id in pending {
            self.current = id;
            self.reply(ReplyBody::Refused(Refusal {
                command_index: 0,
                reason: "device lost before commit; fix: recover and resubmit".into(),
            }));
        }
    }
}

pub(crate) fn error_scopes(raw: &wgpu::Device) -> [wgpu::ErrorScopeGuard; 3] {
    let oom = raw.push_error_scope(wgpu::ErrorFilter::OutOfMemory);
    let internal = raw.push_error_scope(wgpu::ErrorFilter::Internal);
    let validation = raw.push_error_scope(wgpu::ErrorFilter::Validation);
    [validation, internal, oom]
}

#[cfg(not(target_arch = "wasm32"))]
pub(crate) fn poll_native_error(
    future: impl std::future::Future<Output = Option<wgpu::Error>>,
) -> Option<wgpu::Error> {
    let mut future = std::pin::pin!(future);
    let mut cx = Context::from_waker(Waker::noop());
    match future.as_mut().poll(&mut cx) {
        Poll::Ready(result) => result,
        Poll::Pending => panic!("native error scope did not resolve inside submit"),
    }
}

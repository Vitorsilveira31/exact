use super::*;

/// Persistent bindings for one input and output pair.
pub struct Prepared {
    pipeline: Handle<ComputePipeline>,
    grids: Vec<(u32, u32)>,
}

impl Plan {
    /// Bind the shader compiled from this plan's WGSL. Reserve consecutive
    /// indices starting at first for two buffers, one layout of each kind,
    /// one compute pipeline and one bind group per dispatch. Input and output
    /// must be distinct STORAGE buffers in the shader's device generation.
    pub fn prepare(
        &self,
        frame: &mut Frame,
        shader: Handle<ShaderModule>,
        first: u32,
        input: Handle<Buffer>,
        output: Handle<Buffer>,
    ) -> Result<Prepared, &'static str> {
        let generation = shader.generation;
        let scratch = Handle::new(first, generation);
        let params = Handle::new(
            first.checked_add(1).ok_or("buffer handle overflow")?,
            generation,
        );
        if input == output
            || [input, output]
                .iter()
                .any(|b| b.generation != generation || *b == scratch || *b == params)
        {
            return Err("use distinct buffers in the shader generation");
        }
        first
            .checked_add(self.steps.len() as u32 - 1)
            .ok_or("bind group handle overflow")?;
        let layout = Handle::new(first, generation);
        let pipeline_layout = Handle::new(first, generation);
        let pipeline = Handle::new(first, generation);
        // Immutable, aligned slices keep earlier dispatches independent of
        // upload ordering when a backend batches writes before the pass.
        let offset = u32::try_from(frame.bytes.len()).map_err(|_| "frame arena overflow")?;
        let length = self.steps.len() as u32 * 256;
        offset
            .checked_add(length + 3)
            .ok_or("frame arena overflow")?;
        frame.bytes.reserve(length as usize + 3);
        frame.commands.reserve(6 + self.steps.len());
        for step in &self.steps {
            for word in step.params {
                frame.bytes.extend(word.to_le_bytes());
            }
            frame
                .bytes
                .resize(frame.bytes.len() + 256 - size_of_val(&step.params), 0);
        }
        let entry = ByteRange {
            offset: offset + length,
            length: 3,
        };
        frame.bytes.extend(b"run");
        let bindings = [
            (BindingKind::StorageRead, input, self.input_bytes()),
            (BindingKind::StorageReadWrite, output, self.output_bytes()),
            (BindingKind::StorageReadWrite, scratch, self.scratch_bytes()),
            (
                BindingKind::Uniform,
                params,
                size_of_val(&self.steps[0].params) as u64,
            ),
        ];
        frame.commands.extend([
            Command::CreateBuffer(
                scratch,
                BufferDesc {
                    size: self.scratch_bytes(),
                    usage: BufferUsage::STORAGE,
                },
            ),
            Command::CreateBuffer(
                params,
                BufferDesc {
                    size: length.into(),
                    usage: BufferUsage::UNIFORM | BufferUsage::COPY_DST,
                },
            ),
            Command::WriteBuffer {
                buffer: params,
                offset: 0,
                bytes: ByteRange { offset, length },
            },
            Command::CreateBindGroupLayout(
                layout,
                bindings
                    .iter()
                    .enumerate()
                    .map(|(i, &(kind, _, _))| BindingLayout {
                        binding: i as u32,
                        visibility: Stages::Compute,
                        kind,
                    })
                    .collect(),
            ),
            Command::CreatePipelineLayout(pipeline_layout, vec![layout]),
            Command::CreateComputePipeline(
                pipeline,
                ComputePipelineDesc {
                    layout: pipeline_layout,
                    shader,
                    entry,
                },
            ),
        ]);
        let mut grids = Vec::with_capacity(self.steps.len());
        for (i, step) in self.steps.iter().enumerate() {
            let group = Handle::new(first + i as u32, generation);
            frame.commands.push(Command::CreateBindGroup(
                group,
                layout,
                bindings
                    .iter()
                    .enumerate()
                    .map(|(binding, &(kind, buffer, size))| {
                        let offset = if kind == BindingKind::Uniform {
                            i as u64 * 256
                        } else {
                            0
                        };
                        Binding {
                            binding: binding as u32,
                            resource: BindingResource::Buffer(buffer, offset, size),
                        }
                    })
                    .collect(),
            ));
            // Balance rows once, leaving less than a row of inactive groups.
            let y = step.groups.div_ceil(65_535);
            grids.push((step.groups.div_ceil(y), y));
        }
        Ok(Prepared { pipeline, grids })
    }
}

impl Prepared {
    /// Append inside an open compute pass. No CPU readback or setup on reuse.
    pub fn dispatch(&self, frame: &mut Frame) {
        frame.commands.reserve(1 + 2 * self.grids.len());
        frame
            .commands
            .push(Command::SetComputePipeline(self.pipeline));
        for (i, &(x, y)) in self.grids.iter().enumerate() {
            let group = Handle::new(self.pipeline.index + i as u32, self.pipeline.generation);
            frame.commands.extend([
                Command::SetComputeBindGroup(0, group),
                Command::DispatchWorkgroups(x, y, 1),
            ]);
        }
    }

    /// Retire the plan's resources outside a pass. The caller retains both
    /// storage buffers and the shader. Retired indices cannot be reused.
    pub fn destroy(self, frame: &mut Frame) {
        let first = self.pipeline.index;
        let handle = |index| Handle::new(index, self.pipeline.generation);
        frame.commands.reserve(5 + self.grids.len());
        for i in 0..self.grids.len() {
            frame
                .commands
                .push(Command::Destroy(Kind::BindGroup, handle(first + i as u32)));
        }
        frame.commands.extend([
            Command::Destroy(Kind::ComputePipeline, handle(first)),
            Command::Destroy(Kind::PipelineLayout, handle(first)),
            Command::Destroy(Kind::BindGroupLayout, handle(first)),
            Command::Destroy(Kind::Buffer, handle(first + 1)),
            Command::Destroy(Kind::Buffer, handle(first)),
        ]);
    }
}

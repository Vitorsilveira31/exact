use exact_gpu_device::*;

fn h<K>(index: u32) -> Handle<K> {
    Handle::new(index, 7)
}

fn buffer(binding: u32, base: u64, size: u64) -> Binding {
    Binding {
        binding,
        resource: BindingResource::Buffer(h(0), base, size),
    }
}

fn slot(binding: u32) -> OffsetBinding {
    OffsetBinding {
        binding,
        buffer_size: 768,
    }
}

#[test]
fn dispatches_share_groups_until_retirement() {
    let source = b"@compute @workgroup_size(1) fn main() {}";
    let mut frame = Frame {
        bytes: source.to_vec(),
        commands: vec![
            Command::CreateBuffer(
                h(0),
                BufferDesc {
                    size: 768,
                    usage: BufferUsage::UNIFORM,
                },
            ),
            Command::CreateShaderModule(
                h(0),
                ByteRange {
                    offset: 0,
                    length: source.len() as u32,
                },
                Capabilities::default(),
            ),
            Command::CreateBindGroupLayout(
                h(0),
                [2, 4, 6]
                    .map(|binding| BindingLayout {
                        binding,
                        kind: BindingKind::Uniform,
                        visibility: Stages::Compute,
                    })
                    .to_vec(),
            ),
            Command::CreatePipelineLayout(h(0), vec![h(0)]),
            Command::CreateComputePipeline(
                h(0),
                ComputePipelineDesc {
                    layout: h(0),
                    shader: h(0),
                    entry: ByteRange {
                        offset: 31,
                        length: 4,
                    },
                },
            ),
        ],
    };
    let mut plan = OffsetPlan::new(
        h(0),
        vec![buffer(2, 256, 256), buffer(4, 0, 16), buffer(6, 0, 64)],
        &[slot(6), slot(2)],
    )
    .unwrap();
    let mut next = h(9);
    let groups = [[0, 256], [256, 0], [0, 256], [256, 256]].map(|offsets| {
        plan.prepare(&offsets, &mut next, &mut frame.commands)
            .unwrap()
    });
    assert_eq!(groups, [h(9), h(10), h(9), h(11)]);
    assert_eq!(next, h(12));
    assert_eq!(
        frame.commands[5..],
        [(9, 512, 0), (10, 256, 256), (11, 512, 256)].map(|(i, a, b)| Command::CreateBindGroup(
            h(i),
            h(0),
            vec![buffer(2, a, 256), buffer(4, 0, 16), buffer(6, b, 64)]
        ))
    );
    frame.commands.extend([
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![],
            writes: vec![],
            pass: 1,
        }),
        Command::SetComputePipeline(h(0)),
    ]);
    for group in groups {
        frame.commands.extend([
            Command::SetComputeBindGroup(0, group),
            Command::DispatchWorkgroups(1, 1, 1),
        ]);
    }
    frame.commands.push(Command::EndComputePass);
    assert_eq!(decode(&encode(&frame)).unwrap(), frame);
    let mut table = ResourceTable::new(7, Capabilities::default());
    table.commit(validate(&frame, &table).unwrap());
    frame.commands.clear();
    assert_eq!(
        plan.prepare(&[256, 0], &mut next, &mut frame.commands)
            .unwrap(),
        h(10)
    );
    assert!(frame.commands.is_empty());
    plan.retire(&mut frame.commands);
    assert_eq!(frame.commands.len(), 3);
    for i in 9..12 {
        assert!(
            frame
                .commands
                .contains(&Command::Destroy(Kind::BindGroup, h(i)))
        );
    }
    table.commit(validate(&frame, &table).unwrap());
    assert!(validate(&frame, &table).is_err());
}

#[test]
fn invalid_tuples_do_not_consume_handles_or_poison_the_cache() {
    let mut plan = OffsetPlan::new(h(0), vec![buffer(2, 256, 256)], &[slot(2)]).unwrap();
    let mut commands = vec![];
    let mut next = h(5);
    for tuple in [&[][..], &[0, 0], &[4], &[512], &[u64::MAX - 255]] {
        assert!(plan.prepare(tuple, &mut next, &mut commands).is_err());
    }
    assert_eq!(next, h(5));
    let mut exhausted = h(u32::MAX);
    assert!(plan.prepare(&[0], &mut exhausted, &mut commands).is_err());
    assert_eq!(exhausted, h(u32::MAX));
    assert!(commands.is_empty());
    assert_eq!(plan.prepare(&[0], &mut next, &mut commands).unwrap(), h(5));
    let mut stale = Handle::new(6, 8);
    for tuple in [[0], [256]] {
        assert!(plan.prepare(&tuple, &mut stale, &mut commands).is_err());
    }
    assert_eq!(commands.len(), 1);
    assert_eq!(stale, Handle::new(6, 8));
}

#[test]
fn invalid_binding_selections_and_base_ranges_are_refused() {
    let valid = buffer(2, 0, 16);
    for entry in [
        buffer(2, 4, 16),
        buffer(2, 0, 0),
        buffer(2, 256, u64::MAX),
        Binding {
            binding: 2,
            resource: BindingResource::Sampler(h(0)),
        },
        Binding {
            binding: 2,
            resource: BindingResource::Buffer(Handle::new(0, 6), 0, 16),
        },
    ] {
        assert!(OffsetPlan::new(h(0), vec![entry], &[slot(2)]).is_err());
    }
    assert!(OffsetPlan::new(h(0), vec![valid.clone()], &[slot(3)]).is_err());
    assert!(OffsetPlan::new(h(0), vec![valid.clone()], &[slot(2), slot(2)]).is_err());
    assert!(OffsetPlan::new(h(0), vec![valid.clone(), valid], &[slot(2)]).is_err());
}

#[test]
fn discarding_a_frame_keeps_older_groups_and_recreates_its_new_groups() {
    let mut plan = OffsetPlan::new(h(0), vec![buffer(2, 0, 256)], &[slot(2)]).unwrap();
    let mut commands = vec![];
    let mut next = h(5);
    let live = plan.prepare(&[0], &mut next, &mut commands).unwrap();
    let checkpoint = next;
    plan.prepare(&[256], &mut next, &mut commands).unwrap();
    commands.clear();
    assert!(plan.discard_from(Handle::new(0, 8)).is_err());
    plan.discard_from(checkpoint).unwrap();
    assert_eq!(plan.prepare(&[0], &mut next, &mut commands).unwrap(), live);
    assert!(commands.is_empty());
    assert_eq!(
        plan.prepare(&[256], &mut next, &mut commands).unwrap(),
        h(7)
    );
    assert_eq!(commands.len(), 1);
}

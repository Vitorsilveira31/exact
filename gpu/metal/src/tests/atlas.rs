use super::*;

#[test]
fn atlas_initializes_dense_and_new_sparse_tiles_with_exact_words() {
    let mut d = device();
    let size = Size {
        width: 513,
        height: 515,
    };
    let mut desc = AtlasDesc::color(size);
    desc.texture.usage = desc.texture.usage | TextureUsage::RENDER_ATTACHMENT;
    assert_eq!(
        d.atlas_tile_size(Format::R8Unorm, desc.texture.usage),
        Err(AtlasFallback::UnsupportedFormat)
    );
    for (i, (format, word)) in [
        (Format::Rgba8Unorm, 0x12345678),
        (Format::R32Float, 0.625f32.to_bits()),
        (Format::R32Uint, 1f32.to_bits()),
    ]
    .into_iter()
    .enumerate()
    {
        desc.texture.format = format;
        desc.init = AtlasInit::Word(word);
        let h = Handle::new(2 * i as u32, 1);
        assert_eq!(
            d.create_texture_atlas(h, desc.clone(), 0).unwrap(),
            AtlasBacking::Dense(AtlasFallback::Disabled)
        );
        let dense = atlas_bytes(&mut d, h, 10 * i as u64 + 1);
        assert_eq!(dense.len(), size.width as usize * size.height as usize * 4);
        assert!(
            dense
                .as_chunks::<4>()
                .0
                .iter()
                .all(|pixel| *pixel == word.to_le_bytes())
        );
        let h = Handle::new(2 * i as u32 + 1, 1);
        let geometry = d.atlas_tile_size(format, desc.texture.usage);
        let backing = d.create_texture_atlas(h, desc.clone(), 3).unwrap();
        if !d.raw.supportsFamily(MTLGPUFamily::Apple6) || cfg!(target_env = "sim") {
            assert_eq!(
                backing,
                AtlasBacking::Dense(AtlasFallback::UnsupportedDevice)
            );
            continue;
        }
        let tile = geometry.unwrap();
        assert_eq!(backing, AtlasBacking::Sparse(tile));
        let first = AtlasTile { x: 0, y: 0 };
        let last = AtlasTile {
            x: (size.width - 1) / tile.width,
            y: (size.height - 1) / tile.height,
        };
        let retained = AtlasTile { x: 1, y: 0 };
        // Replace two dirty tiles at capacity so the spare heap page
        // alone cannot satisfy the update. Keep a third tile untouched.
        let left = [first, AtlasTile { x: 0, y: 1 }];
        let right = [last, AtlasTile { x: last.x, y: 0 }];
        let offset = 4 * tile.width as usize;
        let mut dirty = Frame {
            commands: vec![],
            bytes: vec![99; 4],
        };
        for page in [first, left[1], retained] {
            dirty.commands.push(Command::WriteTexture(
                h,
                Rect {
                    x: page.x * tile.width,
                    y: page.y * tile.height,
                    width: 1,
                    height: 1,
                },
                ByteRange {
                    offset: 0,
                    length: 4,
                },
                4,
                0,
            ));
        }
        let initial = [first, left[1], retained];
        for (j, update) in [
            AtlasUpdate::Replace(&initial),
            AtlasUpdate::Delta {
                remove: &left,
                add: &right,
            },
            AtlasUpdate::Replace(&initial),
        ]
        .into_iter()
        .enumerate()
        {
            assert_eq!(
                d.enqueue_atlas_tiles(h, update).unwrap(),
                AtlasEnqueue::Queued
            );
            let id = 10 * i as u64 + 2 + 3 * j as u64;
            let bytes = atlas_bytes(&mut d, h, id);
            let expected = if j == 0 { word.to_le_bytes() } else { [99; 4] };
            assert_eq!(bytes[offset..offset + 4], expected);
            for page in left.into_iter().chain(right) {
                let mapped = right.contains(&page) == (j == 1);
                let expected = if mapped { word } else { 0 }.to_le_bytes();
                let pos = 4 * (page.x * tile.width + page.y * tile.height * size.width) as usize;
                assert_eq!(bytes[pos..pos + 4], expected);
            }
            assert_eq!(
                bytes[bytes.len() - 4..],
                if j == 1 { word } else { 0 }.to_le_bytes()
            );
            if j == 0 {
                commit(&mut d, id + 1, &dirty);
                assert_eq!(atlas_pixel(&mut d, h, id + 2), [99; 4]);
            }
        }
    }
}

#[test]
fn atlas_storage_falls_back_to_writable_dense_memory() {
    use Command::*;
    fn h<T>() -> Handle<T> {
        Handle::new(1, 1)
    }
    let mut d = device();
    let mut atlas = AtlasDesc::color(Size {
        width: 512,
        height: 512,
    });
    atlas.texture.usage =
        atlas.texture.usage | TextureUsage::RENDER_ATTACHMENT | TextureUsage::STORAGE_BINDING;
    atlas.texture.format = Format::R32Uint;
    let word = 1f32.to_bits();
    atlas.init = AtlasInit::Word(word);
    assert_eq!(
        d.atlas_tile_size(atlas.texture.format, atlas.texture.usage),
        Err(AtlasFallback::UnsupportedFormat)
    );
    let before = d.counters();
    assert!(
        d.create_texture_atlas_with_policy(h(), atlas.clone(), 2, SparsePolicy::RequireSparse)
            .unwrap_err()
            .contains("sparse backing required")
    );
    assert_eq!(d.counters(), before);
    assert_eq!(
        d.create_texture_atlas(h(), atlas, 2).unwrap(),
        AtlasBacking::Dense(AtlasFallback::UnsupportedFormat)
    );
    let source = r#"
        @group(0) @binding(0) var atlas:texture_storage_2d<r32uint,write>;
        @compute @workgroup_size(1) fn shade() {
            textureStore(atlas, vec2i(0), vec4u(41));
            textureStore(atlas, vec2i(511), vec4u(42));
        }"#;
    let len = source.len() as u32;
    let setup = Frame {
        commands: vec![
            CreateTextureView(h(), h()),
            CreateShaderModule(
                h(),
                ByteRange {
                    offset: 0,
                    length: len,
                },
                Capabilities(0),
            ),
            CreateBindGroupLayout(
                h(),
                vec![BindingLayout {
                    binding: 0,
                    visibility: Stages::Compute,
                    kind: BindingKind::StorageTextureWriteR32Uint,
                }],
            ),
            CreateBindGroup(
                h(),
                h(),
                vec![Binding {
                    binding: 0,
                    resource: BindingResource::Texture(h()),
                }],
            ),
            CreatePipelineLayout(h(), vec![h()]),
            CreateComputePipeline(
                h(),
                ComputePipelineDesc {
                    shader: h(),
                    layout: h(),
                    entry: ByteRange {
                        offset: len,
                        length: 5,
                    },
                },
            ),
        ],
        bytes: [source.as_bytes(), b"shade"].concat(),
    };
    let recording = exact_gpu_bake::rewrite_frames(
        &[setup],
        crate::target(),
        exact_gpu_manifest::MetalMathMode::DefaultFast,
    )
    .unwrap();
    d.register_shaders(recording.metal_variants).unwrap();
    commit(&mut d, 1, &recording.frames[0]);
    let mut write = d
        .prepare_detached(frame(vec![
            BeginComputePass(ComputePassDesc {
                pass: 0,
                reads: vec![],
                writes: vec![h()],
            }),
            SetComputePipeline(h()),
            SetComputeBindGroup(0, h()),
            DispatchWorkgroups(1, 1, 1),
            EndComputePass,
        ]))
        .unwrap();
    write.replay(&mut d, SubmissionId(2));
    assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
    let data = atlas_bytes(&mut d, h(), 3);
    assert_eq!(&data[..4], &41u32.to_le_bytes());
    assert_eq!(&data[data.len() - 4..], &42u32.to_le_bytes());
    assert_eq!(&data[4..8], &word.to_le_bytes());
}

#[test]
fn atlas_discard_does_not_erase_new_page_initialization() {
    use Command::*;
    fn h<T>() -> Handle<T> {
        Handle::new(0, 1)
    }
    let mut d = device();
    let mut atlas = AtlasDesc::color(Size {
        width: 512,
        height: 512,
    });
    atlas.texture.usage = atlas.texture.usage | TextureUsage::RENDER_ATTACHMENT;
    let word = 1f32.to_bits();
    atlas.texture.format = Format::R32Uint;
    atlas.init = AtlasInit::Word(word);
    let Some(tile) = d.create_texture_atlas(h(), atlas, 2).unwrap().tile_size() else {
        assert!(!d.raw.supportsFamily(MTLGPUFamily::Apple6) || cfg!(target_env = "sim"));
        return;
    };
    let a = AtlasTile { x: 0, y: 0 };
    let b = AtlasTile { x: 1, y: 0 };
    d.set_atlas_tiles(h(), &[a]).unwrap();
    let mut discard = frame(vec![
        CreateTextureView(h(), h()),
        BeginRenderPass(PassDesc {
            pass: 0,
            colors: vec![ColorAttachment {
                view: h(),
                resolve: None,
                load: ColorLoad::Load,
                store: Store::Discard,
            }],
            depth: None,
            reads: vec![],
        }),
        EndRenderPass,
    ]);
    d.submit(SubmissionId(4), &discard);
    assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
    d.enqueue_atlas_tiles(h(), AtlasUpdate::Replace(&[a, b]))
        .unwrap();
    let data = atlas_bytes(&mut d, h(), 5);
    assert_eq!(&data[..4], &[0; 4]);
    let offset = 4 * tile.width as usize;
    assert_eq!(&data[offset..offset + 4], &word.to_le_bytes());

    discard.commands.remove(0);
    d.submit(SubmissionId(6), &discard);
    assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
    assert_eq!(
        d.enqueue_atlas_tiles(h(), AtlasUpdate::Replace(&[a, b]))
            .unwrap(),
        AtlasEnqueue::Unchanged
    );
    let data = atlas_bytes(&mut d, h(), 7);
    assert!(data.iter().all(|&b| b == 0));
    assert_eq!(d.count.sparse_discard_tiles, 2);
}

#[test]
fn atlas_maps_depth16_using_its_texel_width() {
    let mut d = device();
    let mut desc = AtlasDesc::depth(Size {
        width: 512,
        height: 512,
    });
    desc.texture.format = Format::Depth16Unorm;
    let h = Handle::new(2, 1);
    let backing = d.create_texture_atlas(h, desc, 1).unwrap();
    if let AtlasBacking::Sparse(_) = backing {
        d.set_atlas_tiles(h, &[AtlasTile { x: 0, y: 0 }]).unwrap();
    } else {
        assert!(!d.raw.supportsFamily(MTLGPUFamily::Apple8) || cfg!(target_env = "sim"));
    }
    let bytes = atlas_bytes(&mut d, h, 1);
    assert_eq!(bytes.len(), 512 * 512 * 2);
    assert!(bytes.iter().all(|b| *b == 0));

    let view = Handle::new(3, 1);
    d.submit(
        SubmissionId(2),
        &frame(vec![
            Command::CreateTextureView(view, h),
            Command::BeginRenderPass(PassDesc {
                pass: 0,
                colors: vec![],
                depth: Some(DepthAttachment {
                    view,
                    load: DepthLoad::Clear(Scalar::new(1.)),
                    store: Store::Store,
                }),
                reads: vec![],
            }),
            Command::EndRenderPass,
        ]),
    );
    assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
    let bytes = atlas_bytes(&mut d, h, 3);
    assert_eq!(&bytes[..2], &u16::MAX.to_le_bytes());
    if backing.tile_size().is_some() {
        assert_eq!(&bytes[bytes.len() - 2..], &[0; 2]);
    }
}

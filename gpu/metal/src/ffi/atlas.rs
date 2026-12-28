use super::*;
pub(crate) struct SparseAtlas {
    pub residency: AtlasResidency,
    pub clear: Obj<dyn MTLBuffer>,
    pub fence: Obj<dyn MTLFence>,
    // Metal needs the heap for subsequent tile mappings, even after texture creation.
    _heap: Obj<dyn MTLHeap>,
}

pub(crate) fn atlas_tile_size(
    device: &ProtocolObject<dyn MTLDevice>,
    format: Format,
    clear_bytes: usize,
) -> Result<Size, AtlasFallback> {
    let family = if format.is_depth() {
        // Apple7 supports placement-backed depth on some devices. This
        // allocator uses automatic backing through MTLHeapType::Sparse.
        MTLGPUFamily::Apple8
    } else {
        MTLGPUFamily::Apple6
    };
    if !device.supportsFamily(family) || cfg!(target_env = "sim") {
        return Err(AtlasFallback::UnsupportedDevice);
    }
    // SAFETY: All supported atlas formats use single-sample 2D images.
    let tile = unsafe {
        device.sparseTileSizeWithTextureType_pixelFormat_sampleCount(
            MTLTextureType::Type2D,
            pixel_format(format),
            1,
        )
    };
    let tile = Size {
        width: tile
            .width
            .try_into()
            .map_err(|_| AtlasFallback::UnsupportedLayout)?,
        height: tile
            .height
            .try_into()
            .map_err(|_| AtlasFallback::UnsupportedLayout)?,
    };
    if tile.width == 0 || tile.height == 0 {
        return Err(AtlasFallback::UnsupportedFormat);
    }
    if tile_bytes(tile, format).is_none_or(|n| n > clear_bytes) {
        return Err(AtlasFallback::UnsupportedLayout);
    }
    Ok(tile)
}

fn tile_bytes(tile: Size, format: Format) -> Option<usize> {
    (format.row_bytes(tile.width) as usize)
        .checked_next_multiple_of(256)?
        .checked_mul(tile.height as usize)
}

/// One immutable tile serves every mapping, including partial edge tiles.
/// Dense fallback uses a bounded strip that covers at least one row.
pub(crate) fn atlas_clear(
    device: &ProtocolObject<dyn MTLDevice>,
    zeros: &Obj<dyn MTLBuffer>,
    size: Size,
    format: Format,
    init: AtlasInit,
) -> Result<Obj<dyn MTLBuffer>, String> {
    let word = init.word();
    if word == 0 {
        return Ok(zeros.clone());
    }
    let len = tile_bytes(size, format)
        .ok_or("invalid atlas dimensions")?
        .min(zeros.length());
    let buffer = transfer::shared(device, len)?;
    let upload = Upload::new(buffer)?;
    upload.write(0, &word.to_le_bytes().repeat(len / 4));
    Ok(upload.buffer().clone())
}

pub(crate) fn sparse_atlas(
    device: &ProtocolObject<dyn MTLDevice>,
    desc: &TextureDesc,
    budget: usize,
    tile: Size,
    clear: Obj<dyn MTLBuffer>,
) -> Result<(Obj<dyn MTLTexture>, SparseAtlas), AtlasFallback> {
    let spec = encode::describe(desc, 1).ok_or(AtlasFallback::Allocation)?;
    let state = AtlasResidency::new(desc.size, tile, budget)
        .map_err(|_| AtlasFallback::UnsupportedLayout)?;
    let heap = MTLHeapDescriptor::new();
    heap.setType(MTLHeapType::Sparse);
    heap.setStorageMode(MTLStorageMode::Private);
    heap.setHazardTrackingMode(MTLHazardTrackingMode::Tracked);
    // Filling a sparse heap to its last page can silently drop the first
    // mapping under load. Keep one page free without raising the resident limit.
    let pages = budget.checked_add(1).ok_or(AtlasFallback::Allocation)?;
    heap.setSize(
        device
            .sparseTileSizeInBytes()
            .checked_mul(pages)
            .ok_or(AtlasFallback::Allocation)?,
    );
    let storage = device
        .newHeapWithDescriptor(&heap)
        .ok_or(AtlasFallback::Allocation)?;
    let texture = storage
        .newTextureWithDescriptor(&spec)
        .ok_or(AtlasFallback::Allocation)?;
    (texture.isSparse() && texture.firstMipmapInTail() > 0)
        .then_some((
            texture,
            SparseAtlas {
                residency: state,
                clear,
                fence: device.newFence().ok_or(AtlasFallback::Allocation)?,
                _heap: storage,
            },
        ))
        .ok_or(AtlasFallback::UnsupportedLayout)
}

pub(crate) fn map_tiles(
    encoder: &ProtocolObject<dyn MTLResourceStateCommandEncoder>,
    texture: &ProtocolObject<dyn MTLTexture>,
    mode: MTLSparseTextureMappingMode,
    tiles: impl Iterator<Item = AtlasTile>,
) {
    for tile in tiles {
        let region = MTLRegion {
            origin: MTLOrigin {
                x: tile.x as usize,
                y: tile.y as usize,
                z: 0,
            },
            size: MTLSize {
                width: 1,
                height: 1,
                depth: 1,
            },
        };
        // SAFETY: The validated delta names in-bounds tiles at level and
        // slice zero. The command buffer retains the texture through completion.
        unsafe {
            encoder.updateTextureMapping_mode_region_mipLevel_slice(texture, mode, region, 0, 0)
        };
    }
}

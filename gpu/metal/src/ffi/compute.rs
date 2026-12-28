//! Compute pipeline, mip-view, buffer-readback, and compute encoder FFI helpers (LLP 1232.002 D3).
#![allow(unsafe_code)]
use super::*;

pub(crate) fn max_threads_per_threadgroup(device: &ProtocolObject<dyn MTLDevice>) -> [u32; 3] {
    let size = device.maxThreadsPerThreadgroup();
    [size.width as u32, size.height as u32, size.depth as u32]
}

pub(crate) fn mip_view(
    texture: &ProtocolObject<dyn MTLTexture>,
    base_mip: u32,
    mip_count: u32,
) -> Option<Obj<dyn MTLTexture>> {
    let levels = objc2_foundation::NSRange::new(base_mip as usize, mip_count as usize);
    let slices = objc2_foundation::NSRange::new(0, texture.arrayLength());
    // SAFETY: shared validation guarantees base_mip + mip_count <= texture.mipmapLevelCount()
    // and slices spans the texture's full array length.
    unsafe {
        texture.newTextureViewWithPixelFormat_textureType_levels_slices(
            texture.pixelFormat(),
            texture.textureType(),
            levels,
            slices,
        )
    }
}

pub(crate) fn read_bytes(
    buffer: &ProtocolObject<dyn MTLBuffer>,
    len: usize,
) -> Result<Vec<u8>, &'static str> {
    assert!(len <= buffer.length());
    let base = contents(buffer)?.as_ptr();
    // SAFETY: GPU completion covers all `len` bytes written into this retained shared buffer.
    Ok(unsafe { std::slice::from_raw_parts(base, len).to_vec() })
}

pub(crate) fn compute_pipeline(
    device: &ProtocolObject<dyn MTLDevice>,
    function: &ProtocolObject<dyn MTLFunction>,
) -> Result<Obj<dyn MTLComputePipelineState>, String> {
    device
        .newComputePipelineStateWithFunction_error(function)
        .map_err(|e| error_text(Some(&e)))
}

pub(crate) fn attach_compute_timestamps(
    desc: &MTLComputePassDescriptor,
    buffer: &ProtocolObject<dyn MTLCounterSampleBuffer>,
    start_index: usize,
    end_index: usize,
) {
    let attachments = desc.sampleBufferAttachments();
    // SAFETY: slot 0 is always valid on `MTLComputePassSampleBufferAttachmentDescriptorArray`;
    // callers bound `start_index` and `end_index` to `< buffer.sampleCount()`.
    unsafe {
        let a = attachments.objectAtIndexedSubscript(0);
        a.setSampleBuffer(Some(buffer));
        a.setStartOfEncoderSampleIndex(start_index);
        a.setEndOfEncoderSampleIndex(end_index);
    }
}

pub(crate) fn compute_bind(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    slot: u8,
    b: &Bound,
    offsets: &[u32],
) {
    let s = slot as usize;
    // SAFETY: verified compute stage map bounds each typed slot; binding creation retains each resource.
    unsafe {
        match b {
            Bound::Buffer(buf, off, _) => {
                enc.setBuffer_offset_atIndex(Some(buf), off.resolve(offsets), s)
            }
            Bound::Heap(heap) => {
                let Heap { textures, ids } = &**heap;
                // Tier 2 argument buffers contain one MTLResourceID per
                // Naga argument wrapper. The group retains all views.
                for tex in textures {
                    enc.useResource_usage(ProtocolObject::from_ref(&**tex), MTLResourceUsage::Read);
                }
                enc.setBytes_length_atIndex(
                    NonNull::from(&ids[0]).cast(),
                    size_of_val(ids.as_ref()),
                    s,
                );
            }
            Bound::Texture(tex) => enc.setTexture_atIndex(Some(tex), s),
            Bound::Sampler(samp) => enc.setSamplerState_atIndex(Some(samp), s),
        }
    }
}

pub(crate) fn compute_sizes(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    slot: u8,
    words: &[u32],
) {
    let bytes = std::mem::size_of_val(words);
    assert!(bytes > 0 && bytes <= 4096);
    let ptr = NonNull::from(&words[0]).cast();
    // SAFETY: manifest verification reserves this slot; Metal copies the live slice immediately.
    unsafe { enc.setBytes_length_atIndex(ptr, bytes, slot as usize) };
}

pub(crate) fn dispatch(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    groups: [u32; 3],
    workgroup_size: [u32; 3],
) {
    enc.dispatchThreadgroups_threadsPerThreadgroup(
        MTLSize {
            width: groups[0] as usize,
            height: groups[1] as usize,
            depth: groups[2] as usize,
        },
        MTLSize {
            width: workgroup_size[0] as usize,
            height: workgroup_size[1] as usize,
            depth: workgroup_size[2] as usize,
        },
    );
}

pub(crate) fn load_clamp_pipeline(
    device: &ProtocolObject<dyn MTLDevice>,
    metallib: &[u8],
    function_name: &str,
) -> Result<Obj<dyn MTLComputePipelineState>, String> {
    let data = dispatch2::DispatchData::from_bytes(metallib);
    let library = device
        .newLibraryWithData_error(&data)
        .map_err(|e| format!("Metal indirect clamp library: {}", error_text(Some(&e))))?;
    let name = shader_name(function_name)?;
    let function = library
        .newFunctionWithName(&name)
        .ok_or("missing indirect clamp function in Metal library")?;
    compute_pipeline(device, &function)
}

pub(crate) fn private_buffer(
    device: &ProtocolObject<dyn MTLDevice>,
    bytes: usize,
) -> Result<Obj<dyn MTLBuffer>, String> {
    if bytes > device.maxBufferLength() {
        return Err("indirect scratch exceeds Metal buffer limit".into());
    }
    device
        .newBufferWithLength_options(bytes, MTLResourceOptions::StorageModePrivate)
        .ok_or_else(|| "Metal indirect scratch allocation failed".into())
}

pub(crate) fn compute_set_buffer(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    slot: usize,
    buffer: &ProtocolObject<dyn MTLBuffer>,
    offset: usize,
) {
    // SAFETY: slot and offset are validated against the prebaked clamp kernel ABI.
    unsafe { enc.setBuffer_offset_atIndex(Some(buffer), offset, slot) };
}

pub(crate) fn compute_set_bytes<T: Copy>(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    slot: usize,
    value: &[T],
) {
    let bytes = size_of_val(value);
    assert!(bytes > 0 && bytes <= 4096);
    let ptr = NonNull::from(&value[0]).cast();
    // SAFETY: Metal copies `bytes` immediately from the live `value` reference.
    unsafe { enc.setBytes_length_atIndex(ptr, bytes, slot) };
}

pub(crate) fn dispatch_indirect(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    buffer: &ProtocolObject<dyn MTLBuffer>,
    offset: usize,
    workgroup_size: [u32; 3],
) {
    let tg = MTLSize {
        width: workgroup_size[0] as usize,
        height: workgroup_size[1] as usize,
        depth: workgroup_size[2] as usize,
    };
    // SAFETY: shared validation verifies `buffer` has INDIRECT usage and 12 bytes at 4-byte aligned `offset`.
    unsafe {
        enc.dispatchThreadgroupsWithIndirectBuffer_indirectBufferOffset_threadsPerThreadgroup(
            buffer, offset, tg,
        )
    };
}

pub(crate) fn counted_commands(
    raw: &ProtocolObject<dyn MTLDevice>,
    capacity: u32,
    indexed: bool,
) -> Result<Obj<dyn MTLIndirectCommandBuffer>, String> {
    let desc = MTLIndirectCommandBufferDescriptor::new();
    desc.setCommandTypes(if indexed {
        MTLIndirectCommandType::DrawIndexed
    } else {
        MTLIndirectCommandType::Draw
    });
    desc.setInheritPipelineState(true);
    desc.setInheritBuffers(true);
    // SAFETY: positive validated capacity, inherited state, one GPU writer per command.
    let list = unsafe {
        raw.newIndirectCommandBufferWithDescriptor_maxCommandCount_options(
            &desc,
            capacity as usize,
            MTLResourceOptions::StorageModePrivate,
        )
    }
    .ok_or("Metal indirect command buffer allocation failed")?;
    Ok(list)
}

pub(crate) fn bind_counted(
    enc: &ProtocolObject<dyn MTLComputeCommandEncoder>,
    list: &ProtocolObject<dyn MTLIndirectCommandBuffer>,
) {
    // SAFETY: tier 2 CommandList contains the sole resource ID, retained
    // by the pass and declared writable before dispatch.
    enc.useResource_usage(ProtocolObject::from_ref(list), MTLResourceUsage::Write);
    compute_set_bytes(enc, 3, &[list.gpuResourceID()]);
}

pub(crate) fn execute_counted(
    enc: &Encoder,
    list: &ProtocolObject<dyn MTLIndirectCommandBuffer>,
    indices: Option<&ProtocolObject<dyn MTLBuffer>>,
    max: u32,
) {
    // SAFETY: the kernel resets every command in the executed prefix. Indexed draws
    // use bounded pointers into the declared index buffer.
    unsafe {
        if let Some(indices) = indices {
            enc.useResource_usage_stages(
                ProtocolObject::from_ref(indices),
                MTLResourceUsage::Read,
                MTLRenderStages::Vertex,
            );
        }
        enc.executeCommandsInBuffer_withRange(
            list,
            objc2_foundation::NSRange::new(0, max as usize),
        );
    }
}

pub(crate) fn start_compute_pipeline(
    device: &ProtocolObject<dyn MTLDevice>,
    function: &ProtocolObject<dyn MTLFunction>,
) -> mpsc::Receiver<Result<Obj<dyn MTLComputePipelineState>, String>> {
    let (send, receive) = mpsc::channel();
    let complete = block2::RcBlock::new(
        move |state: *mut ProtocolObject<dyn MTLComputePipelineState>,
              error: *mut objc2_foundation::NSError| {
            let result = native("complete compute pipeline", || {
                // SAFETY: Metal lends both nullable objects until the callback returns.
                unsafe { Retained::retain(state).ok_or_else(|| error_text(error.as_ref())) }
            })
            .and_then(|result| result);
            // A replaced shader or lost device drops the registration's receiver.
            let _ = send.send(result);
        },
    );
    // SAFETY: Metal copies the block and retains the registered function.
    // Only the channel sender crosses the callback boundary.
    unsafe {
        device.newComputePipelineStateWithFunction_completionHandler(
            function,
            block2::RcBlock::as_ptr(&complete),
        )
    };
    receive
}

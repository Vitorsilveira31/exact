//! A device generation uploads small immutable images with its first draw.
//! Larger sets share one cursor and a fixed amount of staging per submission.
use super::*;
use std::borrow::Cow;

pub(crate) const IMAGE_BYTES: usize = 2 << 20;

type Generate = dyn Fn(u32, usize, &mut Vec<u8>);
pub(crate) enum Pixels {
    Bytes(Cow<'static, [u8]>),
    Rows(Box<Generate>),
}

type WriteImage = fn(&mut Image, &mut Gpu, &mut Writer, &mut Cursor, usize) -> bool;

pub(crate) struct Image {
    pub binding: u32,
    pub size: [u32; 2],
    pub pixels: Pixels,
    pub levels: u32,
    pub texture: Option<Handle<Texture>>,
    pub write: WriteImage,
}

#[derive(Default)]
pub(crate) struct Cursor {
    pub slot: usize,
    image: usize,
    mip: u32,
    row: u32,
    offset: usize,
}

impl Image {
    /// The command uses a u32 range and the frame's Vec uses signed pointer offsets.
    pub fn fits(offset: usize, length: usize) -> bool {
        let limit = (u32::MAX as usize).min(isize::MAX as usize);
        offset.checked_add(length).is_some_and(|end| end <= limit)
    }

    fn len(&self) -> usize {
        match &self.pixels {
            Pixels::Bytes(bytes) => bytes.len(),
            Pixels::Rows(_) => (self.size[0] * 4 * self.size[1]) as usize,
        }
    }

    /// Registration selects the writer so single-level games omit mip commands.
    #[inline(always)]
    pub fn write<const MIPS: bool>(
        &mut self,
        gpu: &mut Gpu,
        w: &mut Writer,
        at: &mut Cursor,
        limit: usize,
        format: Format,
    ) -> bool {
        if !Self::fits(0, limit) {
            let [width, height] = self.size;
            if format == Format::R8Unorm {
                crate::refusal::r8_texture(self.binding, width, height, self.len());
            }
            if !MIPS {
                crate::refusal::texture(self.binding, width, height);
            }
            crate::refusal::mip_texture(self.binding, width, height, self.levels as usize);
        }
        while at.mip < self.levels {
            let [width, height] = if MIPS {
                self.size.map(|n| (n >> at.mip).max(1))
            } else {
                self.size
            };
            let pitch = width * format.bytes_per_pixel();
            let room = limit.saturating_sub(w.bytes.len()) / pitch as usize;
            let rows = (height - at.row).min(room as u32);
            if rows == 0 {
                return false;
            }
            if at.offset == 0 {
                let desc = TextureDesc {
                    size: extent(self.size),
                    format,
                    usage: TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST,
                    samples: SampleCount::One,
                    layers: 0,
                };
                self.texture = Some(gpu.create_texture::<MIPS>(w, desc, self.levels));
            }
            let texture = self.texture.unwrap();
            let length = rows * pitch;
            let offset = w.bytes.len() as u32;
            let end = at.offset + length as usize;
            match &self.pixels {
                Pixels::Bytes(bytes) => w.bytes.extend_from_slice(&bytes[at.offset..end]),
                Pixels::Rows(generate) => generate(at.row, length as usize, &mut w.bytes),
            }
            let region = Rect {
                x: 0,
                y: at.row,
                width,
                height: rows,
            };
            let bytes = ByteRange { offset, length };
            w.push(if MIPS && at.mip != 0 {
                Command::WriteTextureMip(texture, region, bytes, pitch, 0, at.mip)
            } else {
                Command::WriteTexture(texture, region, bytes, pitch, 0)
            });
            w.written += length as u64;
            at.row += rows;
            at.offset = end;
            if at.row != height {
                return false;
            }
            at.row = 0;
            at.mip += 1;
        }
        true
    }
}

impl Gpu {
    pub(crate) fn queue_images(&mut self, slots: &[Slot]) {
        if self.images.is_some() {
            return;
        }
        let mut room = IMAGE_BYTES;
        for slot in &slots[self.made.len()..] {
            for image in &slot.registered.textures {
                let Some(left) = room.checked_sub(image.len()) else {
                    self.images = Some(Box::new(Cursor {
                        slot: self.made.len(),
                        ..Default::default()
                    }));
                    return;
                };
                room = left;
            }
        }
    }

    pub(crate) fn write_images(&mut self, slots: &mut [Slot], w: &mut Writer) {
        let mut at = self.images.take().unwrap();
        'batch: while let Some(slot) = slots.get_mut(at.slot) {
            while let Some(image) = slot.registered.textures.get_mut(at.image) {
                if !(image.write)(image, self, w, &mut at, IMAGE_BYTES) {
                    break 'batch;
                }
                at.image += 1;
                at.mip = 0;
                at.offset = 0;
            }
            at.slot += 1;
            at.image = 0;
        }
        self.images = Some(at);
    }

    /// A view exposes every mip, so it must follow the last write on Metal.
    pub(super) fn immutable(
        &mut self,
        w: &mut Writer,
        image: &mut Image,
    ) -> (Handle<Texture>, Handle<TextureView>) {
        if self.images.is_none() {
            let limit = w.bytes.len().saturating_add(image.len());
            (image.write)(image, self, w, &mut Cursor::default(), limit);
        }
        let texture = image.texture.take().unwrap();
        (texture, self.full_view(w, texture))
    }
}

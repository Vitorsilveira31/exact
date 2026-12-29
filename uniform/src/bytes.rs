//! Memory for pictures.
use memmap2::MmapMut;
use std::ops::{Deref, DerefMut};

/// From how many bytes on they are in pages of their own.
const OWN: usize = 1 << 18;

/// The bytes of a picture. The system has the memory of a large one back as soon as it is dropped,
/// where an allocator can keep it as the program's own.
pub struct Bytes(Held);

enum Held {
    Small(Vec<u8>),
    Large(MmapMut),
}

impl Bytes {
    /// So many zeros.
    ///
    /// # Panics
    /// When there is no memory for them, as a vector does.
    pub fn zeros(count: usize) -> Self {
        Self(match count < OWN {
            true => Held::Small(vec![0; count]),
            false => Held::Large(MmapMut::map_anon(count).expect("memory for a picture")),
        })
    }
}

impl From<Vec<u8>> for Bytes {
    fn from(bytes: Vec<u8>) -> Self {
        Self(Held::Small(bytes))
    }
}

impl FromIterator<u8> for Bytes {
    fn from_iter<I: IntoIterator<Item = u8>>(bytes: I) -> Self {
        Vec::from_iter(bytes).into()
    }
}

impl Deref for Bytes {
    type Target = [u8];
    fn deref(&self) -> &[u8] {
        match &self.0 {
            Held::Small(bytes) => bytes,
            Held::Large(bytes) => bytes,
        }
    }
}

impl DerefMut for Bytes {
    fn deref_mut(&mut self) -> &mut [u8] {
        match &mut self.0 {
            Held::Small(bytes) => bytes,
            Held::Large(bytes) => bytes,
        }
    }
}

impl Clone for Bytes {
    fn clone(&self) -> Self {
        let mut to = Self::zeros(self.len());
        to.copy_from_slice(self);
        to
    }
}

impl PartialEq for Bytes {
    fn eq(&self, other: &Self) -> bool {
        **self == **other
    }
}

impl std::fmt::Debug for Bytes {
    fn fmt(&self, to: &mut std::fmt::Formatter) -> std::fmt::Result {
        write!(to, "{} bytes", self.len())
    }
}

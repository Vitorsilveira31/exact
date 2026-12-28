//! Send the painted ranges of each field to its editor (LLP 1114.007).

use crate::schemed_rows::{encode, Changes};
use exact_scene::FieldDecorations;
use std::borrow::Cow;

impl crate::Session {
    pub(crate) fn encode_decoration_tail(&mut self, buf: &mut Vec<u8>, changes: &Changes<'_>) {
        encode::<FieldDecorations>(
            buf,
            *b"DECO",
            &self.snapshot,
            &mut self.decoration_schemes,
            changes,
            |wire| Cow::Borrowed(wire),
        );
    }
}

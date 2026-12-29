//! How large the page draws each picture, for JPEGs that are reduced while they decode
//! (LLP 1271.003 D1).
use std::collections::HashMap;
use std::sync::{Arc, Mutex};

/// Sources are remembered up to this many, then forgotten together.
const MOST: usize = 4096;

#[derive(Default)]
struct Drawn {
    /// The largest box of the source, in device pixels.
    size: (u32, u32),
    /// The size that the page holds, while a larger box would get more pixels.
    held: Option<(u32, u32)>,
    /// The page has been woken to ask for them.
    woken: bool,
}

impl Drawn {
    fn wants(&self) -> bool {
        let less = |(w, h): (u32, u32)| w < self.size.0 || h < self.size.1;
        self.held.is_some_and(less)
    }
}

#[derive(Clone, Default)]
pub(crate) struct Detail(Arc<Mutex<HashMap<String, Drawn>>>);

impl Detail {
    /// The page draws `source` in a box of `size`. Whether the page has to be woken to ask
    /// for a larger picture.
    #[cfg(any(feature = "artwork", test))]
    pub(crate) fn drawn(&self, source: &str, size: (u32, u32)) -> bool {
        let mut all = self.0.lock().unwrap();
        if !all.contains_key(source) {
            if all.len() >= MOST {
                all.clear();
            }
            all.insert(source.to_owned(), Drawn::default());
        }
        let drawn = all.get_mut(source).unwrap();
        drawn.size = (drawn.size.0.max(size.0), drawn.size.1.max(size.1));
        drawn.wants() && !std::mem::replace(&mut drawn.woken, true)
    }

    /// The box to decode for, once the page has drawn it.
    pub(crate) fn cover(&self, source: &str) -> Option<(u32, u32)> {
        let all = self.0.lock().unwrap();
        all.get(source).map(|drawn| drawn.size)
    }

    /// Whether the page holds a picture of `source` that is too small for its box.
    pub(crate) fn wants(&self, source: &str) -> bool {
        self.0.lock().unwrap().get(source).is_some_and(Drawn::wants)
    }

    /// No page draws `source` again.
    pub(crate) fn forget(&self, source: &str) {
        self.0.lock().unwrap().remove(source);
    }

    /// The page now holds `size` pixels of `source`. `None` for all that it can get.
    pub(crate) fn holds(&self, source: &str, size: Option<(u32, u32)>) {
        let mut all = self.0.lock().unwrap();
        if let Some(size) = size {
            let drawn = all.entry(source.to_owned()).or_default();
            (drawn.held, drawn.woken) = (Some(size), false);
        } else if let Some(drawn) = all.get_mut(source) {
            drawn.held = None;
        }
    }
}

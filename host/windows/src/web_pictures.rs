//! Stills an app names by URL (LLP 1197 D1). Their workers are separate from the
//! data reads, so a page of pictures cannot fill the queue a source needs.
use crate::detail::Detail;
use crate::picture::{still, Codec, Shown};
use display::{reads::Reads, Pictures};
use std::collections::HashMap;
use std::sync::{Arc, Mutex, Weak};
use std::time::{Duration, Instant};

/// Decoded bytes kept for sources that leave the display and can return.
const KEPT: usize = 32 << 20;
const RETRY: Duration = Duration::from_secs(10);
/// What `error` gets for a picture that no decoder saw.
const UNREAD: &str = "error";

enum State {
    /// With the picture that the page shows until the larger one is here.
    Loading(Option<Shown>),
    /// Whether the page has yet to take it.
    Ready(Shown, bool),
    Failed(Arc<str>),
}

#[derive(Default)]
struct Kept(HashMap<String, (Instant, State)>);

impl Kept {
    /// Forget the oldest results above the budget. A request in flight stays, and so does
    /// the newest result, which alone can exceed it.
    fn trim(&mut self) {
        let cost = |url: &str, state: &State| match state {
            State::Ready(shown, _) => 256 + url.len() + shown.picture.pixels.len() * 4,
            _ => 256 + url.len(),
        };
        let mut total: usize = self.0.iter().map(|(url, (_, s))| cost(url, s)).sum();
        let newest = self.0.values().map(|(at, _)| *at).max();
        while total > KEPT {
            let settled = self
                .0
                .iter()
                .filter(|(_, (_, state))| !matches!(state, State::Loading(_)))
                .filter(|(_, (at, _))| Some(*at) != newest);
            let Some(url) = settled
                .min_by_key(|(_, (at, _))| *at)
                .map(|(u, _)| u.clone())
            else {
                return;
            };
            let (_, state) = self.0.remove(&url).unwrap();
            total -= cost(&url, &state);
        }
    }
}

/// What became of each request.
#[derive(Clone, Default)]
pub(crate) struct Web(Arc<Mutex<Kept>>);

impl Web {
    /// A picture's natural size, or its failure. `None` while it loads.
    #[cfg(feature = "artwork")]
    pub(crate) fn outcome(&self, url: &str) -> Option<Result<(f32, f32), Arc<str>>> {
        match &self.0.lock().unwrap().0.get(url)?.1 {
            State::Loading(shown) => Some(Ok(shown.as_ref()?.natural)),
            State::Ready(shown, _) => Some(Ok(shown.natural)),
            State::Failed(error) => Some(Err(error.clone())),
        }
    }
}

pub(crate) fn open(
    codec: Codec,
    detail: Detail,
    wake: Weak<impl Fn() + Send + Sync + 'static>,
) -> Result<(Pictures, Web), String> {
    let reads = Reads::open()?;
    let web = Web::default();
    let kept = web.0.clone();
    let ask = Box::new(move |url: &str| {
        let mut held = kept.lock().unwrap();
        match held.0.get_mut(url) {
            Some((_, State::Loading(_))) => return None,
            Some((at, State::Failed(_))) if at.elapsed() < RETRY => return None,
            Some((at, State::Ready(shown, new))) if *new || !detail.wants(url) => {
                (*at, *new) = (Instant::now(), false);
                detail.holds(url, shown.held);
                return Some(shown.picture.clone());
            }
            _ => (),
        }
        if !exact_linux_api::read_url(url) {
            held.0.insert(
                url.to_owned(),
                (Instant::now(), State::Failed(UNREAD.into())),
            );
            return None;
        }
        let again = matches!(held.0.get(url), Some((_, State::Failed(_))));
        let (kept, wake, key) = (kept.clone(), wake.clone(), url.to_owned());
        let (codec, detail) = (codec.clone(), detail.clone());
        let done = Box::new(move |bytes: Option<Vec<u8>>| {
            let still = |b: Vec<u8>| still(&b, false, &codec, detail.cover(&key));
            let state = match bytes.map(still) {
                None => State::Failed(UNREAD.into()),
                Some(Ok(shown)) => State::Ready(shown, true),
                Some(Err(error)) => {
                    if !again {
                        // What follows the address can be a secret.
                        let address = key.split(['?', '#']).next().unwrap_or_default();
                        eprintln!("Windows cannot show {address}: {error}");
                    }
                    State::Failed(error.into())
                }
            };
            {
                let mut kept = kept.lock().unwrap();
                let before = kept.0.remove(&key);
                if matches!(state, State::Failed(_)) {
                    // The page can hold a picture that is forgotten here.
                    detail.holds(&key, None);
                }
                let state = match (before, state) {
                    // The page keeps the picture that it has.
                    (Some((_, State::Loading(Some(mut shown)))), State::Failed(_)) => {
                        shown.held = None;
                        State::Ready(shown, false)
                    }
                    (_, state) => state,
                };
                kept.0.insert(key, (Instant::now(), state));
                kept.trim();
            }
            if let Some(wake) = wake.upgrade() {
                wake();
            }
        });
        // A full queue leaves no record, so the next finished picture asks again.
        if reads.picture(url.to_owned(), done) {
            let shown = match held.0.remove(url) {
                Some((_, State::Ready(shown, _))) => Some(shown),
                _ => None,
            };
            held.0
                .insert(url.to_owned(), (Instant::now(), State::Loading(shown)));
        }
        None
    });
    Ok((ask, web))
}

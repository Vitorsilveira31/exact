//! Stills an app names by URL (LLP 1197 D1). Their workers are separate from the
//! data reads, so a page of pictures cannot fill the queue a source needs.
use crate::detail::Detail;
use crate::picture::{still, Codec, File, Shown};
use display::reads::{Reads, SourcePictures};
use display::Pictures;
use exact_linux_api::SOURCE_PICTURE;
use std::collections::HashMap;
use std::sync::{Arc, Mutex, Weak};
use std::time::{Duration, Instant};

/// The bytes kept for sources that leave the display and can return, or can grow.
const KEPT: usize = 32 << 20;
/// How many pictures of declared sources decode at once.
const DECODES: usize = 4;
const RETRY: Duration = Duration::from_secs(10);
/// What `error` gets for a picture that no decoder saw.
const UNREAD: &str = "error";

enum State {
    /// With the picture that the page shows until the larger one is here.
    Loading(Option<Shown>),
    /// Whether the page has yet to take it, and the file while a larger box would get more
    /// pixels from it.
    Ready(Shown, bool, Option<Arc<Vec<u8>>>),
    Failed(Arc<str>),
}

#[derive(Default)]
struct Kept(HashMap<String, (Instant, State)>);

impl Kept {
    fn start(&mut self, url: &str, submit: impl FnOnce(Option<Arc<Vec<u8>>>) -> bool) {
        let file = match self.0.get(url) {
            Some((_, State::Ready(.., file))) => file.clone(),
            _ => None,
        };
        // Keep the file until a worker accepts it. A full queue or a failed spawn can retry.
        if submit(file) {
            let shown = match self.0.remove(url) {
                Some((_, State::Ready(shown, ..))) => Some(shown),
                _ => None,
            };
            self.0
                .insert(url.to_owned(), (Instant::now(), State::Loading(shown)));
        }
    }

    /// Make room for this result before inserting it. Discard older files first,
    /// then older results. A request in flight keeps its place.
    fn finish(&mut self, key: String, mut result: State) {
        let cost = |url: &str, state: &State| match state {
            State::Ready(shown, _, file) => {
                let file = file.as_ref().map_or(0, |file| file.len());
                256 + url.len() + shown.picture.pixels.len() * 4 + file
            }
            _ => 256 + url.len(),
        };
        let mut reserved = cost(&key, &result);
        let mut total = reserved;
        for (url, (_, state)) in &self.0 {
            let bytes = cost(url, state);
            total += bytes;
            if matches!(state, State::Loading(_)) {
                reserved += bytes;
            }
        }
        // Dropping older results cannot make a file this large fit.
        if reserved > KEPT {
            if let State::Ready(.., file) = &mut result {
                total -= file.take().map_or(0, |file| file.len());
            }
        }
        while total > KEPT {
            let files = self.0.values_mut().filter_map(|(at, state)| match state {
                State::Ready(.., file) => file.is_some().then_some((*at, file)),
                _ => None,
            });
            let Some((_, file)) = files.min_by_key(|(at, _)| *at) else {
                break;
            };
            total -= file.take().map_or(0, |file| file.len());
        }
        while total > KEPT {
            let settled = self
                .0
                .iter()
                .filter(|(_, (_, state))| !matches!(state, State::Loading(_)));
            let Some(url) = settled
                .min_by_key(|(_, (at, _))| *at)
                .map(|(u, _)| u.clone())
            else {
                break;
            };
            let (_, state) = self.0.remove(&url).unwrap();
            total -= cost(&url, &state);
        }
        self.0.insert(key, (Instant::now(), result));
    }
}

/// What became of each request.
#[derive(Clone, Default)]
pub(crate) struct Web(Arc<Mutex<Kept>>);

impl Web {
    /// How many decoded pictures it keeps.
    #[cfg(test)]
    pub(crate) fn kept(&self) -> usize {
        let held = self.0.lock().unwrap();
        let ready = |(_, state): &&(Instant, State)| matches!(state, State::Ready(..));
        held.0.values().filter(ready).count()
    }

    /// A picture's natural size, or its failure. `None` while it loads.
    #[cfg(feature = "artwork")]
    pub(crate) fn outcome(&self, url: &str) -> Option<Result<(f32, f32), Arc<str>>> {
        match &self.0.lock().unwrap().0.get(url)?.1 {
            State::Loading(shown) => Some(Ok(shown.as_ref()?.natural)),
            State::Ready(shown, ..) => Some(Ok(shown.natural)),
            State::Failed(error) => Some(Err(error.clone())),
        }
    }
}

pub(crate) fn open(
    codec: Codec,
    detail: Detail,
    sources: Option<Arc<SourcePictures>>,
    wake: Weak<impl Fn() + Send + Sync + 'static>,
) -> Result<(Pictures, Web), String> {
    let reads = Reads::open()?;
    let web = Web::default();
    let kept = web.0.clone();
    if let Some(sources) = &sources {
        let (kept, detail) = (kept.clone(), detail.clone());
        sources.forget_with(Box::new(move |source| {
            kept.lock().unwrap().0.remove(source);
            detail.forget(source);
        }));
        let codec = codec.clone();
        sources.decode_with(Box::new(move |bytes| {
            let decode = codec.0.lock().unwrap();
            decode(bytes, 1).map(|(_, width, height)| (width, height))
        }));
    }
    let decoding = Arc::new(());
    let ask = Box::new(move |url: &str| {
        let mut held = kept.lock().unwrap();
        match held.0.get_mut(url) {
            Some((_, State::Loading(_))) => return None,
            Some((at, State::Failed(_))) if at.elapsed() < RETRY => return None,
            Some((at, State::Ready(shown, new, _))) if *new || !detail.wants(url) => {
                (*at, *new) = (Instant::now(), false);
                detail.holds(url, shown.held);
                return Some(shown.picture.clone());
            }
            _ => (),
        }
        let answered = url.starts_with(SOURCE_PICTURE);
        let source_file = sources.as_ref().filter(|_| answered);
        let source_file = source_file.and_then(|sources| sources.get(url));
        // Above the limit it leaves no record, so the next finished picture asks again.
        if answered && (source_file.is_none() || Arc::strong_count(&decoding) > DECODES) {
            return None;
        }
        if !answered && !exact_linux_api::read_url(url) {
            held.0.insert(
                url.to_owned(),
                (Instant::now(), State::Failed(UNREAD.into())),
            );
            return None;
        }
        let again = matches!(held.0.get(url), Some((_, State::Failed(_))));
        let (kept, wake, key) = (kept.clone(), wake.clone(), url.to_owned());
        let (codec, detail) = (codec.clone(), detail.clone());
        let holder = sources.clone().filter(|_| answered);
        let turn = answered.then(|| decoding.clone());
        let kind = if answered {
            File::Answered
        } else {
            File::Named
        };
        let done = move |bytes: Option<Arc<Vec<u8>>>| {
            let decoded = bytes.map(|file| {
                let shown = still(&file, kind, &codec, detail.cover(&key))?;
                // The resource already holds the file that a source answered.
                let file = (shown.held.is_some() && !answered).then_some(file);
                Ok::<_, String>(State::Ready(shown, true, file))
            });
            let state = match decoded {
                None => State::Failed(UNREAD.into()),
                Some(Ok(ready)) => ready,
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
                // The resource can have let go of it meanwhile.
                if holder.is_none_or(|sources| sources.get(&key).is_some()) {
                    if matches!(state, State::Failed(_)) {
                        // The page can hold a picture that is forgotten here.
                        detail.holds(&key, None);
                    }
                    let state = match (before, state) {
                        // The page keeps the picture that it has.
                        (Some((_, State::Loading(Some(mut shown)))), State::Failed(_)) => {
                            shown.held = None;
                            State::Ready(shown, false, None)
                        }
                        (_, state) => state,
                    };
                    kept.finish(key, state);
                }
            }
            // The page then asks for the next picture, which takes this turn.
            drop(turn);
            if let Some(wake) = wake.upgrade() {
                wake();
            }
        };
        held.start(url, |file| match source_file.or(file) {
            Some(file) => std::thread::Builder::new()
                .name("exact-picture".into())
                .spawn(move || done(Some(file)))
                .is_ok(),
            None => reads.picture(
                url.to_owned(),
                Box::new(move |bytes| {
                    done(bytes.map(|mut file| {
                        file.shrink_to_fit();
                        Arc::new(file)
                    }))
                }),
            ),
        });
        None
    });
    Ok((ask, web))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn ready(height: u32, mib: usize) -> State {
        let picture = display::Picture {
            width: 1024,
            height,
            pixels: vec![0; 1024 * height as usize],
        };
        let held = (mib != 0).then_some((1024, height));
        let shown = Shown {
            picture,
            natural: (4096., 4. * height as f32),
            held,
        };
        State::Ready(shown, true, held.map(|_| vec![0; mib << 20].into()))
    }

    #[test]
    fn a_reduced_photo_keeps_its_file_if_the_pair_fits() {
        for (mib, fits) in [(30, false), (20, true)] {
            let mut cache = Kept::default();
            cache.finish("older".into(), ready(3584, 0));
            cache.finish("photo".into(), ready(768, mib));
            let State::Ready(_, _, file) = &cache.0["photo"].1 else {
                panic!()
            };
            assert_eq!(file.is_some(), fits, "{mib} MiB file and 3 MiB of pixels");
            assert_eq!(cache.0.contains_key("older"), !fits);
        }
    }

    #[test]
    fn a_worker_that_cannot_start_leaves_the_file_for_another_try() {
        let mut cache = Kept::default();
        cache.finish("photo".into(), ready(768, 1));
        for started in [false, true] {
            cache.start("photo", |file| {
                assert_eq!(file.unwrap().len(), 1 << 20);
                started
            });
        }
        assert!(matches!(cache.0["photo"].1, State::Loading(Some(_))));
    }
}

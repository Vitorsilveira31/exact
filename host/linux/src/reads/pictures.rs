//! The pictures that declared sources answer (LLP 1162.003). Each stays in memory while a
//! resource holds it.
use super::{allow, failure, refused, response, Response};
use crate::HttpAnswer;
use exact_core_engine::{Capability, Picture};
use exact_engine_api::{FailureKind, Reply, Work};
use exact_linux_api::SOURCE_PICTURE;
use std::collections::HashMap;
use std::io::Read;
use std::sync::{mpsc, Arc, Mutex, PoisonError};

const MOST: usize = 16 << 20;
const WORKERS: usize = 4;

struct Fetch {
    url: String,
    headers: Vec<(String, String)>,
    answer: HttpAnswer,
}

type Forget = Box<dyn Fn(&str) + Send>;

/// Decodes a HEIC or AVIF still and gives its upright size.
type Codec = Box<dyn Fn(&[u8]) -> Result<(u32, u32), String> + Send>;

#[derive(Default)]
struct Held {
    last: u64,
    files: HashMap<String, Arc<Vec<u8>>>,
}

#[derive(Default)]
struct Store {
    held: Mutex<Held>,
    forget: Mutex<Option<Forget>>,
    /// One worker at a time decodes with it, because a codec holds the whole photo.
    codec: Mutex<Option<Codec>>,
}

impl Store {
    /// Keep the bytes until the resource lets go of `picture`, and answer with its `Image`.
    fn keep(self: &Arc<Self>, picture: &Picture, bytes: Vec<u8>) -> Reply {
        let (width, height) = match self.size(&bytes) {
            Ok(size) => size,
            Err(error) => {
                eprintln!("A source answered no picture that can be shown: {error}");
                return Reply::Failed {
                    kind: FailureKind::Decode,
                    message: "the reply is no picture".into(),
                };
            }
        };
        let key = {
            let mut held = self.held.lock().unwrap();
            held.last += 1;
            let key = format!("{SOURCE_PICTURE}{}", held.last);
            held.files.insert(key.clone(), bytes.into());
            key
        };
        let body = format!(r#"{{"src":"{key}","width":{width},"height":{height}}}"#);
        let store = Arc::downgrade(self);
        picture.on_release(move || {
            if let Some(store) = store.upgrade() {
                store.release(&key);
            }
        });
        Reply::Response {
            status: 200,
            headers: Vec::new(),
            body: body.into_bytes(),
        }
    }

    /// The upright size of a picture that decodes to its end with the decoder that will show it.
    fn size(&self, bytes: &[u8]) -> Result<(u32, u32), String> {
        if !exact_linux_api::heif(bytes) {
            // A box of one pixel has a large JPEG reduced the most.
            return exact_linux_api::own_still(bytes, (1, 1)).map(|still| still.natural);
        }
        exact_linux_api::heif_fits(bytes)?;
        let codec = self.codec.lock().unwrap_or_else(PoisonError::into_inner);
        codec.as_ref().ok_or("this host has no codec for it")?(bytes)
    }

    fn release(&self, key: &str) {
        self.held.lock().unwrap().files.remove(key);
        if let Some(forget) = &*self.forget.lock().unwrap() {
            forget(key);
        }
    }
}

/// A page of pictures waits in a queue of its own, so it cannot fill the one of the data reads.
pub struct SourcePictures {
    store: Arc<Store>,
    agent: ureq::Agent,
    queue: Mutex<Option<mpsc::Sender<Fetch>>>,
}

impl SourcePictures {
    pub(super) fn new(agent: ureq::Agent) -> Self {
        let pictures = Self {
            store: Arc::default(),
            agent,
            queue: Mutex::default(),
        };
        #[cfg(all(target_os = "linux", feature = "reads"))]
        pictures.decode_with(Box::new(crate::desktop::heif_size));
        pictures
    }

    /// Read HEIC and AVIF with the `codec` of the computer. Without one they are no pictures.
    pub fn decode_with(&self, codec: Codec) {
        *self.store.codec.lock().unwrap() = Some(codec);
    }

    /// The file at an address that a resource still holds.
    pub fn get(&self, source: &str) -> Option<Arc<Vec<u8>>> {
        self.store.held.lock().unwrap().files.get(source).cloned()
    }

    /// How many pictures the resources hold.
    pub fn count(&self) -> usize {
        self.store.held.lock().unwrap().files.len()
    }

    /// Call `forget` with the address of each picture that a resource lets go of.
    pub fn forget_with(&self, forget: Forget) {
        *self.store.forget.lock().unwrap() = Some(forget);
    }

    pub(super) fn submit(&self, work: &Work<Capability>, answer: HttpAnswer) {
        if !sendable(work) {
            return answer.give(refused("a picture needs a GET to its declared address"));
        }
        let fetch = Fetch {
            url: work.url.clone(),
            headers: work.headers.clone(),
            answer,
        };
        let mut queue = self.queue.lock().unwrap();
        if queue.is_none() {
            match self.open() {
                Ok(opened) => *queue = Some(opened),
                Err(_) => return fetch.answer.give(refused("no thread for the picture")),
            }
        }
        // The workers end only when this sender does. A dropped answer fails its request.
        let _ = queue.as_ref().unwrap().send(fetch);
    }

    fn open(&self) -> std::io::Result<mpsc::Sender<Fetch>> {
        let (send, receive) = mpsc::channel::<Fetch>();
        let receive = Arc::new(Mutex::new(receive));
        for _ in 0..WORKERS {
            let (receive, agent, store) = (receive.clone(), self.agent.clone(), self.store.clone());
            std::thread::Builder::new()
                .name("exact-picture".into())
                .spawn(move || loop {
                    let next = receive.lock().unwrap().recv();
                    let Ok(fetch) = next else { break };
                    // The row can have left before its turn came.
                    if !fetch.answer.closed() {
                        let reply = store.fetch(&agent, &fetch).unwrap_or_else(failure);
                        fetch.answer.give(reply);
                    }
                })?;
        }
        Ok(send)
    }
}

impl Store {
    fn fetch(self: &Arc<Self>, agent: &ureq::Agent, fetch: &Fetch) -> Result<Reply, ureq::Error> {
        let mut request = allow(agent.get(&fetch.url), fetch.answer.limit);
        for (name, value) in &fetch.headers {
            request = request.header(name, value);
        }
        let reply = request.call()?;
        if !reply.status().is_success() {
            return response(reply);
        }
        let Some(picture) = fetch.answer.picture() else {
            return Ok(refused("the request wants no picture"));
        };
        Ok(match body(reply, &fetch.answer)? {
            Some(bytes) => self.keep(picture, bytes),
            None => refused("the picture is larger than 16 MiB"),
        })
    }
}

/// The body, or `None` above the limit. It stops once nobody wants the picture.
fn body(mut reply: Response, answer: &HttpAnswer) -> Result<Option<Vec<u8>>, ureq::Error> {
    let most = MOST as u64 + 1;
    let mut reader = reply
        .body_mut()
        .with_config()
        .limit(most + 1)
        .reader()
        .take(most);
    let mut bytes = Vec::new();
    while !answer.closed() {
        if (&mut reader).take(64 << 10).read_to_end(&mut bytes)? == 0 {
            break;
        }
    }
    Ok(Some(bytes).filter(|bytes| bytes.len() <= MOST))
}

/// Admission checked the plan. A parameter can still have made another address.
pub(crate) fn sendable(work: &Work<Capability>) -> bool {
    work.method == "GET" && work.body.is_empty() && exact_linux_api::read_url(&work.url)
}

#[cfg(test)]
pub(crate) mod tests;

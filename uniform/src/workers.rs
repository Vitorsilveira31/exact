//! Threads that decode and resample pictures.
use crate::{Picture, RasterKey};
use std::{
    collections::{HashMap, HashSet},
    sync::{Arc, Mutex, mpsc},
};

const THREADS: usize = 4;

/// A picture as a host keeps it.
pub trait Encoded: Send + Sync + 'static {
    fn decode(&self) -> Picture;
}

/// The pictures of a view, and the threads that resample them for its page.
pub struct Workers<E> {
    pictures: HashMap<u32, Arc<E>>,
    ask: mpsc::Sender<(RasterKey, Arc<E>)>,
    done: mpsc::Receiver<(RasterKey, Vec<u8>)>,
    asked: HashSet<RasterKey>,
}

impl<E: Encoded> Workers<E> {
    /// Each thread calls `begin` first.
    pub fn start(begin: fn()) -> Self {
        let (ask, asks) = mpsc::channel::<(RasterKey, Arc<E>)>();
        let (give, done) = mpsc::channel();
        let asks = Arc::new(Mutex::new(asks));
        for _ in 0..THREADS {
            let (asks, give) = (asks.clone(), give.clone());
            // A thread ends with the view, which holds the other ends of its channels.
            let thread = std::thread::Builder::new().name("uniform picture".into());
            let run = move || {
                begin();
                loop {
                    let asked = asks.lock().unwrap().recv();
                    let Ok((key, picture)) = asked else { return };
                    if give.send((key, key.resample(&picture.decode()))).is_err() {
                        return;
                    }
                }
            };
            thread.spawn(run).expect("a thread for pictures");
        }
        Self {
            pictures: HashMap::new(),
            ask,
            done,
            asked: HashSet::new(),
        }
    }

    pub fn insert(&mut self, number: u32, picture: E) {
        self.pictures.insert(number, Arc::new(picture));
    }

    pub fn remove(&mut self, number: u32) {
        self.pictures.remove(&number);
    }

    pub fn ask(&mut self, wanted: Vec<RasterKey>) {
        for key in wanted {
            if let Some(picture) = self.pictures.get(&key.picture)
                && self.asked.insert(key)
            {
                self.ask.send((key, picture.clone())).unwrap();
            }
        }
    }

    /// Gives what is done since the last call.
    pub fn give(&mut self, mut to: impl FnMut(RasterKey, Vec<u8>)) {
        for (key, pixels) in self.done.try_iter() {
            self.asked.remove(&key);
            to(key, pixels);
        }
    }
}

//! Threads that decode and resample pictures.
use crate::{Bytes, Picture, QuickMap, QuickSet, RasterKey};
use std::sync::{Arc, Mutex, mpsc};

const THREADS: usize = 4;

/// A picture as a host keeps it.
pub trait Encoded: Send + Sync + 'static {
    fn decode(&self) -> Picture;

    /// What a box shows of it.
    fn raster(&self, key: &RasterKey) -> Bytes {
        key.resample(&self.decode())
    }
}

/// The pictures of a view, and the threads that resample them for its page.
pub struct Workers<E> {
    pictures: QuickMap<u32, Arc<E>>,
    ask: mpsc::Sender<(RasterKey, Arc<E>)>,
    done: mpsc::Receiver<(RasterKey, Bytes)>,
    asked: QuickSet<RasterKey>,
    /// The numbers of the pictures that something was made of.
    made: QuickSet<u32>,
    /// Those that were asked for and are not here, each with whether the host was told.
    missing: QuickMap<u32, bool>,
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
                    if give.send((key, picture.raster(&key))).is_err() {
                        return;
                    }
                }
            };
            thread.spawn(run).expect("a thread for pictures");
        }
        Self {
            pictures: QuickMap::default(),
            ask,
            done,
            asked: QuickSet::default(),
            made: QuickSet::default(),
            missing: QuickMap::default(),
        }
    }

    pub fn insert(&mut self, number: u32, picture: E) {
        self.missing.remove(&number);
        self.pictures.insert(number, Arc::new(picture));
    }

    pub fn remove(&mut self, number: u32) {
        self.pictures.remove(&number);
        self.made.remove(&number);
        self.missing.remove(&number);
    }

    /// Whether the threads can make this, as they have its picture.
    pub fn has(&self, key: &RasterKey) -> bool {
        self.pictures.contains_key(&key.picture)
    }

    pub fn ask(&mut self, wanted: Vec<RasterKey>) {
        for key in wanted {
            let Some(picture) = self.pictures.get(&key.picture) else {
                self.missing.entry(key.picture).or_default();
                continue;
            };
            if self.asked.insert(key) {
                self.ask.send((key, picture.clone())).unwrap();
            }
        }
    }

    /// Lets go of a picture that the threads are done with, of those that `can` says yes to, and gives
    /// its number. [`Self::missing`] tells when it is wanted again.
    pub fn let_go(&mut self, can: impl Fn(&u32) -> bool) -> Option<u32> {
        let asked: QuickSet<u32> = self.asked.iter().map(|key| key.picture).collect();
        let done = |number: &&u32| can(number) && !asked.contains(number);
        let number = *self.made.iter().find(done)?;
        self.made.remove(&number);
        self.pictures.remove(&number);
        Some(number)
    }

    /// Whether a picture was asked for and is not here.
    pub fn waits(&self, number: u32) -> bool {
        self.missing.contains_key(&number)
    }

    /// Whether [`Self::missing`] has something to tell.
    pub fn misses(&self) -> bool {
        self.missing.values().any(|told| !told)
    }

    /// Gives the number of a picture that was asked for and is not here, once until it is.
    pub fn missing(&mut self) -> Option<u32> {
        let (number, told) = self.missing.iter_mut().find(|(_, told)| !**told)?;
        *told = true;
        Some(*number)
    }

    /// Gives what is done since the last call. The next call gives what is left after `most` bytes.
    pub fn give(&mut self, most: usize, mut to: impl FnMut(RasterKey, Bytes)) {
        let mut given = 0;
        while given < most
            && let Ok((key, pixels)) = self.done.try_recv()
        {
            given += pixels.len();
            self.asked.remove(&key);
            if self.has(&key) {
                self.made.insert(key.picture);
            }
            to(key, pixels);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{Shape, picture::Fit};

    struct Grey;

    impl Encoded for Grey {
        fn decode(&self) -> Picture {
            Picture {
                size: [2, 2],
                pixels: vec![128; 16].into(),
            }
        }
    }

    fn key(picture: u32, side: f32) -> RasterKey {
        let shape = Shape {
            edges: [0., 0., side, side],
            ..Default::default()
        };
        RasterKey::new(picture, [2, 2], Fit::Fill, &shape, 1.)
    }

    /// Asks for `keys`, and gives those that are made.
    fn make(workers: &mut Workers<Grey>, keys: &[RasterKey]) -> QuickSet<RasterKey> {
        workers.ask(keys.to_vec());
        let mut made = QuickSet::default();
        while !workers.asked.is_empty() {
            let before = made.len();
            workers.give(1, |key, _| {
                made.insert(key);
            });
            assert!(made.len() <= before + 1);
        }
        made
    }

    #[test]
    fn a_picture_is_let_go_once_all_is_made_and_is_missing_when_it_is_wanted_again() {
        let mut workers = Workers::start(|| ());
        for number in 1..4 {
            workers.insert(number, Grey);
        }
        assert_eq!(workers.let_go(|_| true), None, "nothing was made");
        assert_eq!(make(&mut workers, &[key(1, 4.), key(2, 4.)]).len(), 2);
        // The host cannot give the second one again.
        let can = |number: &u32| *number != 2;
        assert_eq!(workers.let_go(can), Some(1));
        assert_eq!(workers.let_go(can), None);
        assert!(!workers.misses());

        assert_eq!(
            make(&mut workers, &[key(1, 8.), key(2, 8.)]),
            QuickSet::from_iter([key(2, 8.)])
        );
        assert!(workers.misses() && workers.waits(1));
        assert_eq!(workers.missing(), Some(1));
        workers.ask(vec![key(1, 8.)]);
        assert_eq!(workers.missing(), None, "the host was told");

        workers.insert(1, Grey);
        assert!(!workers.waits(1));
        assert_eq!(make(&mut workers, &[key(1, 8.)]).len(), 1);
        workers.remove(1);
        assert_eq!(workers.let_go(can), None, "the scene has it no more");
    }

    #[test]
    fn a_picture_that_a_thread_still_reads_is_not_let_go() {
        let mut workers = Workers::start(|| ());
        workers.insert(1, Grey);
        make(&mut workers, &[key(1, 4.)]);
        workers.ask(vec![key(1, 8.)]);
        assert_eq!(workers.let_go(|_| true), None);
        make(&mut workers, &[]);
        assert_eq!(workers.let_go(|_| true), Some(1));
    }
}

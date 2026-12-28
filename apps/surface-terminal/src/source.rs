//! Stands in for a terminal's connection: a thread that writes lines and gives titles.
use exact_gpu_surface::Waker;
use std::collections::VecDeque;
use std::sync::mpsc::{Receiver, RecvTimeoutError, Sender, channel};
use std::sync::{Arc, Mutex};
use std::time::Duration;

/// How many lines a terminal keeps. The oldest goes when another comes.
pub const KEPT: usize = 10_000;
/// The time from one line to the next, once the first [`KEPT`] are there.
pub const PACE: Duration = Duration::from_millis(100);

#[derive(Default)]
pub struct Log {
    lines: VecDeque<String>,
    /// How many lines have come, with those that are gone.
    pub count: usize,
}
impl Log {
    /// The line with this number, counted from 0, while it is kept.
    pub fn line(&self, number: usize) -> Option<&str> {
        let place = number.checked_sub(self.first())?;
        self.lines.get(place).map(String::as_str)
    }
    /// The number of the oldest line that is kept.
    pub fn first(&self) -> usize {
        self.count - self.lines.len()
    }
    pub fn add(&mut self, line: String) {
        if self.lines.len() == KEPT {
            self.lines.pop_front();
        }
        self.lines.push_back(line);
        self.count += 1;
    }
}

/// The surface's end. The thread stops when it is dropped.
pub struct Source {
    pub log: Arc<Mutex<Log>>,
    writes: Sender<Option<String>>,
}
impl Source {
    pub fn new(waker: Waker) -> Self {
        let (writes, orders) = channel();
        let log = Arc::<Mutex<Log>>::default();
        let kept = log.clone();
        std::thread::spawn(move || read(&orders, &kept, &waker));
        Self { log, writes }
    }
    /// Goes on under this name, or rests.
    pub fn write(&self, name: Option<String>) {
        // The thread is there as long as this end is.
        let _ = self.writes.send(name);
    }
}

fn read(orders: &Receiver<Option<String>>, log: &Mutex<Log>, waker: &Waker) {
    let mut name: Option<String> = None;
    loop {
        let order = match name {
            Some(_) => orders.recv_timeout(PACE),
            None => orders.recv().map_err(RecvTimeoutError::from),
        };
        match (order, &name) {
            (Ok(next), _) => name = next,
            (Err(RecvTimeoutError::Timeout), Some(name)) => {
                let mut log = log.lock().unwrap();
                let first = log.count;
                let end = (first + 1).max(KEPT);
                (first..end).for_each(|number| log.add(line(number)));
                drop(log);
                // Two wakes before a frame ask for one, and a message asks for none.
                waker.wake();
                if end.is_multiple_of(100) {
                    // A title that finds the queue full gives way to the next one.
                    let _ = waker.send(format!("{name}: {end} lines"));
                }
            }
            _ => return,
        }
    }
}

fn line(number: usize) -> String {
    const ASKED: [&str; 5] = [
        "GET /",
        "GET /feed?page=2",
        "POST /messages",
        "GET /images/café.png",
        "PUT /profile",
    ];
    let time = number / 10;
    let [hours, minutes, seconds] = [time / 3600 % 24, time / 60 % 60, time % 60];
    // Any number that looks as if it had no order.
    let mixed = number.wrapping_mul(2_654_435_761) >> 7;
    let (asked, status) = (
        ASKED[mixed % 5],
        if mixed.is_multiple_of(23) { 500 } else { 200 },
    );
    let took = 3 + mixed % 180;
    format!("{hours:02}:{minutes:02}:{seconds:02} {status} {asked:<22} {took:>4} ms  #{number}")
}

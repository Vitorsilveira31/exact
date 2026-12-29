//! The thread that runs an app's Rust provider (LLP 1172.008.003 D3). The build compiles this
//! file into the provider's own crate, whose lock belongs to the app, so it uses only `std`.
#![allow(unexpected_cfgs)]
#[cfg(exact_streams)]
include!("reader.rs");

use super::{
    json,
    module::{self, Context, Module, Service},
};
use std::{
    collections::BTreeMap,
    ffi::c_void,
    path::{Path, PathBuf},
    sync::{
        atomic::{AtomicBool, Ordering},
        mpsc::{channel, Receiver, Sender},
        Arc, Mutex, MutexGuard, PoisonError,
    },
    thread,
};

pub const ANSWERED: u32 = 0;
pub const REFUSED: u32 = 1;

pub type Answer = unsafe extern "C" fn(*mut c_void, u32, *const u8, usize);

/// Swift's end of one call. It gets one answer, even when the call never runs.
pub struct Reply {
    #[cfg(exact_streams)]
    stream: Option<Arc<Output>>,
    owner: *mut c_void,
    answer: Option<Answer>,
}

// SAFETY: Swift passes an owned object and a function that any thread may call.
unsafe impl Send for Reply {}

impl Reply {
    /// # Safety
    /// `answer` must accept `owner` once, on any thread.
    pub unsafe fn new(owner: *mut c_void, answer: Answer) -> Self {
        Self {
            #[cfg(exact_streams)]
            stream: None,
            owner,
            answer: Some(answer),
        }
    }

    fn send(&mut self, status: u32, text: &str) {
        #[cfg(exact_streams)]
        if let Some(output) = self.stream.take() {
            if status == REFUSED {
                *output
                    .failure
                    .lock()
                    .unwrap_or_else(PoisonError::into_inner) = Some(text.to_owned());
                output.line.close();
            }
            return;
        }
        if let Some(answer) = self.answer.take() {
            // SAFETY: `new` promised both, and `take` makes this the only call.
            unsafe { answer(self.owner, status, text.as_ptr(), text.len()) }
        }
    }
}

impl Drop for Reply {
    fn drop(&mut self) {
        self.send(REFUSED, "provider retired");
    }
}

struct Job {
    ticket: u64,
    cancelled: Arc<AtomicBool>,
    operation: String,
    fields: String,
    reply: Reply,
}

/// The calls that have no answer yet, by ticket.
type Calls = Mutex<BTreeMap<u64, Arc<AtomicBool>>>;

fn lock(calls: &Calls) -> MutexGuard<'_, BTreeMap<u64, Arc<AtomicBool>>> {
    calls.lock().unwrap_or_else(PoisonError::into_inner)
}

/// One session's provider, on a thread of its own. When this is dropped, the thread finishes the
/// calls that it has, drops the provider and ends.
pub struct Worker {
    jobs: Sender<Job>,
    calls: Arc<Calls>,
}

impl Worker {
    /// Start the thread. The first call makes the provider itself.
    pub fn open<P: Service + Default>(data_dir: PathBuf) -> Self {
        let (jobs, queue) = channel();
        let calls = Arc::<Calls>::default();
        let answered = calls.clone();
        // Without a thread the queue has no reader, which refuses each call.
        let _ = thread::Builder::new()
            .name("module".into())
            .spawn(move || run::<P>(queue, &data_dir, &answered));
        Self { jobs, calls }
    }

    /// Run one operation after those before it. `ticket` names the call to `cancel`.
    pub fn call(&self, ticket: u64, operation: String, fields: String, reply: Reply) {
        let cancelled = Arc::new(AtomicBool::new(false));
        let mut calls = lock(&self.calls);
        let sent = self.jobs.send(Job {
            ticket,
            cancelled: cancelled.clone(),
            operation,
            fields,
            reply,
        });
        if sent.is_ok() {
            calls.insert(ticket, cancelled);
        }
        // The queue gives the call back if the thread did not start. Dropping it answers, which
        // runs Swift, so release the lock first.
        drop(calls);
        drop(sent);
    }

    /// Tell a running call to stop, and refuse one that waits when its turn comes.
    pub fn cancel(&self, ticket: u64) {
        if let Some(cancelled) = lock(&self.calls).get(&ticket) {
            cancelled.store(true, Ordering::Release);
        }
    }
}

fn finish(calls: &Calls, ticket: u64, mut reply: Reply, result: Result<module::Json, String>) {
    let result = result.and_then(|value| json::write(&value));
    lock(calls).remove(&ticket);
    match result {
        Ok(text) => reply.send(ANSWERED, &text),
        Err(reason) => reply.send(REFUSED, &reason),
    }
}

struct Pending {
    ticket: u64,
    calls: Arc<Calls>,
    cancelled: Arc<AtomicBool>,
    reply: Reply,
}

impl module::Program for Mutex<Option<Pending>> {
    fn reply(&self) -> Result<Box<dyn module::later::Reply>, String> {
        let mut slot = self.lock().unwrap_or_else(PoisonError::into_inner);
        Ok(Box::new(
            slot.take().ok_or("this call has no later answer to give")?,
        ))
    }
}

impl module::later::Reply for Pending {
    fn cancelled(&self) -> bool {
        self.cancelled.load(Ordering::Acquire)
    }

    fn give(self: Box<Self>, result: Result<module::Json, String>) {
        finish(&self.calls, self.ticket, self.reply, result);
    }
}

fn run<P: Service + Default>(queue: Receiver<Job>, data_dir: &Path, calls: &Arc<Calls>) {
    let mut module = Module::<P>::default();
    for job in queue {
        let context = Context::new(data_dir, &job.cancelled);
        #[cfg(exact_streams)]
        let context = {
            let mut context = context;
            if let Some(output) = &job.reply.stream {
                context.output = Some(output.clone());
            }
            context
        };
        let mut call =
            |context: &Context| module.call(context, &job.operation, json::read(&job.fields));
        let (reply, result) = if cfg!(target_os = "macos") {
            let slot = Mutex::new(Some(Pending {
                ticket: job.ticket,
                calls: calls.clone(),
                cancelled: job.cancelled.clone(),
                reply: job.reply,
            }));
            let result = call(&context.in_program(&slot));
            // A deferred call owns the reply and keeps the ticket live for cancellation.
            let Some(pending) = slot.into_inner().unwrap_or_else(PoisonError::into_inner) else {
                continue;
            };
            (pending.reply, result)
        } else {
            (job.reply, call(&context))
        };
        finish(calls, job.ticket, reply, result);
    }
}

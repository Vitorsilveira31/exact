//! The declared streams of an account's window (LLP 1016.000 D11).
use super::*;
use crate::answer::{Mail, Mailbox};
use crate::event_streams::{Connections, Heard};
use exact_auth_door::Unopened;
use exact_core_engine::StreamCommand;
use std::collections::VecDeque;

pub(super) struct Streams {
    pub rows: String,
    live: Option<Live>,
}

/// The connections of one login. A retired login takes its mailbox with it, so what an old
/// connection still reports reaches no other engine, whose connections have the same numbers.
struct Live {
    generation: u64,
    connections: Connections,
    mailbox: Arc<Mailbox>,
    /// What the engine asked while another process held the credential store.
    waiting: VecDeque<StreamCommand>,
}

impl Streams {
    pub fn new(rows: String) -> Option<Box<Self>> {
        (!rows.is_empty()).then(|| Box::new(Self { rows, live: None }))
    }

    /// Give the shown engine what its connections report.
    pub fn hear<B: LeasedBackend + 'static>(&mut self, door: &mut AccountDoor<'_, B>) {
        let generation = door.generation();
        self.live.take_if(|live| live.generation != generation);
        let (Some(live), Some(engine)) = (&self.live, door.engine()) else {
            return;
        };
        for mail in live.mailbox.take(true) {
            if let Mail::Streamed(id, heard) = mail {
                live.connections.hear(&heard, |input, now| {
                    engine.stream_input(id, input, now);
                });
            }
        }
    }

    /// Do what the shown engine asks of its connections. Call once the door has its requests.
    pub fn run<B: LeasedBackend + 'static>(
        &mut self,
        door: &mut AccountDoor<'_, B>,
        input: &Sender<Action>,
    ) {
        let generation = door.generation();
        self.live.take_if(|live| live.generation != generation);
        let Some(engine) = door.engine() else {
            return;
        };
        // The engine stops a retired stream when it hands out the cancelled work.
        let _ = engine.take_cancelled();
        let asked = engine.take_stream_commands();
        if asked.is_empty() && self.live.is_none() {
            return;
        }
        let live = self.live.get_or_insert_with(|| {
            let mailbox = Arc::new(Mailbox::default());
            let input = input.clone();
            mailbox.wake_with(Box::new(move || {
                let _ = input.send(Action::Wake);
            }));
            Live {
                generation,
                connections: Connections::new(|_| {}),
                mailbox,
                waiting: VecDeque::new(),
            }
        });
        // A stop must reach a queued start before the store can release its credential.
        for command in asked {
            if let StreamCommand::Stop(id) = command {
                live.waiting.retain(|queued| {
                    !matches!(queued, StreamCommand::Start { id: waiting, .. } if *waiting == id)
                });
                live.connections.run(command, &live.mailbox);
            } else {
                live.waiting.push_back(command);
            }
        }
        while let Some(command) = live.waiting.pop_front() {
            let StreamCommand::Start {
                id,
                url,
                headers,
                idle_ms,
                wait_ms,
            } = &command
            else {
                live.connections.run(command, &live.mailbox);
                continue;
            };
            let opened = door.open_stream(generation, url, headers.clone(), |headers| {
                let filled = StreamCommand::Start {
                    id: *id,
                    url: url.clone(),
                    headers,
                    idle_ms: *idle_ms,
                    wait_ms: *wait_ms,
                };
                live.connections.run(filled, &live.mailbox);
            });
            match opened {
                Ok(()) => {}
                Err(Unopened::Refused(why)) => {
                    live.mailbox.put(Mail::Streamed(*id, Heard::Failed(why)));
                }
                Err(Unopened::Busy) => {
                    live.waiting.push_front(command);
                    return;
                }
                Err(Unopened::Retired) => {
                    self.live = None;
                    return;
                }
            }
        }
    }
}

#[test]
fn a_stop_cancels_a_start_waiting_for_the_store() {
    use crate::desktop::screen::tests::facts;
    let source = facts::with_viewport(fixture::NOTES, "Notes").replace(
        "whoAmI() when account.state == \"signed-in\"",
        "whoAmI() when !seen.fullscreen",
    );
    let fixture = fixture::notebook(&source).unwrap();
    let store = SharedStore::new(exact_secrets::OAuthMemoryStore::new());
    let rows = "profile home - - 60000 0 0";
    let font = facts::font();
    let window = WindowState {
        size: (540, 480),
        facts: WindowFacts::default(),
    };
    let opener = opener(font, Rc::new(Cell::new(window)), rows.into());
    let mut door = AccountDoor::open(fixture.config, &store, opener, Arc::new(|| {})).unwrap();
    let mut streams = Streams::new(rows.into()).unwrap();
    let (input, _events) = mpsc::channel();
    // The store becomes busy between taking the work and filling the header.
    assert!(door.take_outbound().requests.is_empty());
    let held = store.lease().unwrap();
    streams.run(&mut door, &input);
    assert!(matches!(
        streams.live.as_ref().unwrap().waiting.front(),
        Some(StreamCommand::Start { .. })
    ));
    WindowFacts {
        full: true,
        ..Default::default()
    }
    .tell(door.engine().unwrap());
    assert!(door.take_outbound().requests.is_empty());
    streams.run(&mut door, &input);
    assert!(streams.live.as_ref().unwrap().waiting.is_empty());
    drop(held);
}

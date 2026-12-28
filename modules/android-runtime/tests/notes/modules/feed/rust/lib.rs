use super::api::{
    Context, GoArgs, Message, MessagesArgs, NewestArgs, Operations, RecentArgs, Sender, Sent,
    SentArgs,
};
use std::{
    any::Any,
    fs::{self, File},
    io::Write,
    sync::{
        atomic::{AtomicU32, Ordering},
        mpsc::{channel, Receiver},
        Arc,
    },
    thread,
};

#[derive(Default)]
struct Counts {
    values: AtomicU32,
    refused: AtomicU32,
    closed: AtomicU32,
}

#[derive(Default)]
pub struct Provider {
    counts: Arc<Counts>,
    /// Lets a stream that holds send the rest of its values.
    go: Option<std::sync::mpsc::Sender<()>>,
    /// The last sender of a stream, which goes with the provider.
    kept: Option<Box<dyn Any + Send>>,
}

fn add(count: &AtomicU32) {
    count.fetch_add(1, Ordering::SeqCst);
}

/// Sends the numbers from 1, and waits after the first if `go` is given.
fn send<T: Into<super::module::Json>>(
    counts: &Counts,
    sender: &Sender<T>,
    values: impl Iterator<Item = T>,
    go: Option<Receiver<()>>,
) {
    for (index, value) in values.enumerate() {
        if let (1, Some(go)) = (index, &go) {
            let _ = go.recv();
        }
        if sender.send(value).is_err() {
            return add(&counts.refused);
        }
        add(&counts.values);
    }
}

impl Provider {
    fn play<T: Into<super::module::Json> + 'static>(
        &mut self,
        context: &Context,
        count: f64,
        how: String,
        sender: Sender<T>,
        value: fn(f64) -> T,
    ) -> Result<(), String> {
        let counts = self.counts.clone();
        let (closed, wait) = channel();
        let hook = counts.clone();
        sender.on_close(move || {
            add(&hook.closed);
            let _ = closed.send(());
        });
        let values = (1..=count as u32).map(move |number| value(number.into()));
        match &*how {
            "at once" => {
                assert_eq!(
                    context.later(|_| Ok(true)),
                    Err("this call has no later answer to give".into())
                );
                send(&counts, &sender, values, None);
                return Ok(());
            }
            "refuse" => {
                send(&counts, &sender, values, None);
                return Err("no such room".into());
            }
            "infinite" => return sender.send(value(f64::INFINITY)),
            _ => {}
        }
        let (go, held) = channel();
        let mut held = Some(held);
        self.go = Some(go);
        if how == "late" {
            let held = held.take();
            sender.on_close(move || drop(held.map(|go| go.recv())));
        }
        let held = held.filter(|_| how == "hold");
        let folder = context.data_dir()?.to_owned();
        fs::create_dir_all(&folder).map_err(|e| e.to_string())?;
        if how == "keep" {
            let mut heard = File::create(folder.join("heard")).map_err(|e| e.to_string())?;
            sender.on_close(move || {
                let _ = heard.write_all(b"closed;");
            });
            send(&counts, &sender, values, None);
            self.kept = Some(Box::new(sender));
            return Ok(());
        }
        thread::spawn(move || {
            send(&counts, &sender, values, held);
            match &*how {
                "panic" => panic!("a provider's thread"),
                "stay" | "late" => {
                    let _ = wait.recv();
                    let refused = sender.closed() && sender.send(value(0.0)).is_err();
                    let _ = fs::write(folder.join("ended"), refused.to_string());
                }
                _ => {}
            }
        });
        Ok(())
    }
}

impl Operations for Provider {
    fn messages(
        &mut self,
        context: &Context,
        args: MessagesArgs,
        sender: Sender<Message>,
    ) -> Result<(), String> {
        self.play(context, args.count, args.how, sender, |number| Message {
            number,
            text: Some("é😀".into()),
        })
    }

    fn recent(
        &mut self,
        context: &Context,
        args: RecentArgs,
        sender: Sender<f64>,
    ) -> Result<(), String> {
        self.play(context, args.count, args.how, sender, |number| number)
    }

    fn newest(
        &mut self,
        context: &Context,
        args: NewestArgs,
        sender: Sender<f64>,
    ) -> Result<(), String> {
        self.play(context, args.count, args.how, sender, |number| number)
    }

    fn sent(&mut self, _: &Context, _: SentArgs) -> Result<Sent, String> {
        let read = |count: &AtomicU32| count.load(Ordering::SeqCst).into();
        Ok(Sent {
            values: read(&self.counts.values),
            refused: read(&self.counts.refused),
            closed: read(&self.counts.closed),
        })
    }

    fn go(&mut self, _: &Context, _: GoArgs) -> Result<(), String> {
        self.go = None;
        Ok(())
    }
}

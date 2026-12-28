use super::api::{
    BlankArgs, Context, Copy, CopyArgs, CountArgs, FailArgs, KeepArgs, Note, Operations, Page,
    Scan, ScanArgs, WaitArgs,
};
use std::{
    fs,
    path::PathBuf,
    thread::{self, ThreadId},
};

#[derive(Default)]
pub struct Provider {
    calls: u32,
    folder: PathBuf,
    thread: Option<ThreadId>,
}

impl Provider {
    fn open(&mut self, context: &Context) -> Result<(), String> {
        self.thread = Some(thread::current().id());
        self.folder = context.data_dir()?.into();
        fs::create_dir_all(&self.folder).map_err(|e| e.to_string())
    }
}

impl Operations for Provider {
    fn keep(&mut self, context: &Context, args: KeepArgs) -> Result<Note, String> {
        self.open(context)?;
        Ok(Note {
            title: args.title,
            size: args.size / 2.0,
            pinned: !args.pinned,
            parent: None,
            tags: vec!["bird".into(), "é😀".into()],
        })
    }

    fn count(&mut self, _: &Context, _: CountArgs) -> Result<f64, String> {
        self.calls += 1;
        Ok(self.calls.into())
    }

    fn wait(&mut self, context: &Context, _: WaitArgs) -> Result<(), String> {
        self.open(context)?;
        fs::write(self.folder.join("waits"), "").map_err(|e| e.to_string())?;
        while !context.cancelled() {
            thread::yield_now();
        }
        Ok(())
    }

    fn fail(&mut self, _: &Context, args: FailArgs) -> Result<f64, String> {
        match &*args.how {
            "infinite" => Ok(f64::INFINITY),
            "panic" => panic!("a provider's bug"),
            other => Err(other.into()),
        }
    }

    fn scan(&mut self, _: &Context, args: ScanArgs) -> Result<Scan, String> {
        let page = |(number, strip): (u8, &[u8])| Page {
            strips: vec![strip.to_vec(), Vec::new()],
            number: number.into(),
        };
        Ok(Scan {
            pages: (1..).zip(args.photo.chunks(100)).map(page).collect(),
            mask: args.masked.then(|| args.photo.iter().map(|b| !b).collect()),
            pixels: args.photo,
        })
    }

    fn copy(&mut self, _: &Context, args: CopyArgs) -> Result<Copy, String> {
        Ok(Copy {
            photo: args.photo,
            mask: None,
            title: args.title,
        })
    }

    fn blank(&mut self, _: &Context, args: BlankArgs) -> Result<Vec<u8>, String> {
        Ok(vec![0; args.photo.len()])
    }
}

/// The test looks for this file to know that the session dropped its provider.
impl Drop for Provider {
    fn drop(&mut self) {
        let closed = if self.thread == Some(thread::current().id()) {
            self.calls.to_string()
        } else {
            "on another thread".into()
        };
        let _ = fs::write(self.folder.join("closed"), closed);
    }
}

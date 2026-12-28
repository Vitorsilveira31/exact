//! Read our own back buffer before Present. The decoder has no
//! audio track and the test never reads the desktop.
#[path = "../desktop/isolated.rs"]
mod isolated;

use super::*;
use crate::{
    win32::playback::{
        audio::{Sample, State, Target},
        listen,
        still::{contrast, number},
        video::attach,
        Playback, Player,
    },
    AudioEvent, AudioFile, AudioTrack, MediaFiles,
};
use display::frame::Clip;
use std::{
    cell::Cell,
    rc::Rc,
    sync::{mpsc, Arc, Mutex, Weak},
    time::{Duration, Instant},
};
use windows::{
    core::Error,
    Win32::{Graphics::Direct3D11::*, System::WinRT::*},
};
use windows_sys::{core::w, Win32::UI::WindowsAndMessaging::*};

fn sample(surface: &Surface) -> Result<(i32, u32)> {
    // SAFETY: read only our own unpresented buffer on its device.
    let back: ID3D11Texture2D = unsafe { surface.chain.GetBuffer(0)? };
    let context = unsafe { back.GetDevice()?.GetImmediateContext()? };
    assert_eq!(surface.size, (1920, 1080));
    let mut reader = super::super::Readback::open(context, surface.size)?;
    reader.target = back;
    let picture = reader.pixels()?;
    Ok((contrast(&picture), number(&picture)))
}

#[test]
#[ignore = "requires hardware DirectComposition and the H.264 decoder of Windows"]
fn seeded_video_retains_one_pixel_lines_and_seeks_while_paused() -> Result<()> {
    let _desktop = isolated::enter()?;
    // SAFETY: the hidden window stays on the test's private desktop. All
    // media and composition objects are dropped before the apartment closes.
    unsafe {
        RoInitialize(RO_INIT_MULTITHREADED)?;
        let hwnd = CreateWindowExW(
            0,
            w!("STATIC"),
            w!(""),
            WS_POPUP,
            0,
            0,
            960,
            540,
            std::ptr::null_mut(),
            std::ptr::null_mut(),
            std::ptr::null_mut(),
            std::ptr::null(),
        );
        assert!(!hwnd.is_null());
        let result = play(hwnd as usize);
        DestroyWindow(hwnd);
        RoUninitialize();
        result
    }
}

fn play(handle: usize) -> Result<()> {
    let file = AudioFile {
        mime: "video/mp4",
        bytes: include_bytes!("lines.mp4")[..].into(),
    };
    let files = MediaFiles::Snapshots(Arc::new([("film".to_owned(), file)].into()));
    let source = files.source("film", true, Weak::new)?;
    let mut track = AudioTrack {
        node: 1,
        generation: 1,
        source: "film".into(),
        paused: false,
    };
    let rect = Rect::snap(0., 0., 960., 540.);
    let mut area = VideoBox {
        node: track.node,
        rect,
        radii: [(8, 8); 4],
        alpha: 255,
        fit: 2,
        clip: Clip::to(rect),
        covered: false,
    };
    let mut state = State::default();
    state.update(Some(&track));
    state.video = true;
    state.room = (960, 540);
    state.place(Target::Visual(area, Grid::ONE));
    let load = state.load;
    let state = Arc::new(Mutex::new(state));
    let (tx, rx) = mpsc::sync_channel(1);
    let tx = Arc::new(tx);
    let signal = Arc::downgrade(&tx);
    let wake = Arc::new(move || {
        let _ = tx.try_send(());
    });
    let mut reader = None;
    let (mailbox, end) = (state.clone(), signal.clone());
    let stop = Arc::new(move |event| {
        mailbox.lock().unwrap().stop(load, event);
        let _ = end.upgrade().unwrap().try_send(());
    });
    let mut active = Player::open(load, source, stop, |p| {
        listen(p, load, &state, &wake, true)?;
        reader = Some(attach(p, load, state.clone(), signal, handle)?);
        Ok(())
    })?;
    let mut output = reader.unwrap();
    let lines = Rc::new(Cell::new((0, 0)));
    let measured = lines.clone();
    output.inspect = Some(Box::new(move |s| {
        measured.set(sample(s)?);
        Ok(())
    }));
    active.reader = Some(output);
    let turn = |active: &mut Player| active.update(&state, wake.as_ref());
    let next = |active: &mut Player| -> Result<()> {
        let deadline = Instant::now() + Duration::from_secs(15);
        loop {
            rx.recv_timeout(deadline.saturating_duration_since(Instant::now()))
                .expect("video frame");
            let mailbox = state.lock().unwrap();
            if mailbox.wants_still(load) || (mailbox.wants_frame(load) && mailbox.frames != 0) {
                drop(mailbox);
                return turn(active);
            }
        }
    };
    turn(&mut active)?;
    next(&mut active)?;
    let first = lines.get();
    assert!(first.0 > 192 && first.1 < 20, "playing frame {first:?}");

    // A decoder callback must not count as a wake from WM_PAINT.
    let (signal, checks) = mpsc::sync_channel(1);
    let playback = Playback {
        state: state.clone(),
        signal: Arc::new(signal),
    };
    playback.expose();
    assert!(matches!(checks.try_recv(), Err(mpsc::TryRecvError::Empty)));

    track.paused = true;
    {
        let mut mailbox = state.lock().unwrap();
        mailbox.update(Some(&track));
        mailbox.sample(load, Sample::Duration(30_000_000));
        mailbox.seek(&track, 2.05);
    }
    turn(&mut active)?;
    next(&mut active)?;
    let after = lines.get();
    assert_eq!(after.1, 20);
    assert!(after.0 > 192);
    let count = unsafe { surface(&active).chain.GetLastPresentCount()? };
    area.rect = Rect::snap(0., 0., 1920., 1080.);
    area.clip = Clip::to(area.rect);
    let visual = Target::Visual(area, Grid::ONE);
    state.lock().unwrap().room = (1920, 1080);
    state.lock().unwrap().place(visual);
    turn(&mut active)?;
    assert_eq!(surface(&active).shown, Some((area, Grid::ONE)));
    assert_eq!(
        unsafe { surface(&active).chain.GetLastPresentCount()? },
        count
    );

    // The paused frame survives a repaint and a lost device without a seek.
    let repaint = |active: &mut Player| {
        playback.expose();
        checks.try_recv().expect("check the paused surface");
        turn(active)
    };
    lines.set((0, 0));
    repaint(&mut active)?;
    assert_eq!(
        unsafe { surface(&active).chain.GetLastPresentCount()? },
        count
    );
    assert_eq!(lines.get(), (0, 0), "a healthy surface needs no copy");

    let frames = state.lock().unwrap().frames;
    let reader = active.reader.as_mut().unwrap();
    reader.surface.as_mut().unwrap().removed = true;
    repaint(&mut active)?;
    assert_eq!(lines.get(), after);
    assert!(surface(&active).presented());
    assert_eq!(state.lock().unwrap().frames, frames);

    // A caption can come and go without the decoder sending another frame.
    state.lock().unwrap().place(Target::Painter);
    turn(&mut active)?;
    assert!(active.reader.as_ref().unwrap().surface.is_none());
    playback.expose();
    assert!(matches!(checks.try_recv(), Err(mpsc::TryRecvError::Empty)));
    let picture = state.lock().unwrap().take_frame("film").unwrap();
    assert_eq!((picture.width, picture.height), (1920, 1080));
    assert_eq!(number(&picture), 20);
    lines.set((0, 0));
    state.lock().unwrap().place(visual);
    turn(&mut active)?;
    assert_eq!(lines.get(), after);
    assert!(surface(&active).presented());

    // Queue a seek between the copy and Present. The copied frame is now stale.
    let count = unsafe { surface(&active).chain.GetLastPresentCount()? };
    let mailbox = state.clone();
    let sought = track.clone();
    active.reader.as_mut().unwrap().inspect = Some(Box::new(move |_| {
        mailbox.lock().unwrap().seek(&sought, 0.55);
        Ok(())
    }));
    state.lock().unwrap().arrived(load);
    turn(&mut active)?;
    assert!(state.lock().unwrap().ready());
    assert_eq!(
        unsafe { surface(&active).chain.GetLastPresentCount()? },
        count
    );
    let measured = lines.clone();
    active.reader.as_mut().unwrap().inspect = Some(Box::new(move |s| {
        measured.set(sample(s)?);
        Ok(())
    }));
    turn(&mut active)?;
    next(&mut active)?;
    assert_eq!(lines.get().1, 5);

    let attempts = Rc::new(Cell::new(0));
    let copies = attempts.clone();
    active.reader.as_mut().unwrap().inspect = Some(Box::new(move |_| {
        copies.set(copies.get() + 1);
        match copies.get() {
            1 => Err(Error::from(DXGI_ERROR_DEVICE_REMOVED)),
            2 => Ok(()),
            _ => Err(Error::from(DXGI_ERROR_DEVICE_RESET)),
        }
    }));
    let request = |active: &mut Player| -> Result<()> {
        state.lock().unwrap().arrived(load);
        turn(active)
    };
    request(&mut active)?;
    assert_eq!(attempts.get(), 2);
    assert!(surface(&active).presented());
    for _ in 0..2 {
        request(&mut active)?;
        assert_eq!(attempts.get(), 4);
        let picture = state.lock().unwrap().take_frame("film").unwrap();
        assert_eq!(number(&picture), 5);
    }

    // At the end the surface goes, and the painter gets the last frame.
    let reader = active.reader.as_mut().unwrap();
    (reader.inspect, reader.composition_failed) = (None, false);
    request(&mut active)?;
    assert!(surface(&active).presented());
    track.paused = false;
    {
        let mut mailbox = state.lock().unwrap();
        mailbox.update(Some(&track));
        mailbox.seek(&track, 2.55);
    }
    let deadline = Instant::now() + Duration::from_secs(15);
    while !state.lock().unwrap().over(load) {
        turn(&mut active)?;
        rx.recv_timeout(deadline.saturating_duration_since(Instant::now()))
            .expect("the end");
    }
    turn(&mut active)?;
    assert!(active.reader.is_none());
    let mut mailbox = state.lock().unwrap();
    assert!(matches!(mailbox.take_event(true), Some(AudioEvent::Ended)));
    mailbox.place(Target::Painter);
    let last = mailbox.take_frame("film").expect("the last frame");
    assert_eq!((last.width, last.height, number(&last)), (1920, 1080, 29));
    eprintln!("1080p (contrast, frame) before and after paused seek: {first:?}, {after:?}");
    Ok(())
}

fn surface(active: &Player) -> &Surface {
    active
        .reader
        .as_ref()
        .unwrap()
        .surface
        .as_ref()
        .expect("video fell back to readback")
}

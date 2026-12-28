//! The native methods of `exact.android.SoundOutput`. One thread calls them.
use crate::mixer::{mixer, Mixer, Remote};
use crate::speaker::Speaker;
use crate::stream::{AAudioStream, Output, Stream};
use crate::wav;
use jni::errors::{Result, ThrowRuntimeExAndDefault};
use jni::objects::{JByteArray, JClass, JObjectArray};
use jni::strings::JNIString;
use jni::sys::{jboolean, jint, jlong};
use jni::{jni_str, Env, EnvUnowned};
use std::time::Duration;

const CLOCK_MONOTONIC: i32 = 1;

#[repr(C)]
struct Timespec {
    seconds: i64,
    nanos: i64,
}

extern "C" {
    fn clock_gettime(clock: i32, time: *mut Timespec) -> i32;
    fn AAudioStream_getFramesWritten(stream: *mut AAudioStream) -> i64;
    fn AAudioStream_getBufferSizeInFrames(stream: *mut AAudioStream) -> i32;
    fn AAudioStream_getTimestamp(
        stream: *mut AAudioStream,
        clock: i32,
        frame: *mut i64,
        nanos: *mut i64,
    ) -> i32;
}

struct Player {
    mixer: Mixer,
    speaker: Speaker,
}

impl Output for Player {
    fn render(&mut self, out: &mut [f32], sample_rate: u32, stream: *mut AAudioStream) -> bool {
        let mut time = Timespec {
            seconds: 0,
            nanos: 0,
        };
        let (mut frame, mut nanos) = (0, 0);
        // SAFETY: the stream is live in its callback, and each pointer is to a local.
        let (first, buffered, stamped) = unsafe {
            clock_gettime(CLOCK_MONOTONIC, &mut time);
            (
                AAudioStream_getFramesWritten(stream),
                AAudioStream_getBufferSizeInFrames(stream),
                AAudioStream_getTimestamp(stream, CLOCK_MONOTONIC, &mut frame, &mut nanos) == 0,
            )
        };
        let now = time.seconds as f64 * 1e3 + time.nanos as f64 / 1e6;
        let stamp = stamped.then(|| (frame, nanos as f64 / 1e6));
        let heard = self
            .speaker
            .time_of(first, sample_rate, now, buffered, stamp);
        self.mixer.render(out, sample_rate, heard, now);
        true
    }
}

struct Sounds {
    remote: Remote,
    /// Here while no stream has it.
    player: Option<Player>,
    stream: Option<Stream<Player>>,
}

impl Sounds {
    fn start(&mut self, usage: i32) -> std::result::Result<(), String> {
        let Some(player) = self.player.take() else {
            return Ok(());
        };
        match Stream::open(player, usage, Box::new(|| {})) {
            Ok(mut stream) => {
                let started = stream.start();
                self.stream = Some(stream);
                if started.is_err() {
                    self.stop();
                }
                started
            }
            Err((player, why)) => {
                self.player = Some(player);
                Err(why)
            }
        }
    }

    /// Closes the stream and drops every voice.
    fn stop(&mut self) {
        if let Some(mut stream) = self.stream.take() {
            // Before Android 12 a callback can still run just after a stop.
            // https://github.com/google/oboe/blob/main/src/aaudio/AudioStreamAAudio.cpp
            let _ = stream.stop();
            std::thread::sleep(Duration::from_millis(10));
            let mut player = stream.close();
            player.speaker = Speaker::default();
            player.mixer.clear();
            self.player = Some(player);
        }
    }
}

macro_rules! entry {
    ($name:ident($env:ident, $sounds:ident: &mut Sounds $(, $arg:ident: $ty:ty)*) -> $out:ty
        $body:block) => {
        entry!($name($env, handle: jlong $(, $arg: $ty)*) -> $out {
            // SAFETY: `open` made the handle, and one thread uses it until `close`.
            let $sounds = unsafe { (handle as *mut Sounds).as_mut() }
                .ok_or(jni::errors::Error::NullPtr("sound handle"))?;
            $body
        });
    };
    ($name:ident($env:ident $(, $arg:ident: $ty:ty)*) -> $out:ty $body:block) => {
        #[no_mangle]
        pub extern "system" fn $name<'frame>(
            mut env: EnvUnowned<'frame>,
            _class: JClass<'frame>,
            $($arg: $ty),*
        ) -> $out {
            env.with_env(|$env: &mut Env| -> Result<$out> { $body })
                .resolve::<ThrowRuntimeExAndDefault>()
        }
    };
}

entry!(Java_exact_android_SoundOutput_open(
    env, files: JObjectArray<'frame, JByteArray<'frame>>
) -> jlong {
    let mut clips = Vec::new();
    for index in 0..files.len(env)? {
        let file = files.get_element(env, index)?;
        // The compiler read the same bytes. An empty clip drops its hits.
        clips.push(wav::read(&env.convert_byte_array(&file)?).unwrap_or_default());
    }
    let (remote, mixer) = mixer(clips);
    let player = Player { mixer, speaker: Speaker::default() };
    let sounds = Sounds { remote, player: Some(player), stream: None };
    Ok(Box::into_raw(Box::new(sounds)) as jlong)
});

entry!(Java_exact_android_SoundOutput_start(env, sounds: &mut Sounds, usage: jint) -> () {
    sounds.start(usage).map_err(|why| {
        env.throw((jni_str!("java/lang/IllegalStateException"), JNIString::from(why)))
            .unwrap_err()
    })
});

entry!(Java_exact_android_SoundOutput_send(
    env, sounds: &mut Sounds, operations: JByteArray<'frame>
) -> jboolean {
    Ok(sounds.remote.send(&env.convert_byte_array(&operations)?))
});

entry!(Java_exact_android_SoundOutput_busy(_env, sounds: &mut Sounds) -> jboolean {
    Ok(sounds.remote.busy())
});

entry!(Java_exact_android_SoundOutput_failed(_env, sounds: &mut Sounds) -> jboolean {
    Ok(sounds.stream.as_ref().is_some_and(Stream::failed))
});

entry!(Java_exact_android_SoundOutput_dropped(_env, sounds: &mut Sounds) -> jint {
    Ok(sounds.remote.take_dropped() as jint)
});

entry!(Java_exact_android_SoundOutput_stop(_env, sounds: &mut Sounds) -> () {
    sounds.stop();
    Ok(())
});

entry!(Java_exact_android_SoundOutput_close(_env, handle: jlong) -> () {
    // SAFETY: `open` made the handle, and the caller drops it here.
    unsafe { Box::from_raw(handle as *mut Sounds) }.stop();
    Ok(())
});

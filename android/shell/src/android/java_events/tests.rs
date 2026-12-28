use super::*;
use crate::{Input, PadAxisSample};
use jni::errors::{Error, Result};
use jni::{jni_sig, jni_str, Env};
use std::ffi::CStr;
use std::ptr::NonNull;

#[test]
fn an_activity_finds_the_ndk_events_once_and_only_together() {
    let names = [
        c"AMotionEvent_fromJava",
        c"AKeyEvent_fromJava",
        c"AInputEvent_release",
    ];
    let bytes = [0_u8; 3];
    let places = [0, 1, 2].map(|i| NonNull::from(&bytes[i]).cast());
    let find = |absent: Option<&CStr>| {
        let mut asked = Vec::new();
        let found = NdkEvents::find(|name| {
            asked.push(name.to_owned());
            let i = names.iter().position(|known| *known == name)?;
            (absent != Some(name)).then_some(places[i])
        });
        (found, asked)
    };
    let (found, asked) = find(None);
    assert_eq!(asked, names.map(CStr::to_owned));
    let ndk = found.unwrap();
    let (motion, key, release): (FromJava, FromJava, Release) = (ndk.motion, ndk.key, ndk.release);
    let found = [motion as usize, key as usize, release as usize];
    assert_eq!(found, places.map(|place| place.as_ptr() as usize));
    // Without one of the three, events are read through Java.
    for absent in names {
        assert!(find(Some(absent)).0.is_none(), "{absent:?}");
    }
}

const MS: i64 = 1_000_000;

fn points(moment: &Moment) -> (i64, Vec<(i32, f32, f32)>) {
    let pointers = moment.pointers.iter().map(|p| (p.0, p.1, p.2));
    (moment.at_ns, pointers.collect())
}

/// Reads the fixtures of `InputGetters.java`, in which every value a getter returns is distinct.
pub(crate) fn check_getters(env: &mut Env<'_>) -> Result<()> {
    let motion = env.new_object(
        jni_str!("dev/exact/shell/InputGetters$Motion"),
        jni_sig!("()V"),
        &[],
    )?;
    let read = Motion::read(env, &motion)?;
    assert_eq!((read.action, read.index, read.flags), (6, 1, 0x20));
    assert_eq!(
        read.history.iter().map(points).collect::<Vec<_>>(),
        [
            (i64::MIN, vec![(17, 0.0, 0.5), (29, 1.0, 1.5)]),
            (4_000_000_002 * MS, vec![(17, 10.0, 10.5), (29, 11.0, 11.5)]),
        ]
    );
    assert_eq!(
        points(&read.current),
        (
            4_000_000_007 * MS,
            vec![(17, 100.0, 200.0), (29, 101.0, 201.0)]
        )
    );

    let mut axes = Vec::new();
    assert!(pad(env, &motion, true, |input| {
        axes.push(input);
        true
    })?);
    // A trigger that reports 0 takes the brake's value, axis 23. The hat's axes, 15 and 16,
    // report 15/32 and 1/2, which is down alone.
    let sources = [0, 1, 11, 14, 23, 18].map(|from| from as f32 / 32.0);
    let hat = [0.0, 1.0, 0.0, 0.0];
    assert_eq!(
        axes,
        sources
            .into_iter()
            .chain(hat)
            .zip(0..)
            .map(|(value, axis)| Input::PadAxis(PadAxisSample {
                device: 19,
                axis,
                value,
                at_ns: 4_000_000_007 * MS as u64,
            }))
            .collect::<Vec<_>>()
    );
    assert!(!pad(env, &motion, false, |_| panic!("a removed device"))?);

    let key = env.new_object(
        jni_str!("dev/exact/shell/InputGetters$Key"),
        jni_sig!("()V"),
        &[],
    )?;
    let key = Key::read(env, &key)?;
    assert_eq!((key.source, key.action, key.flags), (0x0101, 1, 0x20));
    assert_eq!((key.device_id, key.key_code), (19, 29));
    assert_eq!((key.scan_code, key.repeat_count), (71, 3));
    assert_eq!(key.event_time, 5_000_000_009 * MS);

    let broken = env.new_object(
        jni_str!("dev/exact/shell/InputGetters$BrokenPad"),
        jni_sig!("()V"),
        &[],
    )?;
    let refused = pad(env, &broken, true, |_| {
        panic!("the axes before the failing one")
    });
    assert!(matches!(refused, Err(Error::JavaException)));
    env.exception_clear();
    Ok(())
}

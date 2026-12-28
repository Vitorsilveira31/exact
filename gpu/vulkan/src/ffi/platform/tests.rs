//! What the pacing chooses for each function that a system lacks.
use super::*;
use std::cell::Cell;

const TIMELINE: [&CStr; 5] = [
    c"AChoreographer_postVsyncCallback",
    c"AChoreographerFrameCallbackData_getFrameTimelinesLength",
    c"AChoreographerFrameCallbackData_getPreferredFrameTimelineIndex",
    c"AChoreographerFrameCallbackData_getFrameTimelineDeadlineNanos",
    c"AChoreographerFrameCallbackData_getFrameTimelineExpectedPresentationTimeNanos",
];
const FRAME: &CStr = c"AChoreographer_postFrameCallback64";
const RATE: &CStr = c"ANativeWindow_setFrameRate";

/// The window's double: the rate it was told, and what the platform answers.
struct Window {
    told: Cell<Option<f32>>,
    answer: i32,
}

extern "C" fn told(window: &Window, hz: f32, compatibility: i8) -> i32 {
    assert_eq!(compatibility, 0);
    window.told.set(Some(hz));
    window.answer
}

/// `lookup` stands between the platform, which lacks some functions, and the code under test.
fn check(lookup: impl Fn(&[&CStr], &CStr) -> bool) {
    let find = |absent: &[&CStr], name: &CStr, api: u32| {
        if !lookup(absent, name) {
            return Err(format!("{} needs API {api}", name.to_string_lossy()));
        }
        Ok(NonNull::new(told as *mut c_void).unwrap())
    };
    let choice = |absent: &[&CStr]| match Choreographer::load(|name, api| find(absent, name, api)) {
        Ok(Choreographer::Timeline(_)) => "timelines".to_string(),
        Ok(Choreographer::Frame(_)) => "frame starts".to_string(),
        Err(reason) => reason,
    };
    assert_eq!(choice(&[]), "timelines");
    for absent in TIMELINE {
        assert_eq!(choice(&[absent]), "frame starts", "without {absent:?}");
    }
    assert_eq!(
        choice(&[TIMELINE[0], FRAME]),
        "AChoreographer_postFrameCallback64 needs API 29"
    );

    let refused = "ANativeWindow_setFrameRate(60) returned -22; fix: use a live Android window";
    for (absent, answer, rate, result) in [
        (&[][..], 0, Some(60.0), Ok(())),
        (&[], -22, Some(60.0), Err(refused.to_string())),
        (&[RATE], -22, None, Ok(())),
    ] {
        let window = Window {
            told: Cell::new(None),
            answer,
        };
        let pointer = (&raw const window).cast_mut().cast();
        // SAFETY: `told` is the only function called and takes this window.
        let got = unsafe { set_rate(pointer, 60, |name, api| find(absent, name, api)) };
        assert_eq!(
            (window.told.get(), got),
            (rate, result),
            "without {absent:?}"
        );
    }
}

#[test]
fn pacing_does_without_each_function_that_a_system_lacks() {
    check(|absent, name| !absent.contains(&name));
}

#[test]
#[should_panic(expected = "without \"AChoreographer_postVsyncCallback\"")]
fn seeded_a_missing_function_counts_as_present() {
    check(|_, _| true);
}

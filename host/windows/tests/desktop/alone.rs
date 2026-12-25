//! Do a test in a process of its own on a private desktop.
use super::{isolated, process};
use windows::Win32::{
    Foundation::WAIT_OBJECT_0,
    System::{JobObjects::*, Threading::*},
};
use windows_core::{Owned, PCWSTR};

const DESKTOP: &str = "EXACT_TEST_DESKTOP";

/// True in the process that does the test. Elsewhere it starts that process and waits for it.
/// A thread starts on the desktop of its process, also those of the app and of UI Automation, and
/// GDI refuses to clear a window on any other. A program that the test starts inherits it too.
pub fn alone(seconds: u32) -> bool {
    if let Ok(made) = std::env::var(DESKTOP) {
        assert!(isolated::private(&made.into()).unwrap());
        assert!(isolated::together(unsafe { GetCurrentThreadId() }).unwrap());
        return true;
    }
    let made = isolated::enter().unwrap();
    let program = std::env::current_exe().unwrap();
    let test = std::thread::current().name().unwrap().to_owned();
    let arguments = format!("--ignored --exact {test} --nocapture");
    let name = made.as_ref().to_string();
    let variables = Some(&[(DESKTOP, name.as_str())][..]);
    let program = program.to_str().unwrap();
    let mut code = 1;
    unsafe {
        // A test that is stopped takes the programs it started with it.
        let job = Owned::new(CreateJobObjectW(None, PCWSTR::null()).unwrap());
        let mut limits = JOBOBJECT_EXTENDED_LIMIT_INFORMATION::default();
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(
            *job,
            JobObjectExtendedLimitInformation,
            std::ptr::from_ref(&limits).cast(),
            size_of_val(&limits) as u32,
        )
        .unwrap();
        let (child, _) =
            process::start_with(made.as_ref(), program, &arguments, variables).unwrap();
        AssignProcessToJobObject(*job, *child.0).unwrap();
        assert_eq!(WaitForSingleObject(*child.0, seconds * 1000), WAIT_OBJECT_0);
        GetExitCodeProcess(*child.0, &mut code).unwrap();
    }
    assert_eq!(code, 0);
    false
}

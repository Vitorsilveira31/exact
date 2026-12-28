//! Launch only the named test executable on the caller's private desktop.
use std::io::{PipeReader, PipeWriter};
use std::os::windows::io::AsRawHandle;
use windows::Win32::{Foundation::*, System::Threading::*};
use windows_core::{Owned, Result, HSTRING, PCWSTR, PWSTR};

pub struct Process(pub Owned<HANDLE>);

impl Drop for Process {
    fn drop(&mut self) {
        unsafe {
            if WaitForSingleObject(*self.0, 0) == WAIT_TIMEOUT {
                let _ = TerminateProcess(*self.0, 1);
            }
        }
    }
}

pub unsafe fn start(desktop: &HSTRING, exe: &str, arguments: &str) -> Result<(Process, u32)> {
    start_with(desktop, exe, arguments, None)
}

/// Start with these variables too in the environment, and let the program report to the test's
/// log.
pub unsafe fn start_with(
    desktop: &HSTRING,
    exe: &str,
    arguments: &str,
    variables: Option<&[(&str, &str)]>,
) -> Result<(Process, u32)> {
    launch(desktop, exe, arguments, variables, None)
}

/// Start an app as `exact dev windows` does. It names an error on the test's output, where
/// the app of a person shows a box, and it runs until the pipe is dropped.
#[allow(dead_code)]
pub unsafe fn start_dev(desktop: &HSTRING, exe: &str) -> Result<(Process, u32, PipeWriter)> {
    let (input, open) = std::io::pipe()?;
    let (process, pid) = launch(desktop, exe, "--dev", Some(&[]), Some(input))?;
    Ok((process, pid, open))
}

unsafe fn launch(
    desktop: &HSTRING,
    exe: &str,
    arguments: &str,
    variables: Option<&[(&str, &str)]>,
    input: Option<PipeReader>,
) -> Result<(Process, u32)> {
    let wide = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<_>>();
    let environment = variables.map(|variables| {
        let ours = |name: &str| variables.iter().any(|(n, _)| n.eq_ignore_ascii_case(name));
        let kept = std::env::vars().filter(|(name, _)| !ours(name));
        let kept = kept.map(|(name, value)| format!("{name}={value}"));
        let all = kept.chain(
            variables
                .iter()
                .map(|(name, value)| format!("{name}={value}")),
        );
        let block = all.flat_map(|line| wide(&line)).chain([0]);
        block.collect::<Vec<_>>()
    });
    let mut command = wide(&format!(r#""{exe}" {arguments}"#));
    let mut name: Vec<_> = desktop.iter().copied().chain([0]).collect();
    let mut startup = STARTUPINFOW {
        cb: size_of::<STARTUPINFOW>() as u32,
        lpDesktop: PWSTR(name.as_mut_ptr()),
        ..Default::default()
    };
    if variables.is_some() {
        startup.hStdError = HANDLE(std::io::stderr().as_raw_handle());
        startup.dwFlags = STARTF_USESTDHANDLES;
        SetHandleInformation(
            startup.hStdError,
            HANDLE_FLAG_INHERIT.0,
            HANDLE_FLAG_INHERIT,
        )?;
    }
    if let Some(input) = &input {
        startup.hStdInput = HANDLE(input.as_raw_handle());
        SetHandleInformation(
            startup.hStdInput,
            HANDLE_FLAG_INHERIT.0,
            HANDLE_FLAG_INHERIT,
        )?;
    }
    let mut info = PROCESS_INFORMATION::default();
    CreateProcessW(
        &HSTRING::from(exe),
        Some(PWSTR(command.as_mut_ptr())),
        None,
        None,
        variables.is_some(),
        CREATE_UNICODE_ENVIRONMENT,
        environment.as_ref().map(|block| block.as_ptr().cast()),
        PCWSTR::null(),
        &startup,
        &mut info,
    )?;
    let process = Process(Owned::new(info.hProcess));
    CloseHandle(info.hThread)?;
    Ok((process, info.dwProcessId))
}

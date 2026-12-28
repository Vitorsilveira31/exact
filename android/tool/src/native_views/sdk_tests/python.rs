//! One Python for all tests of this crate. It has the modules of the packaging scripts loaded and
//! forks for each script, because a start of Python takes longer than most scripts run.
use std::{
    io::{BufRead, BufReader, Read, Write},
    os::unix::process::ExitStatusExt,
    process::{Child, ChildStdout, Command, ExitStatus, Output, Stdio},
    sync::{Mutex, PoisonError},
};

/// Each line names a script, its arguments, its directory and its changes to the environment. The
/// reply is a line with the wait status and two lengths, then the two outputs.
const SERVER: &str = r#"
import fnmatch, hashlib, io, json, os, pathlib, re, subprocess, sys, tempfile, zipfile, zlib
import xml.etree.ElementTree
scripts = {}
for line in sys.stdin:
    script, arguments, directory, environment = json.loads(line)
    if script not in scripts:
        scripts[script] = compile(script, '<string>', 'exec')
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        child = os.fork()
        if not child:
            os.dup2(out.fileno(), 1)
            os.dup2(err.fileno(), 2)
            os.chdir(directory)
            for name, value in environment:
                os.environ.pop(name, None) if value is None else os.environ.update({name: value})
            sys.argv = ['-c', *arguments]
            exec(scripts[script], {'__name__': '__main__'})
            # What is left of an exit clears the memory that the fork shares, which takes longest.
            sys.stdout.flush()
            os._exit(0)
        status = os.waitpid(child, 0)[1]
        out.seek(0)
        err.seek(0)
        texts = out.read(), err.read()
        sys.stdout.buffer.write(b'%d %d %d\n' % (status, *map(len, texts)))
        sys.stdout.buffer.write(b''.join(texts))
        sys.stdout.buffer.flush()
"#;

type Server = (Child, BufReader<ChildStdout>);

static SERVER_PROCESS: Mutex<Option<Server>> = Mutex::new(None);

/// The gate counts the processor time of a process only when its parent has waited for it.
extern "C" fn stop() {
    let mut server = SERVER_PROCESS
        .lock()
        .unwrap_or_else(PoisonError::into_inner);
    if let Some((mut child, _)) = server.take() {
        // This also closes its input, which ends it.
        let _ = child.wait();
    }
}

fn start() -> Server {
    let mut child = Command::new("python3")
        .args(["-I", "-c", SERVER])
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()
        .unwrap();
    let replies = BufReader::new(child.stdout.take().unwrap());
    // SAFETY: the function takes nothing and unwinds nowhere.
    unsafe { libc::atexit(stop) };
    (child, replies)
}

/// What `command.output()` returns, from a fork of the shared Python if it runs a script in one.
pub(crate) fn output(command: &mut Command) -> std::io::Result<Output> {
    let text = |value: &std::ffi::OsStr| value.to_str().unwrap().to_owned();
    let arguments: Vec<_> = command.get_args().map(text).collect();
    let [isolated, inline, script, arguments @ ..] = &arguments[..] else {
        return command.output();
    };
    if command.get_program() != "python3" || (isolated, inline) != (&"-I".into(), &"-c".into()) {
        return command.output();
    }
    let environment: Vec<_> = command
        .get_envs()
        .map(|(name, value)| (text(name), value.map(text)))
        .collect();
    let directory = match command.get_current_dir() {
        Some(directory) => directory.to_owned(),
        None => std::env::current_dir()?,
    };
    let request = serde_json::json!([script, arguments, directory, environment]);

    let mut server = SERVER_PROCESS
        .lock()
        .unwrap_or_else(PoisonError::into_inner);
    let (child, replies) = server.get_or_insert_with(start);
    writeln!(child.stdin.as_mut().unwrap(), "{request}")?;
    let mut line = String::new();
    replies.read_line(&mut line)?;
    let numbers: Vec<usize> = line.split_whitespace().flat_map(str::parse).collect();
    let [status, stdout, stderr] = numbers[..] else {
        panic!("the shared Python ended: {line:?}");
    };
    let mut texts = vec![0; stdout + stderr];
    replies.read_exact(&mut texts)?;
    let stderr = texts.split_off(stdout);
    Ok(Output {
        status: ExitStatus::from_raw(status as i32),
        stdout: texts,
        stderr,
    })
}

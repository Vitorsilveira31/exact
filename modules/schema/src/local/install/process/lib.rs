//! Runs the command-line tools that `process.run` in app.json names. Each has a process group of
//! its own, which ends with the call, the stream, the session or the app.
use super::api::{
    CloseInputArgs, Context, Operations, ProcessLine, ProcessResult, RunArgs, Sender, StartArgs,
    WriteInputArgs,
};
use std::{
    collections::{BTreeMap, BTreeSet},
    env,
    ffi::{OsStr, OsString},
    fs::File,
    io::{ErrorKind, Read, Write},
    os::{
        fd::{AsRawFd, OwnedFd},
        unix::{ffi::OsStrExt, fs::PermissionsExt, net::UnixStream, process::*},
    },
    path::{Path, PathBuf},
    process::{Child, ChildStdin, Command, Stdio},
    sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError},
    thread,
    time::{Duration, Instant},
};

/// The most that `run` answers of each output.
const OUTPUT: usize = 1 << 20;
/// A longer line reaches the page in parts.
const LINE: usize = 64 << 10;
/// Between the request to end and the end by force.
const GRACE: Duration = Duration::from_secs(2);
const LOGIN: Duration = Duration::from_secs(5);
/// How soon a call notices that it was cancelled.
const TICK: Duration = Duration::from_millis(100);
const PATH: &str = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";

type Variables = BTreeMap<OsString, OsString>;

#[derive(Default)]
pub struct Provider {
    guard: Option<Arc<Guard>>,
    /// The commands that read what the page writes, by the name that `start` gave.
    inputs: BTreeMap<String, Reader>,
    /// The variables of the login shell once it was asked, or none if it did not give them.
    login: Option<Option<Variables>>,
}

impl Operations for Provider {
    fn run(&mut self, context: &Context, args: RunArgs) -> Result<ProcessResult, String> {
        let cancelled = || context.cancelled();
        let (variables, env) = self.variables(args.env.as_deref(), &cancelled)?;
        let mut command = command(&args.command, &args.args, args.cwd.as_deref(), variables)?;
        let mut group = Group::spawn(&mut command, self.guard()?, Stdio::null())?;
        context.later(move |cancelled| {
            let mut texts = [Vec::new(), Vec::new()];
            let code = group.follow(cancelled, None, |output, bytes| {
                texts[output].extend_from_slice(bytes);
                texts[output].len() <= OUTPUT
            })?;
            let code = code.ok_or_else(|| match cancelled() {
                true => CANCELLED.into(),
                false => format!(
                    "TooLarge: `{}` wrote more than 1 MiB. Read its lines with `start`",
                    args.command
                ),
            })?;
            let [stdout, stderr] = texts.map(|text| String::from_utf8_lossy(&text).into_owned());
            let env = env.into();
            Ok(ProcessResult {
                code,
                stdout,
                stderr,
                env,
            })
        })
    }

    fn write_input(&mut self, context: &Context, args: WriteInputArgs) -> Result<bool, String> {
        let turn = self.turn(&args.command, &args.input)?;
        context.later(move |cancelled| turn.write(args.text.as_bytes(), cancelled))
    }

    fn close_input(&mut self, context: &Context, args: CloseInputArgs) -> Result<(), String> {
        let turn = self.turn(&args.command, &args.input)?;
        context.later(move |cancelled| {
            turn.pipe(cancelled)?;
            turn.input.end();
            Ok(())
        })
    }

    fn start(
        &mut self,
        context: &Context,
        args: StartArgs,
        sender: Sender<ProcessLine>,
    ) -> Result<(), String> {
        let asked = args.env.as_deref();
        let (variables, env) = self.variables(asked, &|| context.cancelled())?;
        let mut command = command(&args.command, &args.args, args.cwd.as_deref(), variables)?;
        self.inputs.retain(|_, reader| reader.input.open());
        let name = args.input.as_ref();
        if let Some(name) = name.filter(|name| self.inputs.contains_key(*name)) {
            return Err(format!("another command that runs has the input {name:?}"));
        }
        let (mut wake, woken) = UnixStream::pair().map_err(|e| e.to_string())?;
        let stdin = name.map_or_else(Stdio::null, |_| Stdio::piped());
        let mut group = Group::spawn(&mut command, self.guard()?, stdin)?;
        let pipe = group.child.as_mut().and_then(|child| child.stdin.take());
        let input = Arc::new(Input::new(pipe));
        if let Some(name) = args.input {
            let reader = Reader {
                command: args.command,
                input: input.clone(),
            };
            self.inputs.insert(name, reader);
        }
        let closed = input.clone();
        sender.on_close(move || {
            // The next command can take the name at once.
            closed.end();
            let _ = wake.write_all(b"x");
        });
        let mut number = 0.;
        let mut send = move |stream: &str, text: String| {
            number += 1.;
            let stream = stream.into();
            sender
                .send(ProcessLine {
                    number,
                    stream,
                    text,
                })
                .is_ok()
        };
        let fell_back = asked.is_some_and(|asked| asked != env);
        thread::spawn(move || {
            if fell_back && !send("env", env.into()) {
                return input.end();
            }
            let mut lines = [Vec::new(), Vec::new()];
            let code = group.follow(&|| false, Some(&woken), |output, bytes| {
                lines[output].extend_from_slice(bytes);
                give(&mut lines[output], |text| send(OUTPUTS[output], text))
            });
            input.end();
            let Ok(Some(code)) = code else { return };
            for (line, output) in lines.iter().zip(OUTPUTS) {
                if !line.is_empty() && !send(output, text(line)) {
                    return;
                }
            }
            send("exit", code.to_string());
        });
        Ok(())
    }
}

const OUTPUTS: [&str; 2] = ["stdout", "stderr"];

fn text(line: &[u8]) -> String {
    String::from_utf8_lossy(line).into_owned()
}

/// Take each whole line, without its end, and `LINE` bytes at a time of a longer one. False once
/// `send` has no reader.
fn give(waiting: &mut Vec<u8>, mut send: impl FnMut(String) -> bool) -> bool {
    let mut from = 0;
    let mut open = true;
    while open {
        let rest = &waiting[from..];
        let end = rest.iter().take(LINE + 2).position(|&byte| byte == b'\n');
        let whole = end.map(|end| {
            let line = &rest[..end];
            (line.strip_suffix(b"\r").unwrap_or(line), end + 1)
        });
        let (line, taken) = match whole.filter(|(line, _)| line.len() <= LINE) {
            Some(whole) => whole,
            // After `LINE` bytes, a `\r` can be the first half of the line's end.
            None if rest.len() > LINE && rest[LINE..] != *b"\r" => {
                // Do not part a character of several bytes.
                let mut ends = (LINE - 3..=LINE).rev();
                let end = ends.find(|&at| rest[at] & 0xc0 != 0x80).unwrap_or(LINE);
                (&rest[..end], end)
            }
            None => break,
        };
        open = send(text(line));
        from += taken;
    }
    waiting.drain(..from);
    open
}

/// The least `PIPE_BUF` of POSIX. When `poll` says that a pipe can be written to, it takes this
/// much without a wait.
const PIECE: usize = 512;
const CANCELLED: &str = "the call was cancelled";

/// What the page writes to a command. Each write and the end have a turn, in the order of the calls.
struct Input {
    state: Mutex<Writes>,
    changed: Condvar,
}

struct Writes {
    /// None once the input has ended or the command has.
    pipe: Option<Arc<ChildStdin>>,
    turns: BTreeSet<u64>,
}

impl Input {
    fn new(pipe: Option<ChildStdin>) -> Self {
        Self {
            state: Mutex::new(Writes {
                pipe: pipe.map(Arc::new),
                turns: BTreeSet::new(),
            }),
            changed: Condvar::new(),
        }
    }

    fn state(&self) -> MutexGuard<'_, Writes> {
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn open(&self) -> bool {
        self.state().pipe.is_some()
    }

    fn end(&self) {
        self.state().pipe = None;
        self.changed.notify_all();
    }
}

struct Reader {
    command: String,
    input: Arc<Input>,
}

/// The place of one call among those that wait for an input. Dropping it lets the next one run.
struct Turn {
    input: Arc<Input>,
    number: u64,
}

impl Turn {
    /// Wait for the turn, and give the pipe.
    fn pipe(&self, cancelled: &dyn Fn() -> bool) -> Result<Arc<ChildStdin>, String> {
        let mut state = self.input.state();
        loop {
            if cancelled() {
                return Err(CANCELLED.into());
            }
            let pipe = state.pipe.as_ref().ok_or(ENDED)?;
            if state.turns.first() == Some(&self.number) {
                return Ok(pipe.clone());
            }
            let woken = self.input.changed.wait_timeout(state, TICK);
            state = woken.unwrap_or_else(PoisonError::into_inner).0;
        }
    }

    /// Write no more than the pipe has room for, so that a command that does not read leaves the
    /// call free to end.
    fn write(&self, mut text: &[u8], cancelled: &dyn Fn() -> bool) -> Result<bool, String> {
        loop {
            let pipe = self.pipe(cancelled)?;
            if text.is_empty() {
                return Ok(true);
            }
            let mut room = [Wait::on(Some(&*pipe), POLLOUT)];
            // SAFETY: `room` has as many entries as the call says.
            if unsafe { poll(room.as_mut_ptr(), 1, TICK.as_millis() as i32) } <= 0 {
                continue;
            }
            match (&*pipe).write(&text[..text.len().min(PIECE)]) {
                Ok(count) => text = &text[count..],
                Err(e) if e.kind() == ErrorKind::Interrupted => {}
                Err(_) => {
                    self.input.end();
                    return Err(ENDED.into());
                }
            }
        }
    }
}

impl Drop for Turn {
    fn drop(&mut self) {
        self.input.state().turns.remove(&self.number);
        self.input.changed.notify_all();
    }
}

const ENDED: &str = "the command has ended or reads no more input";

impl Provider {
    /// The next turn at the input `name`, which `start` gave to `command`.
    fn turn(&self, command: &str, name: &str) -> Result<Turn, String> {
        let reader = self.inputs.get(name);
        let reader = reader.filter(|reader| reader.command == command);
        let input = reader.ok_or_else(|| format!("`{command}` has no input {name:?}"))?;
        let input = input.input.clone();
        let mut state = input.state();
        state.pipe.as_ref().ok_or(ENDED)?;
        let number = state.turns.last().map_or(0, |last| last + 1);
        state.turns.insert(number);
        drop(state);
        Ok(Turn { input, number })
    }

    fn guard(&mut self) -> Result<Arc<Guard>, String> {
        if let Some(guard) = &self.guard {
            return Ok(guard.clone());
        }
        let guard = Arc::new(Guard::open()?);
        self.guard = Some(guard.clone());
        Ok(guard)
    }

    /// The variables of a command, and the name of the environment that they are.
    fn variables(
        &mut self,
        asked: Option<&str>,
        cancelled: &dyn Fn() -> bool,
    ) -> Result<(Variables, &'static str), String> {
        match asked {
            None | Some("minimal") => return Ok((minimal(), "minimal")),
            Some("login") => {}
            Some(other) => return Err(format!("`env` is \"minimal\" or \"login\", not {other:?}")),
        }
        if self.login.is_none() {
            let guard = self.guard()?;
            let found = login(guard, cancelled);
            if cancelled() {
                return Err(CANCELLED.into());
            }
            self.login = Some(found);
        }
        Ok(match self.login.clone().flatten() {
            Some(variables) => (variables, "login"),
            None => (minimal(), "minimal"),
        })
    }
}

fn minimal() -> Variables {
    let names = ["HOME", "USER", "LANG", "TMPDIR"];
    let kept = names.map(|name| (name.into(), env::var_os(name)));
    let kept = kept
        .into_iter()
        .filter_map(|(name, value)| Some((name, value?)));
    kept.chain([("PATH".into(), PATH.into())]).collect()
}

/// Ask the person's shell for its environment. A shell can print anything before and after it.
fn login(guard: Arc<Guard>, cancelled: &dyn Fn() -> bool) -> Option<Variables> {
    let now = std::time::UNIX_EPOCH.elapsed().ok()?.as_nanos();
    let mark = format!("__exact_{}_{now}__", std::process::id());
    let shell = env::var_os("SHELL").unwrap_or_else(|| "/bin/sh".into());
    let mut command = Command::new(shell);
    command
        .args(["-l", "-i", "-c"])
        .arg(format!(
            "printf %s {mark}; /usr/bin/env -0; printf %s {mark}"
        ))
        .current_dir(home());
    // An interactive shell stops itself if it can reach a terminal that has another group.
    // SAFETY: between the fork and the start of the shell this makes one system call.
    unsafe {
        command.pre_exec(|| match setsid() {
            -1 => Err(std::io::Error::last_os_error()),
            _ => Ok(()),
        });
    }
    let mut group = Group::spawn(&mut command, guard, Stdio::null()).ok()?;
    let mut said = Vec::new();
    let end = Instant::now() + LOGIN;
    let over = || cancelled() || Instant::now() >= end;
    let mark = mark.as_bytes();
    let mut found = None;
    let _ = group.follow(&over, None, |output, bytes| {
        if output == 0 {
            said.extend_from_slice(bytes);
            let places = said.windows(mark.len()).enumerate();
            let mut marks = places.filter(|(_, part)| *part == mark).map(|(at, _)| at);
            if let (Some(from), Some(to)) = (marks.next(), marks.next()) {
                found = Some(said[from + mark.len()..to].to_vec());
            }
        }
        found.is_none() && said.len() <= OUTPUT
    });
    let mut variables = Variables::new();
    for row in found?.split(|&byte| byte == 0) {
        let Some(equals) = row.iter().position(|&byte| byte == b'=') else {
            continue;
        };
        let (name, value) = (OsStr::from_bytes(&row[..equals]), &row[equals + 1..]);
        // These describe the shell that answered.
        if !["_", "PWD", "OLDPWD", "SHLVL"]
            .iter()
            .any(|own| name == *own)
        {
            variables.insert(name.into(), OsStr::from_bytes(value).into());
        }
    }
    variables
        .contains_key(OsStr::new("PATH"))
        .then_some(variables)
}

fn home() -> PathBuf {
    let home = env::var_os("HOME").map(PathBuf::from);
    home.filter(|home| home.is_dir())
        .unwrap_or_else(|| "/".into())
}

/// A command without a shell. Its name is looked up in the `PATH` that the command gets.
fn command(
    name: &str,
    args: &[String],
    folder: Option<&str>,
    variables: Variables,
) -> Result<Command, String> {
    let folder = folder.map_or_else(home, PathBuf::from);
    if !folder.is_absolute() || !folder.is_dir() {
        return Err(format!(
            "`cwd` is not the absolute path of a folder: {}",
            folder.display()
        ));
    }
    let runs = |path: &Path| {
        let file = path.metadata();
        file.is_ok_and(|file| file.is_file() && file.permissions().mode() & 0o111 != 0)
    };
    let program = if name.starts_with('/') {
        Some(PathBuf::from(name)).filter(|path| runs(path))
    } else if name.is_empty() || name.contains('/') {
        return Err(format!(
            "`command` is a name or an absolute path, not {name:?}"
        ));
    } else {
        let path = variables.get(OsStr::new("PATH"));
        let folders = path.into_iter().flat_map(env::split_paths);
        let mut found = folders.filter(|folder| folder.is_absolute());
        found.find_map(|folder| Some(folder.join(name)).filter(|path| runs(path)))
    };
    let program = program.ok_or_else(|| format!("`{name}` was not found on this computer"))?;
    let mut command = Command::new(program);
    command
        .arg0(name)
        .args(args)
        .current_dir(folder)
        .env_clear()
        .envs(variables);
    command.process_group(0);
    Ok(command)
}

/// A small shell that outlives the app. Each line that it reads names the process groups that run.
/// When the app is gone, in whatever way, the line ends and the shell ends the groups.
struct Guard {
    running: Mutex<(Vec<u32>, ChildStdin)>,
}

const GUARD: &str = r#"while read -r line; do groups=$line; done
[ -n "$groups" ] || exit 0
for group in $groups; do kill -TERM "-$group"; done
sleep 2
for group in $groups; do kill -KILL "-$group"; done"#;

impl Guard {
    fn open() -> Result<Self, String> {
        let mut command = Command::new("/bin/sh");
        command
            .args(["-c", GUARD])
            .stdin(Stdio::piped())
            .process_group(0);
        command.stdout(Stdio::null()).stderr(Stdio::null());
        let failed = |e| format!("/bin/sh did not start: {e}");
        let mut shell = command.current_dir("/").spawn().map_err(failed)?;
        let input = shell.stdin.take().ok_or("/bin/sh has no input")?;
        thread::spawn(move || shell.wait());
        Ok(Self {
            running: Mutex::new((Vec::new(), input)),
        })
    }

    fn running(&self) -> MutexGuard<'_, (Vec<u32>, ChildStdin)> {
        self.running.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn change(&self, edit: impl FnOnce(&mut Vec<u32>)) -> std::io::Result<()> {
        let (groups, input) = &mut *self.running();
        edit(groups);
        let groups: Vec<_> = groups.iter().map(u32::to_string).collect();
        input.write_all(format!("{}\n", groups.join(" ")).as_bytes())
    }
}

/// A command that runs, with what it starts. Dropping it ends them all.
struct Group {
    child: Option<Child>,
    guard: Arc<Guard>,
}

impl Group {
    fn spawn(command: &mut Command, guard: Arc<Guard>, input: Stdio) -> Result<Self, String> {
        command
            .stdin(input)
            .stdout(Stdio::piped())
            .stderr(Stdio::piped());
        let child = command.spawn();
        let failed = |e| format!("{} did not start: {e}", command.get_program().display());
        let child = child.map_err(failed)?;
        let id = child.id();
        let group = Self {
            child: Some(child),
            guard,
        };
        let told = group.guard.change(|groups| groups.push(id));
        told.map_err(|e| format!("the guard of the app's commands ended: {e}"))?;
        Ok(group)
    }

    /// Give `take` the bytes of standard output (0) and standard error (1) until the command has
    /// ended, and then its exit code. Gives none if `take` or `over` ended it, or `woken` did.
    fn follow(
        &mut self,
        over: &dyn Fn() -> bool,
        woken: Option<&UnixStream>,
        mut take: impl FnMut(usize, &[u8]) -> bool,
    ) -> Result<Option<f64>, String> {
        let child = self.child.as_mut().ok_or("the command has ended")?;
        let id = child.id();
        let outputs = (child.stdout.take(), child.stderr.take());
        let (Some(stdout), Some(stderr)) = outputs else {
            return Err("no output".into());
        };
        let mut outputs =
            [OwnedFd::from(stdout), OwnedFd::from(stderr)].map(|o| Some(File::from(o)));
        let (mut tell, ended) = UnixStream::pair().map_err(|e| e.to_string())?;
        thread::spawn(move || {
            let (of_process, mut about) = (1, [0u64; 16]);
            // SAFETY: `about` is as large as any system's `siginfo_t`, which the call fills in.
            while interrupted(unsafe {
                waitid(of_process, id, about.as_mut_ptr().cast(), WEXITED | WNOWAIT)
            }) {}
            let _ = tell.write_all(b"x");
        });
        let mut buffer = vec![0; LINE];
        // Something that the command started can hold its output open after it has ended. What the
        // command itself wrote is there by then, so the end comes when nothing waits any more.
        let mut last = false;
        loop {
            let mut waits = [
                Wait::on(outputs[0].as_ref(), POLLIN),
                Wait::on(outputs[1].as_ref(), POLLIN),
                Wait::on(Some(&ended).filter(|_| !last), POLLIN),
                Wait::on(woken, POLLIN),
            ];
            let limit = if last { Duration::ZERO } else { TICK };
            let limit = if woken.is_some() && !last {
                -1
            } else {
                limit.as_millis() as i32
            };
            // SAFETY: `waits` has as many entries as the call says.
            let ready = unsafe { poll(waits.as_mut_ptr(), waits.len() as Count, limit) };
            let again = interrupted(ready);
            if over() || waits[3].ready != 0 {
                return Ok(None);
            }
            if ready <= 0 {
                if last && !again {
                    break;
                }
                continue;
            }
            for (index, output) in outputs.iter_mut().enumerate() {
                let Some(file) = output.as_mut().filter(|_| waits[index].ready != 0) else {
                    continue;
                };
                match file.read(&mut buffer) {
                    Ok(0) => *output = None,
                    Ok(count) if !take(index, &buffer[..count]) => return Ok(None),
                    Err(e) if e.kind() != ErrorKind::Interrupted => *output = None,
                    _ => {}
                }
            }
            last |= waits[2].ready != 0;
        }
        self.finish()
    }

    /// The exit code as a shell gives it: 128 and the number of the signal that ended the command.
    fn finish(&mut self) -> Result<Option<f64>, String> {
        let Some(mut child) = self.child.take() else {
            return Ok(None);
        };
        let _ = self
            .guard
            .change(|groups| groups.retain(|&group| group != child.id()));
        let status = child.wait().map_err(|e| e.to_string())?;
        let code = status
            .code()
            .or_else(|| status.signal().map(|signal| 128 + signal));
        Ok(code.map(f64::from))
    }
}

impl Drop for Group {
    fn drop(&mut self) {
        let Some(child) = &self.child else { return };
        // The child keeps its number until `finish` has waited for it, so no other group has it.
        let group = -(child.id() as i32);
        // SAFETY: the call takes numbers alone.
        unsafe { kill(group, SIGTERM) };
        let mut rest = Self {
            child: self.child.take(),
            guard: self.guard.clone(),
        };
        thread::spawn(move || {
            thread::sleep(GRACE);
            unsafe { kill(group, SIGKILL) };
            let _ = rest.finish();
        });
    }
}

const SIGTERM: i32 = 15;
const SIGKILL: i32 = 9;

const POLLIN: i16 = 1;
const POLLOUT: i16 = 4;

/// `struct pollfd` of POSIX.
#[repr(C)]
struct Wait {
    file: i32,
    asked: i16,
    ready: i16,
}

impl Wait {
    /// A negative number makes `poll` leave the entry out.
    fn on(file: Option<&impl AsRawFd>, asked: i16) -> Self {
        let file = file.map_or(-1, |file| file.as_raw_fd());
        Self {
            file,
            asked,
            ready: 0,
        }
    }
}

/// Whether a signal ended the system call that gave `result`, before anything else happened.
fn interrupted(result: i32) -> bool {
    result < 0 && std::io::Error::last_os_error().kind() == ErrorKind::Interrupted
}

/// The type of a count of files.
#[cfg(target_os = "macos")]
type Count = u32;
#[cfg(not(target_os = "macos"))]
type Count = std::ffi::c_ulong;

const WEXITED: i32 = 4;
/// Leave the ended process to `Child::wait`.
const WNOWAIT: i32 = if cfg!(target_os = "macos") {
    0x20
} else {
    0x0100_0000
};

unsafe extern "C" {
    fn kill(process: i32, signal: i32) -> i32;
    fn poll(files: *mut Wait, count: Count, limit: i32) -> i32;
    fn waitid(kind: i32, process: u32, about: *mut std::ffi::c_void, options: i32) -> i32;
    fn setsid() -> i32;
}

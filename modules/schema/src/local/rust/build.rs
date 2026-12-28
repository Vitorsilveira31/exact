//! Builds a provider written in Rust with Cargo, for the tools of Android and Apple's systems
//! (LLP 1172.008.003 D3).
use super::{home, left_out, named, staged_manifest};
use serde_json::Value;
use std::{
    borrow::Cow,
    collections::{BTreeMap, BTreeSet},
    ffi::{OsStr, OsString},
    fs,
    io::ErrorKind,
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

/// `module.rs` of the crate, which the generated interface needs.
pub const MODULE: &str = include_str!("../../../../rust-runtime/module.rs");
/// `later.rs`, which `module.rs` declares.
pub const LATER: &str = include_str!("../../../../rust-runtime/later.rs");
/// `stream.rs`, for a module with a stream.
pub const STREAM: &str = include_str!("../../../../rust-runtime/stream.rs");
/// `json.rs`, for a host that sends a call as text.
pub const JSON: &str = include_str!("../../../../rust-runtime/json.rs");

#[derive(Debug)]
pub struct Provider {
    /// The folder of `lib.rs`.
    directory: PathBuf,
    inputs: BTreeSet<PathBuf>,
}

/// The library that a host's tool asks for.
pub struct Library<'a> {
    /// The folder of the crate that Cargo builds. Cargo's own folder is beside it.
    pub stage: &'a Path,
    pub target: &'a str,
    /// The crate type.
    pub kind: &'a str,
    /// The root of the crate, where the path of the provider takes the place of `ModuleSource`.
    pub entry: &'a str,
    /// The other files of the crate.
    pub sources: &'a [(&'a str, &'a str)],
    pub variables: &'a [(&'a str, &'a OsStr)],
    /// What the compiler gets for this crate alone.
    pub arguments: &'a [String],
}

impl Provider {
    pub fn new(directory: PathBuf, inputs: BTreeSet<PathBuf>) -> Result<Self, String> {
        // Two apps can have the same relative path, and the cache key comes from it.
        let whole = dunce::canonicalize(&directory);
        let directory = whole.map_err(|e| format!("{}: {e}", directory.display()))?;
        Ok(Self { directory, inputs })
    }

    pub fn package(&self) -> Cow<'_, str> {
        let folder = self.directory.parent().and_then(Path::file_name);
        folder.unwrap_or_default().to_string_lossy()
    }

    /// The app's folder, which tells its provider from one of the same name in another app.
    pub fn app(&self) -> &Path {
        self.directory.ancestors().nth(3).unwrap_or(&self.directory)
    }

    /// Build in a folder that outlives this app's staging, so Cargo repeats only what changed.
    pub fn build(&self, library: &Library) -> Result<PathBuf, String> {
        let name = format!("exact_{}", self.package().replace('-', "_"));
        let (stage, target) = (library.stage, library.target);
        fs::create_dir_all(stage).map_err(|e| format!("{}: {e}", stage.display()))?;
        let stage = dunce::canonicalize(stage).map_err(|e| e.to_string())?;
        let source = self.directory.join("lib.rs");
        let source = dunce::canonicalize(source).map_err(|e| e.to_string())?;
        let quoted = format!("{:?}", source.display().to_string());
        keep(
            &stage.join("Cargo.toml"),
            &staged_manifest(&self.directory, &name, library.kind)?,
        )?;
        keep(
            &stage.join("entry.rs"),
            &library.entry.replace("\"ModuleSource\"", &quoted),
        )?;
        for (file, text) in library.sources {
            keep(&stage.join(file), text)?;
        }
        let variables = variables(std::env::vars_os(), cfg!(windows));
        // Work in the provider's folder, where its toolchain file and configuration are.
        let tool = |program: &str| {
            let mut tool = Command::new(program);
            tool.env_clear()
                .envs(&variables)
                .current_dir(&self.directory);
            tool
        };
        let rust = self.run(tool("rustc").args(["--print", "sysroot"]), target)?;
        let target_dir = stage.with_file_name("target");
        let folder = toml::Value::String(target_dir.display().to_string());
        let mut flags = self.shorter_paths(&target_dir, rust.trim_end(), &variables)?;
        if target.ends_with("-windows-msvc") {
            // The library then runs without the C runtime's installer. Every crate gets the flag,
            // because some compile C or C++ for the same runtime.
            flags.push_str("\u{1f}-Ctarget-feature=+crt-static");
        }
        let mut cargo = tool("cargo");
        cargo
            .args(["rustc", "--lib", "--release", "--target", target])
            .args(["--message-format=json", "--config"])
            .arg("profile.release.panic=\"unwind\"")
            .args(["--config", &format!("build.build-dir={folder}")])
            // Cargo shortens the paths in its record that lead into this folder, without the detours
            // on the way. No path leads into a file, so each one stays as the code has it.
            .args(["--config", "build.dep-info-basedir=\"/dev/null\""])
            .arg("--manifest-path")
            .arg(stage.join("Cargo.toml"))
            .arg("--target-dir")
            .arg(&target_dir)
            // Cargo then takes no flag, compiler or wrapper from a configuration file.
            .env("CARGO_ENCODED_RUSTFLAGS", flags)
            .env("RUSTC", "rustc")
            .env("RUSTC_WRAPPER", "")
            .env("RUSTC_WORKSPACE_WRAPPER", "")
            .envs(library.variables.iter().copied());
        if self.directory.join("Cargo.toml").exists() {
            let lock = fs::read_to_string(self.directory.join("Cargo.lock"));
            keep(&stage.join("Cargo.lock"), &lock.map_err(|e| e.to_string())?)?;
            cargo.arg("--locked");
        }
        cargo.arg("--").args(library.arguments);
        let messages = self.run(&mut cargo, target)?;
        let built = artifacts(&messages)
            .filter(|row| row["target"]["name"] == name)
            .last()
            .and_then(|row| Some(PathBuf::from(row["filenames"][0].as_str()?)))
            .ok_or("Cargo did not report the provider's library")?;
        self.check_inputs(&built.with_extension("d"), &messages, &stage, &variables)?;
        Ok(built)
    }

    fn run(&self, command: &mut Command, target: &str) -> Result<String, String> {
        let folder = self.directory.display();
        let output = command.stderr(Stdio::inherit()).output();
        let output = output.map_err(|e| match e.kind() {
            ErrorKind::NotFound => format!(
                "{folder} needs Rust. Install it from https://rustup.rs and run rustup target add {target}"
            ),
            _ => format!("cannot run Rust: {e}"),
        })?;
        let stdout = String::from_utf8_lossy(&output.stdout);
        if let Some(errors) = compiler_errors(&stdout, |name| self.source(name)) {
            return Err(errors);
        }
        if !output.status.success() {
            return Err(format!(
                "{folder} did not build for {target} (Rust's output is above)"
            ));
        }
        Ok(stdout.into_owned())
    }

    /// Undo the remap shared by the app and its path dependencies. Generated
    /// files and downloaded crates are absent from the provider's inputs.
    pub(in crate::local) fn source(&self, name: &str) -> Option<PathBuf> {
        let root = home(&self.directory, &self.inputs).ok()?;
        let file = root.join(name.trim_start_matches(['/', '\\']).replace('\\', "/"));
        self.inputs
            .contains(&file)
            .then(|| file.strip_prefix(self.app()).unwrap_or(&file).to_owned())
    }

    /// The flags that keep the developer's folders out of the app, where `rust` is the folder of
    /// the toolchain. Rust writes the path of a source beside each check that can panic.
    pub(in crate::local) fn shorter_paths(
        &self,
        target_dir: &Path,
        rust: &str,
        variables: &BTreeMap<OsString, OsString>,
    ) -> Result<String, String> {
        let sources = home(&self.directory, &self.inputs)?;
        let cache = cargo_home(&self.directory, variables);
        let mut folders = vec![
            (Some(target_dir.to_owned()), "target"),
            (Some(rust.into()), "rust"),
            (
                cache.as_ref().and_then(|dir| dunce::canonicalize(dir).ok()),
                "cargo",
            ),
            (cache, "cargo"),
            (user_home(variables), "~"),
            (Some(sources), ""),
        ];
        // Rust uses the last match. Keep the source mapping last when the roots coincide.
        folders.sort_by(|a, b| a.0.cmp(&b.0));
        folders.dedup();
        let flags = folders.iter().filter_map(|(from, to)| {
            let from = from.as_ref()?.display();
            Some(format!("--remap-path-prefix={from}={to}"))
        });
        Ok(flags.collect::<Vec<_>>().join("\u{1f}"))
    }

    /// The app's release records what the provider builds from, so Cargo may read nothing else.
    pub(in crate::local) fn check_inputs(
        &self,
        record: &Path,
        messages: &str,
        stage: &Path,
        variables: &BTreeMap<OsString, OsString>,
    ) -> Result<(), String> {
        let text = fs::read_to_string(record).map_err(|e| format!("{}: {e}", record.display()))?;
        let read: BTreeSet<_> = recorded(&text).collect();
        // What the build makes in its own folders is no input. A script can lead a path out of them
        // by `..` or a link, and back, so look at each step and take no link.
        let target = stage.with_file_name("target");
        let inside = |path: &Path| path.starts_with(stage) || path.starts_with(&target);
        let stays = |step: &Path| {
            !step.is_symlink()
                && (!step.ends_with("..")
                    || dunce::canonicalize(step).is_ok_and(|place| inside(&place)))
        };
        let made = |path: &Path| {
            inside(path) && path.ancestors().take_while(|step| inside(step)).all(stays)
        };
        let others = read.iter().filter(|path| !made(path));
        let reported: BTreeSet<_> = others.flat_map(dunce::canonicalize).collect();
        let place = |path: &Path| dunce::canonicalize(path).unwrap_or_default();
        // The lock pins the crates in Cargo's own folders. Cargo reports what the others read, but
        // not for a vendored crate or a local one that only downloads use.
        let cargo = cargo_home(&self.directory, variables).unwrap_or_default();
        let downloads = ["registry/src", "git/checkouts"].map(|folder| cargo.join(folder));
        // Cargo builds the app's code in this folder. What it builds elsewhere runs in the build and
        // can read any file of its crate.
        let app = record.ancestors().nth(2).unwrap_or(record);
        for row in artifacts(messages) {
            let path = |at| Path::new(row.pointer(at).and_then(|v| v.as_str()).unwrap_or_default());
            let source = path("/target/src_path");
            let pinned = downloads.iter().any(|folder| {
                source.starts_with(folder)
                    || dunce::canonicalize(folder)
                        .is_ok_and(|folder| place(source).starts_with(folder))
            });
            if pinned || source.starts_with(stage) {
                continue;
            }
            let runs = !path("/filenames/0").starts_with(app);
            let folder = path("/manifest_path").parent().map(place);
            let whole = folder.is_some_and(|folder| self.inputs.contains(&folder));
            if !reported.contains(&place(source)) || (runs && !whole) {
                return Err(format!(
                    "{}: the release cannot cover {}, because Cargo does not report what it reads. Take the crate from its registry, or name it by path in the dependencies of Cargo.toml, not in a Cargo configuration",
                    self.directory.display(),
                    source.display()
                ));
            }
        }
        // `folder/../file` fails without that folder, so the release has to cover something there.
        // It does not cover the name of the folder that holds the app and its crates, or of one
        // above it.
        let home = home(&self.directory, &self.inputs)?;
        let returns = |above: &Path| {
            let folder = above
                .parent()
                .and_then(|path| dunce::canonicalize(path).ok());
            folder.is_some_and(|folder| {
                folder != home
                    && folder.starts_with(&home)
                    && self.inputs.iter().any(|input| input.starts_with(&folder))
            })
        };
        // A script can also name a missing file, so the release has to cover the folder where that
        // one would appear. A link could lead elsewhere later.
        let nearest = |path: &Path| path.ancestors().find_map(|p| dunce::canonicalize(p).ok());
        let covered = |path: &Path| {
            nearest(path).is_some_and(|place| self.inputs.contains(&place))
                && path.ancestors().filter(|p| p.ends_with("..")).all(returns)
                && !path.ancestors().any(Path::is_symlink)
                && !left_out(path)
        };
        for path in &read {
            let named = named(path, inside)?;
            if let Some(file) = named.iter().find(|file| !made(file) && !covered(file)) {
                return Err(format!(
                    "{} reads {}, which the release does not cover. Keep the file itself, not a link, in the crate that reads it, use a direct path to it, and name each local crate in Cargo.toml",
                    self.directory.display(),
                    file.display()
                ));
            }
        }
        Ok(())
    }
}

/// Keep rustc's report on stderr and return the errors whose primary span
/// the builder can trace to an app source.
pub fn compiler_errors(messages: &str, source: impl Fn(&str) -> Option<PathBuf>) -> Option<String> {
    let mut errors = Vec::new();
    for record in records(messages, "compiler-message") {
        let message = &record["message"];
        if let Some(rendered) = message["rendered"].as_str() {
            eprint!("{rendered}");
        }
        if message["level"] != "error" {
            continue;
        }
        let spans = message["spans"].as_array().into_iter().flatten();
        for span in spans.filter(|s| s["is_primary"] == true) {
            if let Some(file) = span["file_name"].as_str().and_then(&source) {
                let (line, column) = (&span["line_start"], &span["column_start"]);
                let detail = message["message"].as_str().unwrap_or_default();
                errors.push(format!(
                    "{}:{line}:{column}: error: {detail}",
                    file.display()
                ));
            }
        }
    }
    (!errors.is_empty()).then(|| errors.join("\n"))
}

/// The rows of Cargo's report that name what it built.
fn artifacts(messages: &str) -> impl Iterator<Item = Value> + '_ {
    records(messages, "compiler-artifact")
}

fn records<'a>(messages: &'a str, reason: &'static str) -> impl Iterator<Item = Value> + 'a {
    messages
        .lines()
        .filter(move |line| line.contains(reason))
        .filter_map(|line| serde_json::from_str::<Value>(line).ok())
        .filter(move |row| row["reason"] == reason)
}

pub fn cargo_home(workspace: &Path, env: &BTreeMap<OsString, OsString>) -> Option<PathBuf> {
    env.get(OsStr::new("CARGO_HOME"))
        .map(PathBuf::from)
        .or_else(|| user_home(env).map(|p| p.join(".cargo")))
        .map(|path| workspace.join(path))
}

fn user_home(env: &BTreeMap<OsString, OsString>) -> Option<PathBuf> {
    let name = if cfg!(windows) { "USERPROFILE" } else { "HOME" };
    env.get(OsStr::new(name)).map(PathBuf::from)
}

/// The variables that a program on Windows needs, and those of a developer prompt, which name the
/// C++ compiler, the linker and their libraries.
const WINDOWS: [&str; 26] = [
    "APPDATA",
    "COMSPEC",
    "INCLUDE",
    "LIB",
    "LIBPATH",
    "LOCALAPPDATA",
    "NUMBER_OF_PROCESSORS",
    "PATH",
    "PATHEXT",
    "PROCESSOR_ARCHITECTURE",
    "PROGRAMDATA",
    "PROGRAMFILES",
    "PROGRAMFILES(X86)",
    "PROGRAMW6432",
    "SYSTEMDRIVE",
    "SYSTEMROOT",
    "TEMP",
    "TMP",
    "USERPROFILE",
    "VCINSTALLDIR",
    "VCTOOLSINSTALLDIR",
    "VCTOOLSVERSION",
    "VSCMD_ARG_TGT_ARCH",
    "WINDIR",
    "WINDOWSSDKDIR",
    "WINDOWSSDKVERSION",
];

/// The developer's variables that Cargo gets: those that find its programs, its caches or the
/// network, or that style its output. The release covers files alone, so the app's crates see no
/// other.
pub fn variables(
    all: impl Iterator<Item = (OsString, OsString)>,
    windows: bool,
) -> BTreeMap<OsString, OsString> {
    // Windows finds a name in any case, and lists it as somebody wrote it.
    let named = |(name, value): (OsString, _)| match windows {
        true => (name.to_ascii_uppercase(), value),
        false => (name, value),
    };
    let passes = |name: &str| passes(name) || windows && WINDOWS.contains(&name);
    all.map(named)
        .filter(|(name, _)| name.to_str().is_some_and(passes))
        .collect()
}

fn passes(name: &str) -> bool {
    let names = [
        "CARGO_BUILD_JOBS",
        "CARGO_HOME",
        "DEVELOPER_DIR",
        "GIT_ASKPASS",
        "HOME",
        "NO_COLOR",
        "PATH",
        "SSH_AUTH_SOCK",
        "TERM",
        "TMPDIR",
    ];
    let groups = [
        "CARGO_HTTP_",
        "CARGO_NET_",
        "CARGO_REGISTR",
        "CARGO_TERM_",
        "GIT_CONFIG",
        "GIT_SSH",
        "RUSTUP_",
        "SSL_CERT_",
    ];
    // This one would replace the toolchain file, which the release covers.
    name != "RUSTUP_TOOLCHAIN"
        && (names.contains(&name)
            || groups.iter().any(|group| name.starts_with(group))
            || matches!(
                name.to_ascii_lowercase().as_str(),
                "http_proxy" | "https_proxy" | "all_proxy" | "no_proxy"
            ))
}

/// The paths after the first colon of Cargo's record, which escapes a space.
pub fn recorded(text: &str) -> impl Iterator<Item = PathBuf> + '_ {
    text.lines()
        .filter_map(|line| line.split_once(": "))
        .flat_map(|(_, paths)| {
            let mut found = vec![String::new()];
            let mut chars = paths.chars().peekable();
            while let Some(c) = chars.next() {
                match c {
                    '\\' if chars.peek() == Some(&' ') => {
                        chars.next();
                        found.last_mut().unwrap().push(' ');
                    }
                    ' ' => found.push(String::new()),
                    c => found.last_mut().unwrap().push(c),
                }
            }
            found
        })
        .map(PathBuf::from)
}

/// Cargo compares times, so leave a file alone while its text is the same.
pub fn keep(path: &Path, text: &str) -> Result<(), String> {
    if fs::read(path).is_ok_and(|old| old == text.as_bytes()) {
        return Ok(());
    }
    fs::write(path, text).map_err(|e| format!("{}: {e}", path.display()))
}

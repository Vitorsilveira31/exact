//! The files that a data source keeps in its app's folders.
use crate::{Given, Need, SourceHost};
use exact_data_seam::encoding::{base64, unbase64};
use exact_data_seam::storage::MISSING;
use exact_fs::app_fs::AppDirectories;
use exact_fs::fs::{run_with_context, FsContext, FsOp, FsResult};
use exact_fs::FsError;
use exact_grants::{GrantSet, Operation};
use serde::Deserialize;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};

/// Where the paths of an app lead, and the `fs.read` and `fs.write` lines that cover them.
pub struct Folders {
    pub grants: String,
    pub data: PathBuf,
    pub cache: PathBuf,
    pub tmp: PathBuf,
}

impl Folders {
    /// The folders of an Apple app below its home folder, where its pictures and requests also
    /// look. A Mac shares its folders between apps, so `mac` gives the identifier of this one
    /// and the system's temporary folder.
    pub fn apple(grants: &str, home: &Path, mac: Option<(&str, &Path)>) -> Result<Self, String> {
        let (id, tmp) = mac.unwrap_or(("", Path::new("tmp")));
        if mac.is_some() && (matches!(id, "" | "." | "..") || id.contains(['/', '\0'])) {
            return Err("the app has no bundle identifier to keep files for".into());
        }
        let library = home.join("Library");
        Ok(Self {
            grants: grants.into(),
            data: library.join("Application Support").join(id).join("data"),
            cache: library.join("Caches").join(id).join("cache"),
            tmp: home.join(tmp).join(id),
        })
    }

    /// The folders of the app that this process runs, named by its bundle identifier.
    #[cfg(target_vendor = "apple")]
    pub fn of_bundle(grants: &str, id: Option<String>) -> Result<Self, String> {
        let home = std::env::var_os("HOME").ok_or("the app has no home folder")?;
        let shared = std::env::temp_dir();
        let mac = (id.as_deref().unwrap_or_default(), shared.as_path());
        let mac = cfg!(target_os = "macos").then_some(mac);
        Self::apple(grants, Path::new(&home), mac)
    }
}

/// Serves storage from an app's folders, and every other need from `other`.
pub struct Files {
    open: Box<dyn FnMut() -> Result<Folders, String> + Send>,
    opened: Option<(GrantSet, AppDirectories)>,
    other: Box<dyn SourceHost + Send>,
}

impl Files {
    /// The folders open for the first request, which makes them. If they do not open, the next
    /// request tries again.
    pub fn new(
        other: Box<dyn SourceHost + Send>,
        open: impl FnMut() -> Result<Folders, String> + Send + 'static,
    ) -> Self {
        Self {
            open: Box::new(open),
            opened: None,
            other,
        }
    }

    fn run(&mut self, request: &str) -> Result<Value, Failed> {
        let Asked { op, args } = serde_json::from_str(request).map_err(|e| e.to_string())?;
        let known = operation(&op).ok_or_else(|| {
            format!("{op} is not a storage operation that a Rust data source can ask for")
        })?;
        let path = args.path.ok_or_else(|| format!("{op} needs a `path`"))?;
        for path in [Some(&path), args.destination.as_ref()]
            .into_iter()
            .flatten()
        {
            if !path.starts_with("app:/") {
                return Err(format!(
                    "{op} takes a path below app:/data, app:/cache or app:/tmp, and {path} is not one"
                )
                .into());
            }
        }
        let bytes = match (args.text, args.base64) {
            (Some(text), None) => Some(text.into_bytes()),
            (None, Some(text)) => Some(
                unbase64(&text).ok_or_else(|| format!("the `base64` of {op} does not decode"))?,
            ),
            (None, None) => None,
            _ => return Err(format!("give {op} `text` or `base64`, not both").into()),
        };
        if bytes.is_some() != takes_bytes(known) {
            return Err(match bytes {
                Some(_) => format!("{op} takes neither `text` nor `base64`"),
                None => format!("{op} needs `text` or `base64`"),
            }
            .into());
        }
        let (grants, directories) = match &self.opened {
            Some(opened) => opened,
            None => self.opened.insert(open((self.open)()?)?),
        };
        let context = FsContext {
            directories: Some(directories),
            ..FsContext::new(grants)
        };
        let destination = args.destination.as_deref();
        let result = run_with_context(&context, known, &path, destination, bytes.as_deref());
        result.map(encoded).map_err(|e| match e {
            FsError::Denied { capability } => {
                // A move writes at both paths, and any other operation only at the last one.
                let write = Operation::FsWrite { path: path.clone() };
                let source = known == FsOp::Rename && !grants.permits(&write);
                let path = match destination {
                    Some(to) if capability == "fs.write" && !source => to,
                    _ => &path,
                };
                format!("{capability} {path} is not granted").into()
            }
            e => Failed {
                why: format!("{op} {path}: {e}"),
                missing: matches!(e, FsError::NotFound(_)),
            },
        })
    }
}

impl SourceHost for Files {
    fn give(&mut self, need: Need) -> Given {
        match need {
            Need::Storage(request) => {
                let result = self.run(&request);
                let result = result.unwrap_or_else(|failed| match failed.missing {
                    true => json!({ "error": failed.why, MISSING: true }),
                    false => json!({ "error": failed.why }),
                });
                Given::Stored(result.to_string())
            }
            other => self.other.give(other),
        }
    }
}

struct Failed {
    why: String,
    missing: bool,
}

impl<T: Into<String>> From<T> for Failed {
    fn from(why: T) -> Self {
        Self {
            why: why.into(),
            missing: false,
        }
    }
}

#[derive(Deserialize)]
struct Asked {
    op: String,
    args: Args,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Args {
    path: Option<String>,
    destination: Option<String>,
    text: Option<String>,
    base64: Option<String>,
}

fn operation(op: &str) -> Option<FsOp> {
    Some(match op {
        "fs.readFile" => FsOp::ReadFile,
        "fs.writeFile" => FsOp::WriteFile,
        "fs.atomicWriteFile" => FsOp::AtomicWriteFile,
        "fs.appendFile" => FsOp::AppendFile,
        "fs.mkdir" => FsOp::Mkdir,
        "fs.rm" => FsOp::Remove,
        "fs.stat" => FsOp::Stat,
        "fs.readdir" => FsOp::ReadDir,
        "fs.rename" => FsOp::Rename,
        "fs.copyFile" => FsOp::CopyFile,
        _ => return None,
    })
}

fn takes_bytes(op: FsOp) -> bool {
    matches!(
        op,
        FsOp::WriteFile | FsOp::AtomicWriteFile | FsOp::AppendFile
    )
}

fn encoded(result: FsResult) -> Value {
    match result {
        FsResult::Done => Value::Null,
        FsResult::Bytes(bytes) => json!({ "base64": base64(&bytes) }),
        FsResult::Text(text) => json!(text),
        FsResult::Names(names) => json!(names),
        FsResult::Stat(stat) => json!({
            "size": stat.size,
            "isFile": stat.is_file,
            "isDirectory": stat.is_directory,
            "modifiedMs": stat.modified_ms,
        }),
    }
}

fn open(folders: Folders) -> Result<(GrantSet, AppDirectories), String> {
    let grants = GrantSet::parse(&folders.grants)?;
    for folder in [&folders.data, &folders.cache, &folders.tmp] {
        made(folder).map_err(|e| format!("cannot make {}: {e}", folder.display()))?;
    }
    let opened = AppDirectories::new(folders.data, folders.cache, folders.tmp);
    Ok((grants, opened.map_err(|e| e.to_string())?))
}

/// Make `folder` for its owner alone, if there is none.
fn made(folder: &Path) -> std::io::Result<()> {
    let mut builder = std::fs::DirBuilder::new();
    #[cfg(unix)]
    std::os::unix::fs::DirBuilderExt::mode(&mut builder, 0o700);
    builder.recursive(true).create(folder)
}

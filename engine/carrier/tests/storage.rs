//! A Rust data source answers later, from the files that its host keeps.
use exact_data_seam::{storage, Answer, DataError, DataSource, Outcome, Request, Store, Value};
use exact_engine_api::Reply;
use exact_engine_carrier::{Adapter, Files, Folders, Given, Need, Nothing, SourceHost, While};
use std::cell::Cell;
use std::path::Path;

const NOTE: &str = "app:/data/today.txt";

/// Replaces the note with the argument and answers with the old one.
#[derive(Default)]
struct Notes {
    old: String,
    replies: usize,
}

impl DataSource for Notes {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }

    fn answer(&mut self, _: &mut Store, source: &str, args: &[Value]) -> Result<Answer, DataError> {
        Ok(Answer::Later(match source {
            "replace" => storage::request("fs.readFile", &[("path", NOTE)]),
            "send" => Request::get("https://example.com/"),
            op => {
                let args: Vec<_> = args.iter().filter_map(Value::as_str).collect();
                let args: Vec<_> = args.chunks(2).map(|pair| (pair[0], pair[1])).collect();
                storage::request(op, &args)
            }
        }))
    }

    fn parse(
        &mut self,
        _: &mut Store,
        source: &str,
        args: &[Value],
        outcome: Outcome,
    ) -> Result<Answer, DataError> {
        self.replies += 1;
        if source != "replace" {
            let value = storage::response(outcome)?;
            return Ok(Value::str(&value.to_string()).into());
        }
        if self.replies % 2 == 0 {
            storage::response(outcome)?;
            return Ok(Value::str(&self.old).into());
        }
        let old = storage::file(outcome)?;
        self.old = old.map_or("none".into(), |bytes| String::from_utf8(bytes).unwrap());
        let new = args[0].as_str().unwrap();
        let request = storage::request("fs.writeFile", &[("path", NOTE), ("text", new)]);
        Ok(Answer::Later(request))
    }
}

fn files(root: &Path, grants: &str) -> Files {
    let (root, grants) = (root.to_owned(), grants.to_owned());
    Files::new(Box::new(Nothing), move || {
        Ok(Folders {
            grants: grants.clone(),
            data: root.join("app/data"),
            cache: root.join("app/cache"),
            tmp: root.join("app/tmp"),
        })
    })
}

fn ask(
    notes: &mut Adapter<Notes>,
    host: &mut dyn SourceHost,
    source: &str,
    args: &[&str],
) -> Result<String, String> {
    let args = args.iter().map(|arg| Value::str(arg)).collect();
    match notes.answer_with(source, &Value::list(args).to_bytes(), host) {
        Reply::Called(Ok(bytes)) => Ok(Value::from_bytes(&bytes).unwrap().as_str().unwrap().into()),
        Reply::Called(Err(failure)) => Err(failure.message),
        other => panic!("{other:?}"),
    }
}

const ALL: &str = "fs.read app:/data\nfs.write app:/data";

#[test]
fn an_answer_comes_after_the_files_it_asks_for() {
    let dir = tempfile::tempdir().unwrap();
    let mut notes = Adapter(Notes::default());
    let mut host = files(dir.path(), ALL);
    assert_eq!(
        ask(&mut notes, &mut host, "replace", &["one"]),
        Ok("none".into())
    );
    assert_eq!(
        ask(&mut notes, &mut host, "replace", &["two"]),
        Ok("one".into())
    );
    let note = dir.path().join("app/data/today.txt");
    assert_eq!(std::fs::read_to_string(&note).unwrap(), "two");

    let mut run = |op: &str, args: &[&str]| ask(&mut notes, &mut host, op, args).unwrap();
    run("fs.appendFile", &["path", NOTE, "base64", "ISE="]);
    assert_eq!(
        run("fs.readdir", &["path", "app:/data"]),
        r#"["today.txt"]"#
    );
    let stat: serde_json::Value = serde_json::from_str(&run("fs.stat", &["path", NOTE])).unwrap();
    assert_eq!((&stat["size"], &stat["isFile"]), (&5.into(), &true.into()));
    run("fs.mkdir", &["path", "app:/data/old"]);
    run(
        "fs.rename",
        &["path", NOTE, "destination", "app:/data/old/a.txt"],
    );
    run(
        "fs.copyFile",
        &[
            "path",
            "app:/data/old/a.txt",
            "destination",
            "app:/data/b.txt",
        ],
    );
    run("fs.rm", &["path", "app:/data/old/a.txt"]);
    assert_eq!(
        std::fs::read(dir.path().join("app/data/b.txt")).unwrap(),
        b"two!!"
    );
    assert!(!dir.path().join("app/data/old/a.txt").exists());
}

/// The session stops waiting at one of the two operations, before it or while it runs.
#[test]
fn a_query_that_nobody_waits_for_writes_nothing_and_hears_nothing() {
    for (asks, replies) in [(0_u32, 0), (1, 0), (2, 1)] {
        let dir = tempfile::tempdir().unwrap();
        let mut notes = Adapter(Notes::default());
        let mut host = files(dir.path(), ALL);
        let left = Cell::new(asks);
        let waits = || left.replace(left.get().saturating_sub(1)) > 0;
        let answer = ask(
            &mut notes,
            &mut While(&mut host, &waits),
            "replace",
            &["one"],
        );
        assert!(answer.unwrap_err().contains("no longer waits"));
        assert_eq!(notes.0.replies, replies);
        assert!(!dir.path().join("app/data/today.txt").exists());
        // The next query starts from the file.
        notes.0.replies = 0;
        assert_eq!(
            ask(&mut notes, &mut host, "replace", &["two"]),
            Ok("none".into())
        );
    }
}

#[test]
fn a_request_outside_the_grants_or_the_folders_is_refused_by_name() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("secret.txt"), "secret").unwrap();
    let mut notes = Adapter(Notes::default());
    let mut host = files(
        dir.path(),
        "fs.read app:/data/today.txt\nfs.read app:/cache\nfs.write app:/cache",
    );
    let outside = dir.path().join("secret.txt");
    let outside = outside.to_str().unwrap();
    for (op, args, said) in [
        (
            "fs.readFile",
            &["path", "app:/data/other"][..],
            "fs.read app:/data/other is not granted",
        ),
        (
            "fs.writeFile",
            &["path", NOTE, "text", ""],
            "fs.write app:/data/today.txt is not granted",
        ),
        (
            "fs.copyFile",
            &["path", NOTE, "destination", "app:/data/b"],
            "fs.write app:/data/b is not granted",
        ),
        (
            "fs.rename",
            &["path", NOTE, "destination", "app:/cache/a"],
            "fs.write app:/data/today.txt is not granted",
        ),
        (
            "fs.rename",
            &["path", "app:/cache/a", "destination", NOTE],
            "fs.write app:/data/today.txt is not granted",
        ),
        (
            "fs.readFile",
            &["path", "app:/data/today.txt/../../../secret.txt"],
            "app:/data/today.txt/..",
        ),
        ("fs.readFile", &["path", outside], "below app:/data"),
        (
            "fs.copyFile",
            &["path", NOTE, "destination", outside],
            "below app:/data",
        ),
        (
            "fs.chmod",
            &["path", NOTE],
            "fs.chmod is not a storage operation",
        ),
        ("fs.readFile", &["name", NOTE], "unknown field `name`"),
        ("fs.readFile", &[], "needs a `path`"),
        (
            "fs.writeFile",
            &["path", "app:/cache/a"],
            "needs `text` or `base64`",
        ),
        ("fs.stat", &["path", NOTE, "text", ""], "takes neither"),
        ("send", &[], "declare an HTTP resource"),
    ] {
        let why = ask(&mut notes, &mut host, op, args).unwrap_err();
        assert!(why.contains(said), "{op} {args:?}: {why}");
    }
    let why = ask(&mut notes, &mut Nothing, "replace", &["one"]).unwrap_err();
    assert!(why.contains("this host has no storage"), "{why}");
}

/// Keeps secrets beside the files.
struct Token;

impl SourceHost for Token {
    fn give(&mut self, need: Need) -> Given {
        assert_eq!(need, Need::Read(vec!["token".into()]));
        Given::Kept
    }
}

#[test]
fn a_need_that_is_no_storage_goes_to_the_other_host() {
    let mut host = Files::new(Box::new(Token), || Err("no folder".into()));
    assert_eq!(host.give(Need::Read(vec!["token".into()])), Given::Kept);
    let request = storage::request("fs.stat", &[("path", NOTE)]);
    let request = String::from_utf8(request.storage.unwrap()).unwrap();
    let error = r#"{"error":"no folder"}"#.to_owned();
    assert_eq!(host.give(Need::Storage(request)), Given::Stored(error));
}

/// `ExactAppFiles.swift` reads the pictures and media of an app from the same places.
#[test]
fn an_apple_app_keeps_its_files_where_its_views_read_them() {
    let home = Path::new("/person");
    let paths = |mac| {
        let folders = Folders::apple("", home, mac)?;
        let paths = [folders.data, folders.cache, folders.tmp];
        Ok::<_, String>(paths.map(|path| path.components().as_path().display().to_string()))
    };
    let shared = Path::new("/private/tmp");
    assert_eq!(
        paths(None).unwrap(),
        [
            "/person/Library/Application Support/data",
            "/person/Library/Caches/cache",
            "/person/tmp"
        ]
    );
    assert_eq!(
        paths(Some(("com.example.notes", shared))).unwrap(),
        [
            "/person/Library/Application Support/com.example.notes/data",
            "/person/Library/Caches/com.example.notes/cache",
            "/private/tmp/com.example.notes"
        ]
    );
    for id in ["", "..", "a/b"] {
        assert!(paths(Some((id, shared))).is_err(), "{id}");
    }
}

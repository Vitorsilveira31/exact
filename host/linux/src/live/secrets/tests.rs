use super::*;
use crate::{
    answer::{Mail, Mailbox},
    live::Queries,
    Answer, Calls,
};
use exact_secrets::{LoggedFileBackend, OAuthMemoryStore};
use std::os::unix::fs::PermissionsExt;
use std::sync::{mpsc, Arc};
use std::time::Duration;

fn read(name: &str) -> Need {
    Need::Read(vec![name.into()])
}

fn keep(name: &str, value: Option<&str>) -> Need {
    Need::Keep(vec![(name.into(), value.map(String::from))])
}

fn secrets(values: &[(&str, &str)]) -> Given {
    let owned = |(name, value): &(&str, &str)| (name.to_string(), value.to_string());
    Given::Secrets(values.iter().map(owned).collect())
}

fn refusal(given: Given) -> String {
    match given {
        Given::Refused(why) => why,
        other => panic!("{other:?}"),
    }
}

#[test]
fn kept_secrets_outlive_the_host_and_stay_within_the_grants() {
    let dir = tempfile::tempdir().unwrap();
    let store = dir.path().join("keys");
    let mut absent = true;
    let open = move || match std::mem::take(&mut absent) {
        true => Err(SecretError::Unavailable("no service".into())),
        false => LoggedFileBackend::new(&store, Default::default()).oauth_store(),
    };
    let mut kept = Kept::new("secret.keep token\nsecret.keep other", open.clone());
    assert!(refusal(kept.give(read("token"))).contains("start it"));
    assert_eq!(kept.give(read("token")), secrets(&[]));
    assert_eq!(kept.give(keep("token", Some("one"))), Given::Kept);
    for need in [read("toke"), keep("user-presence", None)] {
        assert!(refusal(kept.give(need)).ends_with("is not granted"));
    }
    drop(kept);
    let mut again = Kept::new("secret.keep token", open);
    again.give(read("token"));
    assert_eq!(again.give(read("token")), secrets(&[("token", "one")]));
    assert_eq!(again.give(keep("token", None)), Given::Kept);
    assert_eq!(again.give(read("token")), secrets(&[]));
}

#[test]
fn a_locked_keyring_is_said_and_not_taken_for_an_absent_secret() {
    let mut kept = Kept::new("secret.keep token", || Ok(OAuthMemoryStore::new()));
    assert_eq!(kept.give(read("token")), secrets(&[]));
    kept.store.as_ref().unwrap().set_locked(true);
    // A source without file grants hears that, and not what is wrong with the secrets.
    let storage = kept.give(Need::Storage("{}".into()));
    assert!(refusal(storage).contains("has no storage"));
    assert!(refusal(kept.give(read("token"))).contains("unlock it"));
}

/// Gives a secret only once the test has let it.
struct Slow {
    began: mpsc::Sender<()>,
    go: mpsc::Receiver<()>,
}

impl SourceHost for Slow {
    fn give(&mut self, need: Need) -> Given {
        assert_eq!(need, read("token"));
        self.began.send(()).unwrap();
        self.go.recv().unwrap();
        secrets(&[("token", "one")])
    }
}

/// The worker answers each call with 1 if it got the secret, and else with 0.
#[test]
fn a_query_cancelled_while_the_host_works_gets_nothing() {
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("worker");
    let script = r#"#!/bin/sh
while read -r call; do
    key=${call#*'"key":'}
    key=${key%%,*}
    echo "exact-carrier needs [$key,{\"read\":[\"token\"]}]"
    read -r given
    echo "$given" >> "$0.given"
    case "$given" in *'"one"'*) got=1 ;; *) got=0 ;; esac
    echo "exact-carrier {\"key\":$key,\"reply\":{\"Called\":{\"Ok\":[$got]}}}"
done
"#;
    std::fs::write(&file, script).unwrap();
    std::fs::set_permissions(&file, PermissionsExt::from_mode(0o700)).unwrap();
    let (began, begins) = mpsc::channel();
    let (go, going) = mpsc::channel();
    let host = Slow { began, go: going };
    let (mut queries, supervisor) = Queries::start(file.clone(), Box::new(host)).unwrap();
    let mailbox = Arc::new(Mailbox::default());
    let (send, hear) = mpsc::channel();
    mailbox.wake_with(Box::new(move || drop(send.send(()))));
    let wait = Duration::from_secs(5);
    for (key, cancelled) in [(1, true), (2, false)] {
        queries.call("token", &[], Answer::to(key, mailbox.clone()));
        begins.recv_timeout(wait).unwrap();
        if cancelled {
            queries.cancel(key);
        }
        go.send(()).unwrap();
        hear.recv_timeout(wait).unwrap();
        let mail = mailbox.take(true);
        let [Mail::Called(returned, Ok(got))] = mail.as_slice() else {
            panic!("expected a single reply");
        };
        assert_eq!((*returned, got.as_slice()), (key, &[!cancelled as u8][..]));
    }
    let given = std::fs::read_to_string(file.with_extension("given")).unwrap();
    assert_eq!(
        given,
        "given \"dropped\"\ngiven {\"secrets\":{\"token\":\"one\"}}\n"
    );
    // A window that closes ends the worker while it waits.
    queries.call("token", &[], Answer::to(3, mailbox.clone()));
    begins.recv_timeout(wait).unwrap();
    drop(queries);
    go.send(()).unwrap();
    supervisor.join().unwrap();
}

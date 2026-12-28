//! Hostless verification of `CoreEngine` `KeptAnswers` (`LLP 1240.002` D4, `LLP 1162.000` D2).
use super::*;
use crate::failure_tests::test_host;

const KEPT_NOTES: &str = r#"routes nav:
  home "/"
  item "/item/:id"

type Note = {
  title: string,
}

source loadNote(id: string) -> Note:
  url "https://notes.example/notes/{id}"

component App:
  state clicks = 0
  resource note = loadNote(top(nav).params.id) as shape Note else empty(title="loading") keep
  action bump():
    clicks = clicks + 1
  view:
    view:
      text note.title
      text pending(note) ? "pending" : "ready"
      text current(note) ? "current" : "stale"
      button clicks.toString() press=bump
"#;

fn apply_and_texts(
    engine: &mut CoreEngine,
    scene: &mut exact_scene::Snapshot,
) -> (Vec<String>, Vec<u32>) {
    while let Some(rev) = engine.take_revision().unwrap() {
        scene.apply(&rev).expect("apply revision");
        engine.acknowledge(Acknowledgement::new(
            rev.header.session,
            rev.header.revision,
            rev.header.generation,
        ));
    }
    let tables = scene.tables();
    let texts: Vec<String> = tables
        .sides
        .texts
        .values()
        .map(|(_, s)| s.clone())
        .collect();
    let interactive: Vec<u32> = tables
        .items
        .iter()
        .filter(|i| i.node.flags & exact_scene::flag::PRESSABLE != 0)
        .map(|i| i.node.node)
        .collect();
    (texts, interactive)
}

#[test]
fn core_kept_first_frame_round_trip_and_invariants_1240_002() {
    let plan = contract::compile(KEPT_NOTES).expect("compile kept plan");
    let vp = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };

    // Session A: boots cold -> placeholder -> delivers live response -> produces kept image.
    let mut a = CoreEngine::new(&plan, 1, test_host(vp)).unwrap();
    let mut scene_a = exact_scene::Snapshot::default();
    assert_eq!(a.open("/item/42").unwrap(), "/item/42");
    assert_eq!(
        a.take_kept(),
        None,
        "no kept image before live answer lands"
    );
    let (cold_texts, _) = apply_and_texts(&mut a, &mut scene_a);
    assert!(cold_texts.iter().any(|t| t == "loading"), "{cold_texts:?}");
    assert!(cold_texts.iter().any(|t| t == "pending"), "{cold_texts:?}");
    assert!(cold_texts.iter().any(|t| t == "stale"), "{cold_texts:?}");

    let work_a = a.take_work();
    assert_eq!(work_a.len(), 1);
    assert_eq!(work_a[0].url, "https://notes.example/notes/42");

    // A `Cache-Control: no-store` response must NEVER be kept (LLP 1240.002 D4).
    let mut a_nostore = CoreEngine::new(&plan, 2, test_host(vp)).unwrap();
    a_nostore.open("/item/42").unwrap();
    let w_ns = a_nostore.take_work();
    assert_eq!(
        a_nostore.deliver(
            &w_ns[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![("Cache-Control".into(), "private, no-store".into())],
                body: br#"{"title":"secret"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    assert_eq!(
        a_nostore.take_kept(),
        None,
        "Cache-Control: no-store must never produce a kept image"
    );

    // Normal cacheable reply on Session A -> kept image emitted once.
    assert_eq!(
        a.deliver(
            &work_a[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![("Cache-Control".into(), "max-age=60".into())],
                body: br#"{"title":"Hello Kept"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    let image = a.take_kept().expect("kept image emitted after live answer");
    assert!(!image.is_empty());
    // Cost law: calling take_kept again or committing an unrelated turn produces None (0 bytes).
    assert_eq!(
        a.take_kept(),
        None,
        "second take_kept without change is None"
    );
    let (_, interactive) = apply_and_texts(&mut a, &mut scene_a);
    let bump_node = *interactive.first().expect("interactive bump");
    a.post(Event::Press { node: bump_node });
    assert_eq!(a.run(), Verdict::Accepted);
    assert_eq!(
        a.take_kept(),
        None,
        "unrelated state turn must encode 0 kept bytes"
    );

    // A new version can mark a previously kept resource transient.
    let transient = contract::compile(&KEPT_NOTES.replace(" keep\n", " transient\n")).unwrap();
    let mut live = CoreEngine::new(&transient, 4, test_host(vp)).unwrap();
    live.open_kept("/item/42", &image).unwrap();
    let mut scene = exact_scene::Snapshot::default();
    let (texts, _) = apply_and_texts(&mut live, &mut scene);
    assert!(texts.iter().any(|t| t == "loading"), "{texts:?}");
    let work = live.take_work();
    assert_eq!(work.len(), 1);
    assert_eq!(
        live.deliver(&work[0].capability, response(r#"{"title":"Live"}"#)),
        Verdict::Accepted
    );
    let (texts, _) = apply_and_texts(&mut live, &mut scene);
    assert!(texts.iter().any(|t| t == "Live"), "{texts:?}");
    assert_eq!(live.take_kept(), None);

    // Session B: boots offline with Session A's image at commit 0!
    let mut b = CoreEngine::new(&plan, 3, test_host(vp)).unwrap();
    let mut scene_b = exact_scene::Snapshot::default();
    assert_eq!(b.open_kept("/item/42", &image).unwrap(), "/item/42");
    // Already-open session must refuse open_kept with fix "call open".
    let reopened = b.open_kept("/item/42", &image).unwrap_err();
    assert_eq!(reopened.fix, "call open");

    // Commit 0 renders Session A's kept value while pending == true and current == false.
    let (kept_texts, _) = apply_and_texts(&mut b, &mut scene_b);
    assert!(
        kept_texts.iter().any(|t| t == "Hello Kept"),
        "commit 0 must show kept answer: {kept_texts:?}"
    );
    assert!(
        kept_texts.iter().any(|t| t == "pending"),
        "commit 0 must still be pending live refresh: {kept_texts:?}"
    );
    assert!(
        kept_texts.iter().any(|t| t == "stale"),
        "commit 0 must mark current(note) == false until live reply lands: {kept_texts:?}"
    );
    assert_eq!(b.take_kept(), None, "unmodified boot image is not dirty");

    // Live refresh is still issued and updates commit 1 to fresh answer + current == true.
    let work_b = b.take_work();
    assert_eq!(work_b.len(), 1);
    assert_eq!(
        b.deliver(
            &work_b[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![],
                body: br#"{"title":"Fresh Answer"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    let (fresh_texts, _) = apply_and_texts(&mut b, &mut scene_b);
    assert!(
        fresh_texts.iter().any(|t| t == "Fresh Answer"),
        "{fresh_texts:?}"
    );
    assert!(fresh_texts.iter().any(|t| t == "ready"), "{fresh_texts:?}");
    assert!(
        fresh_texts.iter().any(|t| t == "current"),
        "{fresh_texts:?}"
    );
    assert!(
        b.take_kept().is_some(),
        "updated fresh answer dirties kept image"
    );

    // Session C: different route (/item/99) must NOT show /item/42's kept value.
    let mut c = CoreEngine::new(&plan, 4, test_host(vp)).unwrap();
    let mut scene_c = exact_scene::Snapshot::default();
    assert_eq!(c.open_kept("/item/99", &image).unwrap(), "/item/99");
    let (wrong_route, _) = apply_and_texts(&mut c, &mut scene_c);
    assert!(
        wrong_route.iter().any(|t| t == "loading"),
        "different request key must fall back to placeholder: {wrong_route:?}"
    );

    // Session D: corrupt bytes must NEVER refuse a boot that open() accepts.
    let mut d = CoreEngine::new(&plan, 5, test_host(vp)).unwrap();
    let mut scene_d = exact_scene::Snapshot::default();
    assert_eq!(
        d.open_kept("/item/42", b"CORRUPT_EXKP").unwrap(),
        "/item/42"
    );
    let (corrupt_texts, _) = apply_and_texts(&mut d, &mut scene_d);
    assert!(
        corrupt_texts.iter().any(|t| t == "loading"),
        "{corrupt_texts:?}"
    );
}

const ACCOUNT_KEPT_SECRET: &str = r#"type Note = {
  id: string,
  title: string,
}

type Account = {
  state: string,
  subject: string,
  error: string,
}

type Profile = {
  subject: string,
}

source whoAmI() -> Profile:
  url "http://127.0.0.1:8787/api/me"
  header "Authorization" "Bearer {secret:auth.access_token}"

collection notes: Note key id origin:
  order (id)
  partition account keep-sealed

component App:
  resource account = exactAccount() as shape Account
  resource profile = whoAmI() when account.state == "signed-in" as shape Profile else empty(subject="placeholder") keep
  view:
    column:
      text profile.subject
      text pending(profile) ? "pending" : "ready"
      text current(profile) ? "current" : "stale"
      list virtualized=true height=384 estimated-item-height=48:
        for n in notes:
          row height=48:
            text n.title
"#;

#[test]
fn account_keyed_secret_keep_isolates_accounts_and_refuses_unscoped_sessions_1172_009() {
    let dir = std::env::temp_dir().join(format!("exact_kept_acct_test_{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    let manifest = std::fs::read_to_string(
        std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../contract/tests/fixtures/account/app.json"),
    )
    .unwrap();
    std::fs::write(dir.join("app.json"), &manifest).unwrap();
    let app_path = dir.join("app.contract");
    std::fs::write(&app_path, ACCOUNT_KEPT_SECRET).unwrap();
    let compiled = contract::compile_path_collection_mapped(&app_path)
        .expect("compile account kept secret plan");
    let plan = compiled.plan.plan().clone();
    let _ = std::fs::remove_dir_all(&dir);
    let vp = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let answer_account = |engine: &mut CoreEngine, state: &str, subject: &str| {
        let calls = engine.take_calls();
        let call = calls
            .iter()
            .find(|c| c.source == "exactAccount")
            .expect("exactAccount call");
        let val = exact_plan::Value::record(vec![
            exact_plan::Value::str(state),
            exact_plan::Value::str(subject),
            exact_plan::Value::str(""),
        ]);
        assert_eq!(
            engine.deliver(&call.capability, Reply::Called(Ok(val.to_bytes()))),
            Verdict::Accepted
        );
    };

    // 1. Unscoped open() MUST NOT record a secret-bearing resource even after live answer!
    let mut unscoped = CoreEngine::new_with_accounts(&plan, 10, test_host(vp)).unwrap();
    unscoped.open("/").unwrap();
    answer_account(&mut unscoped, "signed-in", "alice");
    let work = unscoped.take_work();
    assert_eq!(work.len(), 1);
    assert_eq!(
        unscoped.deliver(
            &work[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![],
                body: br#"{"subject":"alice"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    assert_eq!(
        unscoped.take_kept(),
        None,
        "secret-bearing keep resource must NEVER emit a kept image without an account key"
    );

    // 2. Account Alice opens with open_kept_for_account -> records EXKP v2 image scoped to Alice.
    let mut alice_1 = CoreEngine::new_with_accounts(&plan, 11, test_host(vp)).unwrap();
    alice_1
        .open_kept_for_account("/", "acct-alice", &[])
        .unwrap();
    answer_account(&mut alice_1, "signed-in", "alice");
    let work = alice_1.take_work();
    assert_eq!(work.len(), 1);
    // Cache-Control: no-store must still be respected for account-scoped kept resources.
    let mut alice_ns = CoreEngine::new_with_accounts(&plan, 12, test_host(vp)).unwrap();
    alice_ns
        .open_kept_for_account("/", "acct-alice", &[])
        .unwrap();
    answer_account(&mut alice_ns, "signed-in", "alice");
    let w_ns = alice_ns.take_work();
    assert_eq!(
        alice_ns.deliver(
            &w_ns[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![("Cache-Control".into(), "private, no-store".into())],
                body: br#"{"subject":"alice"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    assert_eq!(
        alice_ns.take_kept(),
        None,
        "Cache-Control: no-store must not keep secret resource"
    );

    assert_eq!(
        alice_1.deliver(
            &work[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![("Cache-Control".into(), "private, max-age=60".into())],
                body: br#"{"subject":"alice"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    let alice_image = alice_1
        .take_kept()
        .expect("account-scoped EXKP v2 image emitted for Alice");

    // 3. Alice relaunches offline: once exactAccount answers signed-in, profile hydrates
    //    immediately from Alice's EXKP v2 image with pending=true, current=false (zero network).
    let mut alice_2 = CoreEngine::new_with_accounts(&plan, 13, test_host(vp)).unwrap();
    let mut scene_a2 = exact_scene::Snapshot::default();
    alice_2
        .open_kept_for_account("/", "acct-alice", &alice_image)
        .unwrap();
    let _ = apply_and_texts(&mut alice_2, &mut scene_a2);
    answer_account(&mut alice_2, "signed-in", "alice");
    let (hydrated_texts, _) = apply_and_texts(&mut alice_2, &mut scene_a2);
    assert!(
        hydrated_texts.iter().any(|t| t == "alice"),
        "Alice must hydrate kept profile before whoAmI answers: {hydrated_texts:?}"
    );
    assert!(
        hydrated_texts.iter().any(|t| t == "pending"),
        "kept profile must remain pending until live refresh lands: {hydrated_texts:?}"
    );
    assert!(
        hydrated_texts.iter().any(|t| t == "stale"),
        "kept profile must remain current==false until live refresh lands: {hydrated_texts:?}"
    );
    assert_eq!(alice_2.take_work().len(), 1, "live refresh still requested");

    // 4. W1 cross-account isolation seed: supplying Alice's raw EXKP v2 bytes to Bob's session
    //    MUST fail closed (Bob sees placeholder, never Alice's profile).
    let mut bob = CoreEngine::new_with_accounts(&plan, 14, test_host(vp)).unwrap();
    let mut scene_bob = exact_scene::Snapshot::default();
    bob.open_kept_for_account("/", "acct-bob", &alice_image)
        .unwrap();
    let _ = apply_and_texts(&mut bob, &mut scene_bob);
    answer_account(&mut bob, "signed-in", "bob");
    let (bob_texts, _) = apply_and_texts(&mut bob, &mut scene_bob);
    assert!(
        !bob_texts.iter().any(|t| t == "alice"),
        "Bob must NEVER see Alice's kept secret answer: {bob_texts:?}"
    );
    assert!(
        bob_texts.iter().any(|t| t == "placeholder"),
        "Bob must fall back to placeholder: {bob_texts:?}"
    );

    // 5. W1 unscoped decode seed: open_kept (v1) refuses Alice's v2 bytes cleanly.
    let mut public = CoreEngine::new_with_accounts(&plan, 15, test_host(vp)).unwrap();
    let mut scene_pub = exact_scene::Snapshot::default();
    public.open_kept("/", &alice_image).unwrap();
    let _ = apply_and_texts(&mut public, &mut scene_pub);
    answer_account(&mut public, "signed-in", "alice");
    let (pub_texts, _) = apply_and_texts(&mut public, &mut scene_pub);
    assert!(
        !pub_texts.iter().any(|t| t == "alice"),
        "unscoped open_kept must refuse EXKP v2 account image: {pub_texts:?}"
    );
}

#[test]
fn kept_conditional_304_promotes_current_zero_rewrite_and_scrubs_vary_star_or_no_store_1240_004() {
    let plan = contract::compile(KEPT_NOTES).expect("compile kept plan");
    let vp = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };

    // 1. Session A fetches live answer with ETag + Last-Modified -> persisted in EXKP v3.
    let mut a = CoreEngine::new(&plan, 20, test_host(vp)).unwrap();
    a.open("/item/42").unwrap();
    let work_a = a.take_work();
    assert_eq!(work_a.len(), 1);
    assert!(work_a[0].cacheable, "GET work must be marked cacheable");
    assert_eq!(
        a.deliver(
            &work_a[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![
                    ("Cache-Control".into(), "max-age=60".into()),
                    ("ETag".into(), "\"v1\"".into()),
                    (
                        "Last-Modified".into(),
                        "Thu, 10 Dec 2026 00:00:00 GMT".into()
                    ),
                ],
                body: br#"{"title":"Kept Title"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    let image = a.take_kept().expect("EXKP v3 image with validators");

    // W1 seed: Vary: * must refuse keeping AND scrub any previously stored entry!
    let mut vary_engine = CoreEngine::new(&plan, 21, test_host(vp)).unwrap();
    vary_engine.open_kept("/item/42", &image).unwrap();
    let w_v = vary_engine.take_work();
    assert_eq!(
        vary_engine.deliver(
            &w_v[0].capability,
            Reply::Response {
                status: 200,
                headers: vec![("Vary".into(), "*".into())],
                body: br#"{"title":"No Keep"}"#.to_vec(),
            }
        ),
        Verdict::Accepted
    );
    let scrubbed = vary_engine
        .take_kept()
        .expect("Vary: * must emit scrubbed kept image removing stale entry");
    assert!(
        scrubbed.is_empty(),
        "stale entry must be scrubbed on Vary: *"
    );

    // 2. Session B boots with Session A's image -> initial refresh carries If-None-Match &
    //    If-Modified-Since -> 304 Not Modified promotes current == true with 0 JSON decode
    //    and 0 dirty disk rewrite when validators are unchanged!
    let mut b = CoreEngine::new(&plan, 22, test_host(vp)).unwrap();
    let mut scene_b = exact_scene::Snapshot::default();
    b.open_kept("/item/42", &image).unwrap();
    let (commit0, _) = apply_and_texts(&mut b, &mut scene_b);
    assert!(commit0.iter().any(|t| t == "Kept Title"));
    assert!(commit0.iter().any(|t| t == "pending"));
    assert!(commit0.iter().any(|t| t == "stale"));

    let work_b = b.take_work();
    assert_eq!(work_b.len(), 1);
    assert!(
        work_b[0]
            .headers
            .iter()
            .any(|(k, v)| k.eq_ignore_ascii_case("if-none-match") && v == "\"v1\""),
        "relaunch refresh must attach If-None-Match: {:?}",
        work_b[0].headers
    );
    assert!(
        work_b[0].headers.iter().any(|(k, v)| {
            k.eq_ignore_ascii_case("if-modified-since") && v == "Thu, 10 Dec 2026 00:00:00 GMT"
        }),
        "relaunch refresh must attach If-Modified-Since: {:?}",
        work_b[0].headers
    );

    // Deliver 0-byte 304 Not Modified with identical ETag -> promotes current == true, 0 dirty!
    assert_eq!(
        b.deliver(
            &work_b[0].capability,
            Reply::Response {
                status: 304,
                headers: vec![("ETag".into(), "\"v1\"".into())],
                body: Vec::new(),
            }
        ),
        Verdict::Accepted
    );
    let (commit1, _) = apply_and_texts(&mut b, &mut scene_b);
    assert!(commit1.iter().any(|t| t == "Kept Title"), "{commit1:?}");
    assert!(commit1.iter().any(|t| t == "ready"), "{commit1:?}");
    assert!(
        commit1.iter().any(|t| t == "current"),
        "304 must promote current(note) == true: {commit1:?}"
    );
    assert_eq!(
        b.take_kept(),
        None,
        "identical 304 must produce 0 dirty bytes (P1)"
    );

    // 3. 304 with Cache-Control: no-store promotes current == true AND scrubs disk entry!
    let mut c = CoreEngine::new(&plan, 23, test_host(vp)).unwrap();
    let mut scene_c = exact_scene::Snapshot::default();
    c.open_kept("/item/42", &image).unwrap();
    let _ = apply_and_texts(&mut c, &mut scene_c);
    let work_c = c.take_work();
    assert_eq!(
        c.deliver(
            &work_c[0].capability,
            Reply::Response {
                status: 304,
                headers: vec![("Cache-Control".into(), "no-store".into())],
                body: Vec::new(),
            }
        ),
        Verdict::Accepted
    );
    let (c_texts, _) = apply_and_texts(&mut c, &mut scene_c);
    assert!(c_texts.iter().any(|t| t == "Kept Title"));
    assert!(c_texts.iter().any(|t| t == "current"));
    let scrubbed_304 = c
        .take_kept()
        .expect("304 with no-store must scrub kept image");
    assert!(scrubbed_304.is_empty());

    // 4. W1 seed: unexpected 304 on cold boot (without kept validator) fails cleanly!
    let mut cold = CoreEngine::new(&plan, 24, test_host(vp)).unwrap();
    let mut scene_cold = exact_scene::Snapshot::default();
    cold.open("/item/42").unwrap();
    let _ = apply_and_texts(&mut cold, &mut scene_cold);
    let w_cold = cold.take_work();
    assert!(
        !w_cold[0]
            .headers
            .iter()
            .any(|(k, _)| k.eq_ignore_ascii_case("if-none-match")),
        "cold boot without kept image must not attach If-None-Match"
    );
    assert_eq!(
        cold.deliver(
            &w_cold[0].capability,
            Reply::Response {
                status: 304,
                headers: vec![],
                body: Vec::new(),
            }
        ),
        Verdict::Accepted
    );
    let (cold_texts, _) = apply_and_texts(&mut cold, &mut scene_cold);
    assert!(
        cold_texts.iter().any(|t| t == "stale"),
        "unexpected 304 must fail cleanly rather than promoting current: {cold_texts:?}"
    );

    // 5. W1 seed: control characters in ETag/Last-Modified are rejected fail-closed.
    assert_eq!(
        exact_core_plan::kept::valid_validator("\"bad\r\nX-Inject: 1\""),
        None
    );
    assert_eq!(
        exact_core_plan::kept::valid_validator("\"good-etag\"").as_deref(),
        Some("\"good-etag\"")
    );

    // 6. Verify GraphQL read-only POST in apps/shop sets Work.cacheable == true while
    //    mutations remain cacheable == false.
    let shop_path =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/shop/app.contract");
    let shop_plan = contract::compile_path(&shop_path).unwrap();
    let mut shop = CoreEngine::new(&shop_plan, 25, test_host(vp)).unwrap();
    shop.open("/").unwrap();
    let shop_work = shop.take_work();
    assert_eq!(shop_work.len(), 1);
    assert_eq!(shop_work[0].method, "POST");
    assert!(
        shop_work[0].cacheable,
        "apps/shop read-only GraphQL POST homeRaw must set Work.cacheable == true"
    );
}

/// A kept answer opens a guarded page without a connection. It ends with a refusal of the server.
#[test]
fn a_refusal_of_the_server_ends_a_kept_answer() {
    const APP: &str = r#"type Session = {
  signedIn: bool,
}
type News = {
  title: string,
}
source getSession() -> Session:
  url "https://notes.example/session"
source getNews() -> News:
  url "https://notes.example/news"
routes nav:
  home "/"
  account "/account"
    when session.signedIn else redirect login
  login "/login"
component App:
  resource session = getSession() as shape Session else empty() keep
  resource news = getNews() as shape News else empty(title="none") keep
  action again():
    refresh session
    refresh news
  view:
    column:
      text top(nav).name
      text news.title
      text current(session) || current(news) ? "current" : "stale"
      button "Again" press=again
"#;
    let plan = contract::compile(APP).unwrap();
    let vp = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let answer = |status: u16, body: &str| Reply::Response {
        status,
        headers: vec![],
        body: body.into(),
    };
    let deliver = |engine: &mut CoreEngine, reply: &Reply| {
        let work = engine.take_work();
        assert_eq!(work.len(), 2);
        for ask in work {
            let verdict = engine.deliver(&ask.capability, reply.clone());
            assert_eq!(verdict, Verdict::Accepted);
        }
    };
    let ready = answer(200, r#"{"signedIn":true,"title":"first"}"#);
    let opened = |image: &[u8]| {
        let mut engine = CoreEngine::new(&plan, 1, test_host(vp)).unwrap();
        engine.open_kept("/account", image).unwrap();
        (engine, exact_scene::Snapshot::default())
    };
    let shows = |texts: &[String], wanted: &[&str]| {
        for text in ["account", "login", "first", "none", "current", "stale"] {
            let shown = texts.iter().any(|t| t == text);
            assert_eq!(shown, wanted.contains(&text), "{text}: {texts:?}");
        }
    };
    let (mut first, mut scene) = opened(&[]);
    deliver(&mut first, &ready);
    let (texts, _) = apply_and_texts(&mut first, &mut scene);
    shows(&texts, &["account", "first", "current"]);
    let image = first.take_kept().unwrap();

    let offline = Reply::Failed {
        kind: FailureKind::Network,
        message: "offline".into(),
    };
    for failure in [offline, answer(500, "{}")] {
        let (mut engine, mut scene) = opened(&image);
        let (texts, _) = apply_and_texts(&mut engine, &mut scene);
        shows(&texts, &[]);
        deliver(&mut engine, &failure);
        let (texts, _) = apply_and_texts(&mut engine, &mut scene);
        shows(&texts, &["account", "first", "stale"]);
        assert_eq!(engine.take_kept(), None);
    }
    for status in [401, 403] {
        // A launch with the kept answers, and a session that has fresh ones.
        let (launch, launched) = opened(&image);
        let (mut session, mut shown) = opened(&[]);
        deliver(&mut session, &ready);
        session.take_kept().unwrap();
        assert_eq!(session.kept.as_ref().unwrap().sizes.len(), 2);
        let (_, buttons) = apply_and_texts(&mut session, &mut shown);
        session.post(Event::Press { node: buttons[0] });
        assert_eq!(session.run(), Verdict::Accepted);
        for (mut engine, mut scene) in [(launch, launched), (session, shown)] {
            deliver(&mut engine, &answer(status, "{}"));
            let (texts, buttons) = apply_and_texts(&mut engine, &mut scene);
            shows(&texts, &["login", "none", "stale"]);
            let image = engine.take_kept().expect("the kept answers are gone");
            assert!(image.is_empty());
            assert!(engine.kept.as_ref().unwrap().sizes.is_empty());
            // Asking again brings back nothing while the answer is on its way.
            engine.post(Event::Press { node: buttons[0] });
            assert_eq!(engine.run(), Verdict::Accepted);
            let (texts, _) = apply_and_texts(&mut engine, &mut scene);
            shows(&texts, &["login", "none", "stale"]);
        }
    }
}

/// `GUARD` and `REFUSED` stand for the guards, so that one app has them and another has none.
const SIGN_OUT: &str = r#"type Session = {
  admin: bool,
  signedIn: bool,
}
type Orders = {
  title: string,
}
source getSession() -> Session:
  url "https://notes.example/session"
source getOrders(of: string) -> Orders:
  url "https://notes.example/orders/{of}"
routes nav:
  tab home "/"
  tab account "/account"GUARD
  tab admin "/admin"REFUSED
  login "/login"
component App:
  resource session = getSession() as shape Session else empty() keep
  resource orders = getOrders("now") as shape Orders else empty(title="none") keep
  resource past = getOrders("past") when top(nav).name == "home" as shape Orders else empty(title="no past") keep
  action out():
    nav = reset(nav, "/login")
  action again():
    refresh session
    refresh orders
  action enter():
    nav = reset(nav, "/")
    refresh orders
  action open():
    nav = go(nav, "/")
  view:
    column navigationKey=`${top(nav).id}`:
      text top(nav).name
      text orders.title
      text past.title
      button "Out" press=out
      button "Again" press=again
      button "Enter" press=enter
      button "Open" press=open
"#;
const OUT: usize = 0;
const AGAIN: usize = 1;
const ENTER: usize = 2;
const OPEN: usize = 3;

struct SignOut {
    engine: CoreEngine,
    scene: exact_scene::Snapshot,
}

impl SignOut {
    fn plan(guards: bool) -> exact_plan::Plan {
        let guard = |on: &str| match guards {
            true => format!("\n    when session.{on} else redirect login"),
            false => String::new(),
        };
        let app = SIGN_OUT.replace("GUARD", &guard("signedIn"));
        contract::compile(&app.replace("REFUSED", &guard("admin"))).unwrap()
    }

    fn open(plan: &exact_plan::Plan, session: u64, image: &[u8]) -> Self {
        let vp = Viewport {
            width: 390.,
            height: 844.,
            font: 16.,
        };
        let mut engine = CoreEngine::new(plan, session, test_host(vp)).unwrap();
        engine.open_kept("/account", image).unwrap();
        let scene = exact_scene::Snapshot::default();
        Self { engine, scene }
    }

    fn texts(&mut self) -> Vec<String> {
        apply_and_texts(&mut self.engine, &mut self.scene).0
    }

    fn press(&mut self, button: usize) {
        let (_, buttons) = apply_and_texts(&mut self.engine, &mut self.scene);
        let node = buttons[button];
        self.engine.post(Event::Press { node });
        assert_eq!(self.engine.run(), Verdict::Accepted);
    }

    fn answer(&mut self, body: &str) {
        for ask in self.engine.take_work() {
            self.engine.deliver(&ask.capability, response(body));
        }
    }

    /// The new image and the names of its answers, if the host has one to write.
    fn kept(&mut self, plan: &exact_plan::Plan) -> Option<(Vec<u8>, Vec<String>)> {
        let image = self.engine.take_kept()?;
        if image.is_empty() {
            return Some((image, Vec::new()));
        }
        let kept = exact_core_plan::kept::KeptImage::decode(plan, &image).unwrap();
        Some((image, kept.entries.into_keys().collect()))
    }
}

fn response(body: &str) -> Reply {
    Reply::Response {
        status: 200,
        headers: vec![],
        body: body.into(),
    }
}

const FIRST: &str = r#"{"admin":true,"signedIn":true,"title":"first"}"#;

#[test]
fn a_reset_ends_every_kept_answer() {
    for case in ["no guard", "the app", "a guard", "another window"] {
        let plan = SignOut::plan(case != "no guard");
        let mut window = SignOut::open(&plan, 1, &[]);
        let app = ExactApp::new(&plan);
        window.engine.attach_app(app.clone(), true, || {});
        window.answer(FIRST);
        let (image, names) = window.kept(&plan).unwrap();
        assert_eq!(names, ["orders", "session"], "{case}");
        let sizes = |window: &SignOut| window.engine.kept.as_ref().unwrap().sizes.len();
        assert_ne!(sizes(&window), 0, "{case}");
        match case {
            // The guard of a tab that is not open refuses, and the engine resets the router.
            "a guard" => {
                window.press(AGAIN);
                window.answer(r#"{"admin":false,"signedIn":true,"title":"second"}"#);
            }
            "another window" => {
                let mut other = SignOut::open(&plan, 2, &image);
                other.engine.attach_app(app, false, || {});
                other.answer(FIRST);
                other.press(OUT);
                assert!(window.engine.sync_auth_fence());
            }
            _ => window.press(OUT),
        }
        assert_eq!(window.engine.url(), "/login", "{case}");
        assert_eq!(sizes(&window), 0, "{case}");
        let (image, names) = window.kept(&plan).expect("a changed image");
        assert!(names.is_empty(), "{case}: {names:?}");

        // The next launch has no connection.
        let mut next = SignOut::open(&plan, 3, &image);
        for ask in next.engine.take_work() {
            let reply = Reply::Failed {
                kind: FailureKind::Network,
                message: "offline".into(),
            };
            next.engine.deliver(&ask.capability, reply);
        }
        let place = if case == "no guard" {
            "account"
        } else {
            "login"
        };
        let texts = next.texts();
        assert!(texts.iter().any(|t| t == place), "{case}: {texts:?}");
        assert!(!texts.iter().any(|t| t == "first"), "{case}: {texts:?}");
    }
}

#[test]
fn an_answer_from_before_a_reset_is_not_kept() {
    for guards in [false, true] {
        let plan = SignOut::plan(guards);
        let mut window = SignOut::open(&plan, 1, &[]);
        window.answer(FIRST);
        window.press(AGAIN);
        let late = window.engine.take_work();
        assert_eq!(late.len(), 2);
        window.press(OUT);
        window.kept(&plan);
        for ask in late {
            window.engine.deliver(&ask.capability, response(FIRST));
        }
        assert_eq!(window.kept(&plan), None, "guards: {guards}");

        // A sign-in asks for the next person's answer in the action that resets.
        window.press(ENTER);
        window.answer(r#"{"admin":true,"signedIn":true,"title":"next"}"#);
        let (_, names) = window.kept(&plan).expect("a changed image");
        // The guards have asked for the session themselves.
        let asked = &["orders", "past", "session"][..if guards { 3 } else { 2 }];
        assert_eq!(names, asked, "guards: {guards}");
    }
}

#[test]
fn a_resource_that_opens_after_a_reset_starts_without_a_kept_answer() {
    for case in ["no reset", "the app", "another window"] {
        let plan = SignOut::plan(true);
        let mut first = SignOut::open(&plan, 1, &[]);
        first.answer(FIRST);
        first.press(OPEN);
        first.answer(r#"{"title":"old"}"#);
        let (image, _) = first.kept(&plan).unwrap();

        let mut window = SignOut::open(&plan, 2, &image);
        let app = ExactApp::new(&plan);
        window.engine.attach_app(app.clone(), true, || {});
        window.answer(FIRST);
        match case {
            "the app" => window.press(OUT),
            "another window" => {
                let mut other = SignOut::open(&plan, 3, &image);
                other.engine.attach_app(app, false, || {});
                other.answer(FIRST);
                other.press(OUT);
                assert!(window.engine.sync_auth_fence());
            }
            _ => {}
        }
        window.press(OPEN);
        let old = window.texts().iter().any(|t| t == "old");
        assert_eq!(old, case == "no reset", "{case}");
    }
}

/// Any window can be the last one, so the one that resets hands its host an empty image.
#[test]
fn a_reset_in_a_second_window_ends_the_kept_answers_of_the_app() {
    for (guards, main_open) in [(false, true), (false, false), (true, true), (true, false)] {
        let case = format!("guards: {guards}, main window open: {main_open}");
        let plan = SignOut::plan(guards);
        let app = ExactApp::new(&plan);
        let mut main = SignOut::open(&plan, 1, &[]);
        main.engine.attach_app(app.clone(), true, || {});
        main.answer(FIRST);
        let (image, _) = main.kept(&plan).unwrap();
        let mut other = SignOut::open(&plan, 2, &[]);
        other.engine.attach_app(app, false, || {});
        other.answer(FIRST);
        main.press(AGAIN);
        let late = main.engine.take_work();
        assert_eq!(late.len(), 2, "{case}");
        let mut main = main_open.then_some(main);

        other.press(OUT);
        assert_eq!(other.engine.take_kept(), Some(vec![]), "{case}");
        let Some(main) = &mut main else { continue };
        for ask in late {
            main.engine.deliver(&ask.capability, response(FIRST));
        }
        assert_eq!(main.engine.take_kept(), Some(vec![]), "{case}");
        if !guards {
            // This window asks again, perhaps before the server knows of the sign-out.
            main.answer(FIRST);
            let kept = main.kept(&plan);
            assert!(kept.is_none_or(|(image, _)| image.is_empty()), "{case}");
        }
        main.press(ENTER);
        main.answer(r#"{"admin":true,"signedIn":true,"title":"next"}"#);
        let (next, names) = main.kept(&plan).unwrap();
        assert_eq!(names.iter().any(|name| name == "session"), guards, "{case}");
        assert_ne!(next, image, "{case}");
    }
}

/// A server whose routes are POSTs that carry the person's token, where the second read needs
/// the scope that the first one answered.
const SIGNED_IN: &str = r#"type Opened = { kind: string, scope: string = "" }
type Job = { title: string }
type Jobs = { kind: string, rows: Job[]? }

api jobs:
  url "https://api.example"
  body json
  header "Authorization" "Bearer {token}"
  source open(token: string) -> Opened:
    post "/open"
    readonly
  source list(scope: string, token: string) -> Jobs:
    post "/jobs"
    readonly

component App:
  state token = "alice" persist
  resource opened = jobs.open(token) when token != "" keep
  resource listed = jobs.list(opened.scope, token) when opened.scope != "" keep
  view:
    column:
      for job in listed.rows ?? [] key=job.title:
        text job.title
"#;

const VIEWPORT: Viewport = Viewport {
    width: 390.,
    height: 844.,
    font: 16.,
};

/// Launch as `token`, which stands for the `persist` state that a host restores.
fn launched(session: u64, token: &str, image: &[u8]) -> (CoreEngine, Vec<String>) {
    let source = SIGNED_IN.replace("\"alice\"", &format!("\"{token}\""));
    let plan = contract::compile(&source).unwrap();
    let mut engine = CoreEngine::new(&plan, session, test_host(VIEWPORT)).unwrap();
    engine.open_kept("/", image).unwrap();
    let (texts, _) = apply_and_texts(&mut engine, &mut exact_scene::Snapshot::default());
    (engine, texts)
}

/// Answer the request to `path` with a reply that says `cache`.
fn answer(engine: &mut CoreEngine, path: &str, cache: &str, body: &str) {
    let work = engine.take_work();
    let asked = work.iter().find(|w| w.url.ends_with(path)).unwrap();
    let reply = Reply::Response {
        status: 200,
        headers: vec![("Cache-Control".into(), cache.into())],
        body: body.into(),
    };
    assert_eq!(engine.deliver(&asked.capability, reply), Verdict::Accepted);
}

const KEEP: &str = "private, no-cache";
const OPENED: &str = r#"{"kind":"Opened","scope":"s1"}"#;

#[test]
fn a_kept_answer_feeds_the_next_kept_request_and_only_for_the_same_person() {
    let (mut first, texts) = launched(1, "alice", b"");
    assert!(texts.is_empty(), "{texts:?}");
    answer(&mut first, "/open", KEEP, OPENED);
    let page = r#"{"kind":"Page","rows":[{"title":"Oak table"}]}"#;
    answer(&mut first, "/jobs", KEEP, page);
    let image = first.take_kept().unwrap();

    // Without a connection the first frame has the rows.
    let (mut offline, texts) = launched(2, "alice", &image);
    assert_eq!(texts, ["Oak table"]);

    // Another person, or nobody, sees none of them.
    for token in ["bob", ""] {
        let (_, texts) = launched(3, token, &image);
        assert!(texts.is_empty(), "{token}: {texts:?}");
    }

    // The person lost access meanwhile. The server's answer replaces the rows on screen, and
    // `no-store` deletes the stored ones.
    let gone = r#"{"kind":"Unavailable"}"#;
    answer(&mut offline, "/jobs", "no-store", gone);
    let image = offline.take_kept().unwrap();
    let (_, texts) = launched(4, "alice", &image);
    assert!(texts.is_empty(), "{texts:?}");
}

/// `SIGNED_IN` with a button that closes and opens the list's gate.
fn board(session: u64, image: &[u8]) -> SignOut {
    let gate = "state token = \"alice\" persist\n  state open = true persist";
    let source = SIGNED_IN
        .replace("state token = \"alice\" persist", gate)
        .replace("when opened", "when open && opened")
        .replace("  view:", "  action toggle:\n    open = !open\n  view:")
        .replace(
            "    column:\n",
            "    column:\n      button \"Board\" press=toggle\n",
        );
    let plan = contract::compile(&source).unwrap();
    let mut engine = CoreEngine::new(&plan, session, test_host(VIEWPORT)).unwrap();
    engine.open_kept("/", image).unwrap();
    let scene = exact_scene::Snapshot::default();
    SignOut { engine, scene }
}

/// The list had `reply` in a launch with an earlier one. Then its gate closed and opened again
/// without a connection. What this launch shows, and what the next one does.
#[track_caller]
fn reopened(status: u16, cache: &str, body: &str) -> [Vec<String>; 2] {
    let mut first = board(1, b"");
    answer(&mut first.engine, "/open", KEEP, OPENED);
    let page = r#"{"kind":"Page","rows":[{"title":"Oak table"}]}"#;
    answer(&mut first.engine, "/jobs", KEEP, page);
    let image = first.engine.take_kept().unwrap();

    let mut app = board(2, &image);
    assert_eq!(app.texts(), ["Board", "Oak table"]);
    let work = app.engine.take_work();
    let list = work.iter().find(|w| w.url.ends_with("/jobs")).unwrap();
    let reply = Reply::Response {
        status,
        headers: vec![("Cache-Control".into(), cache.into())],
        body: body.into(),
    };
    app.engine.deliver(&list.capability, reply);
    let image = app.engine.take_kept();
    app.press(0);
    assert_eq!(app.texts(), ["Board"], "the closed gate shows none");
    app.press(0);
    let mut next = board(3, &image.expect("the reply changed what is stored"));
    [app.texts(), next.texts()]
}

#[test]
fn a_withdrawn_answer_does_not_come_back_from_the_launch() {
    let none = [["Board"]; 2];
    let gone = r#"{"kind":"Unavailable"}"#;
    assert_eq!(reopened(200, "no-store", gone), none);
    assert_eq!(reopened(401, "no-store", "{}"), none);
    // The server withdraws the answer also with a body that this app cannot read.
    assert_eq!(reopened(200, "no-store", "<p>Closed</p>"), none);
}

/// The gate waits for its answer. The rows of the launch are older than those that it showed last.
#[test]
fn a_gate_that_opens_again_shows_no_older_rows() {
    let page = r#"{"kind":"Page","rows":[{"title":"Pine shelf"}]}"#;
    let [here, next] = reopened(200, KEEP, page);
    assert_eq!(here, ["Board"]);
    assert_eq!(next, ["Board", "Pine shelf"]);
}

/// The 401 closes the `when` of the list, whose own ask then ends without an answer.
#[test]
fn a_refusal_deletes_the_rows_that_waited_for_the_refused_answer() {
    for status in [401, 403] {
        let mut app = board(1, b"");
        answer(&mut app.engine, "/open", KEEP, OPENED);
        let page = r#"{"kind":"Page","rows":[{"title":"Oak table"}]}"#;
        answer(&mut app.engine, "/jobs", KEEP, page);
        let image = app.engine.take_kept().unwrap();
        let mut app = board(2, &image);
        let work = app.engine.take_work();
        let open = work.iter().find(|w| w.url.ends_with("/open")).unwrap();
        let reply = Reply::Response {
            status,
            headers: vec![],
            body: b"{}".to_vec(),
        };
        app.engine.deliver(&open.capability, reply);
        assert_eq!(app.engine.take_kept(), Some(vec![]), "{status}");
    }
}

/// The second window opened without the stored image, and its first request is refused.
#[test]
fn a_refusal_in_a_second_window_deletes_what_the_first_one_stored() {
    let mut main = board(1, b"");
    let mut other = board(2, b"");
    let app = ExactApp::new(&main.engine.plan);
    main.engine.attach_app(app.clone(), true, || {});
    other.engine.attach_app(app, false, || {});
    answer(&mut main.engine, "/open", KEEP, OPENED);
    assert!(!main.engine.take_kept().unwrap().is_empty());
    let work = other.engine.take_work();
    let refused = Reply::Response {
        status: 401,
        headers: vec![],
        body: b"{}".to_vec(),
    };
    other.engine.deliver(&work[0].capability, refused);
    assert_eq!(other.engine.take_kept(), Some(vec![]));
}

/// RFC 9110 13.1.2: a met `If-None-Match` gives a `POST` 412, which is a failure.
#[test]
fn only_a_get_asks_whether_the_stored_answer_still_holds() {
    let mut first = board(1, b"");
    let work = first.engine.take_work();
    let reply = Reply::Response {
        status: 200,
        headers: vec![("ETag".into(), "\"1\"".into())],
        body: OPENED.into(),
    };
    first.engine.deliver(&work[0].capability, reply);
    let image = first.engine.take_kept().unwrap();
    let work = board(2, &image).engine.take_work();
    let headers = &work[0].headers;
    assert!(work[0].url.ends_with("/open"));
    assert!(
        headers.iter().all(|(k, _)| k != "If-None-Match"),
        "{headers:?}"
    );
}

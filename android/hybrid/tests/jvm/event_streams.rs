//! The readers of declared streams (LLP 1016.000 D12, D15) against servers in the test process.
use super::*;

const HOST: &str = "app/src/main/java/exact/android";

/// Each copy has its own package, so the JVM loads it beside the others.
#[test]
#[ignore = "compiles the Android reader of event_streams with kotlinc and runs it on the JVM"]
fn a_stream_reaches_the_engine_in_order_and_each_seed_is_refused() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let android_jar = tools::android_jar(36, true);
    let root = repo_root().join("android/hybrid");
    let stage = tempfile::tempdir().unwrap();
    let sources = ["EventStreams.kt", "SocketStream.kt"];
    let read = |file| fs::read_to_string(root.join(HOST).join("streams").join(file)).unwrap();
    let sources = sources.map(|file| (file, read(file)));
    let seeds = [
        ("real", "", "", ""),
        (
            "compressed",
            "the server gets the headers of the request and no wish for gzip",
            "\"identity\"",
            "\"gzip\"",
        ),
        (
            "following",
            "a redirect ends the stream",
            "instanceFollowRedirects = false",
            "instanceFollowRedirects = true",
        ),
        (
            "flooding",
            "the engine takes one small part at a time",
            "                taken.acquire()\n",
            "",
        ),
        (
            "patient",
            "a server that never ends its headers is silent",
            "if (started) return host.input(id, IDLE, 0, ByteArray(0))",
            "if (started) return",
        ),
        (
            "deaf",
            "each byte renews the time that a server may be silent",
            "        hear()\n        taken.release()",
            "        taken.release()",
        ),
        (
            "hasty",
            "a connection waits before it opens and can be stopped until then",
            "SystemClock.elapsedRealtime() + wait",
            "SystemClock.elapsedRealtime()",
        ),
        (
            "waiting",
            "a wake ends the current wait and leaves the next wait alone",
            "        open.values.forEach(StreamConnection::retryNow)\n",
            "",
        ),
        (
            "asleep",
            "an app that slept hears once that the stream was silent",
            "kind in CLOSED..FAILED && due",
            "false && due",
        ),
        (
            "lingering",
            "a stopped stream closes its socket and says nothing more",
            "        close()\n        taken.release()",
            "        taken.release()",
        ),
        (
            "chatty",
            "a stopped stream closes its socket and says nothing more",
            "        if (!host.holds(this)) return@execute\n",
            "",
        ),
        (
            "greedy",
            "the engine takes one message at a time",
            "            taken.acquire()\n            if",
            "            if",
        ),
        (
            "mute",
            "a socket echoes text, answers a ping and hears the end",
            "frames.putFirst(Frame(PONG, body))",
            "Unit",
        ),
        (
            "unasked",
            "only the echo of a ping keeps a quiet socket open",
            "        frames.put(Frame(PING, token))\n",
            "",
        ),
        (
            "soothed",
            "only the echo of a ping keeps a quiet socket open",
            " && ping.contentEquals(body)",
            "",
        ),
        (
            "abrupt",
            "a stopped socket closes with 1000 and says nothing more",
            "        end(1000)\n",
            "        tcp.close()\n",
        ),
        (
            "gullible",
            "a server that proves nothing or takes no subprotocol is no WebSocket",
            "answer(\"Sec-WebSocket-Accept\") != Base64.getEncoder().encodeToString(proof) ||",
            "proof.isEmpty() ||",
        ),
        (
            "boundless",
            "a message that no other connection can repair is refused",
            "0..(LONGEST - held)",
            "0..Int.MAX_VALUE",
        ),
        (
            "redialing",
            "a socket tries each address of its host until it is stopped",
            "            if (cancelled) throw EOFException()\n            try",
            "            try",
        ),
        (
            "restless",
            "a socket that waits to open sets no timer for a ping",
            "if (started) next(left) else left",
            "next(left)",
        ),
        (
            "endless",
            "each address of a host has a limit of its own",
            "maxOf(1, idle / addresses.size)",
            "idle / addresses.size",
        ),
        (
            "unlimited",
            "a server that stalls before the opening ends the wait, and a quiet one after it does not",
            "        socket.soTimeout = idle\n",
            "",
        ),
        (
            "impatient",
            "a server that stalls before the opening ends the wait, and a quiet one after it does not",
            "        socket.soTimeout = 0\n",
            "",
        ),
        (
            "garbled",
            "nothing follows a frame that left in part",
            "whole = whole && ",
            "whole = ",
        ),
        (
            "rude",
            "a stopped TLS socket sends its close frame and then ends TLS",
            "        runCatching { socket.close() }\n",
            "        runCatching { tcp.close() }\n",
        ),
        (
            "stuck",
            "a stop ends a write that the server does not take",
            "        host.later({ runCatching { tcp.close() } }, GOODBYE)\n",
            "",
        ),
        (
            "prefixed",
            "a server that proves nothing or takes no subprotocol is no WebSocket",
            "lines[0].split(' ').take(2) != listOf(\"HTTP/1.1\", \"101\")",
            "!lines[0].startsWith(\"HTTP/1.1 101\")",
        ),
        (
            "exposed",
            "a cleartext socket needs the permission of the app",
            "!secure && !Net",
            "false && !Net",
        ),
        (
            "trusting",
            "a certificate must name the host",
            "endpointIdentificationAlgorithm = \"HTTPS\"",
            "endpointIdentificationAlgorithm = null",
        ),
    ];
    let mut compile = kotlinc();
    compile
        .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
        .arg(std::env::join_paths([&stdlib, &android_jar]).unwrap());
    for (name, _, from, to) in seeds {
        let places = sources.iter().map(|(_, text)| text.matches(from).count());
        assert!(name == "real" || places.sum::<usize>() == 1, "{name}");
        let package = format!("package exact.android.{name}\n\nimport exact.android.*\n");
        for (file, text) in &sources {
            let copy = text.replacen(from, to, usize::from(name != "real"));
            let copy = copy.replacen("package exact.android\n", &package, 1);
            // The test names the addresses of a host and can act before a later one is dialed.
            let copy = copy
                .replace("InetAddress.getAllByName(", "Dial.addresses(")
                .replace(
                    "if (at > 0) tcp = Socket()",
                    "if (at > 0) tcp = Dial.again()",
                );
            let staged = stage.path().join(format!("{name}{file}"));
            fs::write(&staged, copy).unwrap();
            compile.arg(staged);
        }
    }
    let tests = root.join("tests/jvm/streams");
    let jar = stage.path().join("streams.jar");
    run_checked(
        compile
            .args(
                ["SystemClock", "NetworkSecurityPolicy"]
                    .map(|name| tests.join(name).with_extension("kt")),
            )
            .args(
                ["EventStreamsTest", "SocketStreamTest"]
                    .map(|name| tests.join(name).with_extension("kt")),
            )
            .arg("-d")
            .arg(&jar),
        "kotlinc EventStreams",
    );
    // The certificate names only `localhost`, and only this process trusts it.
    let store = stage.path().join("localhost.p12");
    run_checked(
        jdk.command("keytool")
            .args(["-genkeypair", "-alias", "localhost", "-keyalg", "EC"])
            .args(["-dname", "CN=localhost", "-ext", "san=dns:localhost"])
            .args(["-storetype", "PKCS12", "-storepass", "changeit"])
            .arg("-keystore")
            .arg(&store),
        "keytool",
    );
    let stores = ["keyStore", "trustStore"].map(|kind| {
        let store = store.display();
        [
            format!("-Djavax.net.ssl.{kind}={store}"),
            format!("-Djavax.net.ssl.{kind}Password=changeit"),
        ]
    });
    let stdout = run_checked(
        jdk.command("java")
            // A TLS end without its closing alert fails the read of the server.
            .arg("-Dcom.sun.net.ssl.requireCloseNotify=true")
            .args(stores.as_flattened())
            .arg("-cp")
            .arg(std::env::join_paths([&jar, &stdlib, &android_jar]).unwrap())
            .arg("exact.android.EventStreamsTest")
            .args(seeds[1..].iter().flat_map(|(name, case, ..)| [name, case])),
        "java EventStreamsTest",
    );
    let receipt = format!("EventStreamsTest passed; refused {} seeds", seeds.len() - 1);
    assert!(stdout.lines().any(|line| line == receipt), "{stdout}");
}

/// Another application can start the activity, which then has no shared app to give the rows to.
#[test]
fn an_activity_without_a_shared_app_makes_and_ends_its_own() {
    let host = repo_root().join("android/hybrid").join(HOST);
    let activity = fs::read_to_string(host.join("ExactActivity.kt")).unwrap();
    for step in [
        "const val OWNS_APP = EXACT_OPEN_URL || EVENT_STREAMS || COLLECTION",
        "EXACT_OPEN_URL -> urlApp(plan, appHost?.sharedAppHandle(plan))",
        "appHost != null -> appHost.sharedAppHandle(plan)",
        "OWNS_APP -> Native.appCreate(plan)",
        "if (OWNS_APP && appHost == null) {\n            check(!ROOT_SETTINGS)",
        "if (OWNS_APP && application !is ExactAppHost) {",
    ] {
        assert!(activity.contains(step), "ExactActivity.kt lacks `{step}`");
    }
}

/// The activity compiles against either file, so both declare the same functions.
#[test]
fn the_stub_declares_what_the_reader_declares() {
    let host = repo_root().join("android/hybrid").join(HOST);
    let declared = |file: &str| -> Vec<String> {
        let source = fs::read_to_string(host.join(file)).unwrap();
        let outer = source.lines().filter(|line| line.starts_with("internal "));
        let mut names: Vec<_> = outer
            .filter(|line| line.contains("fun ") || line.contains("const "))
            .map(|line| {
                let line = line.replace("inline ", "").replace("StreamSlot.", "");
                let line = line.replace("EventStreams.", "");
                line.split([':', '{', '='])
                    .next()
                    .unwrap()
                    .trim()
                    .to_owned()
            })
            .collect();
        names.sort();
        names
    };
    let mut real = declared("streams/EventStreams.kt");
    // The class has these two as members.
    real.extend(["internal fun close()".into(), "internal fun wake()".into()]);
    real.sort();
    assert_eq!(declared("EventStreamsStub.kt"), real);
}

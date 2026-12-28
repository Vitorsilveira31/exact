use super::*;

#[test]
fn seeded_declared_http_failure_reason_uses_only_the_selected_string() {
    let send = r#"api demo:
  url "https://posts.example"
  refusal "error"
  source add() -> string:
    post "/posts"
    pointer "/data"
  source edit() -> string:
    patch "/posts"
    refusal "code"
  source remove() -> string:
    delete "/posts"
    refusal none

component App:
  mutation result as shape string
  action add:
    send result = demo.add()
  action edit:
    send result = demo.edit()
  action remove:
    send result = demo.remove()
  view:
    column:
      button("Add", press=add, testId="add")
      button("Edit", press=edit, testId="edit")
      button("Remove", press=remove, testId="remove")
      text(match failure(result) { case some(f) => `${f.code}|${f.reason}`, case none => "none" }, testId="why")
"#;
    let read = REFUSAL_READ.replace("  pointer \"/data\"\n", "");
    let cases = [
        (
            r#"{"status":"error","error":"not_available"}"#,
            "not_available",
        ),
        (r#"{"detail":"Not allowed."}"#, ""),
        (r#"{"code":"not_available"}"#, ""),
        (r#"{"reason":"not_available"}"#, "not_available"),
        (
            r#"{"status":"error","error":"Already there.","reason":"duplicate"}"#,
            "duplicate",
        ),
        (r#"{"code":"unrelated","data":{"error":"nested"}}"#, ""),
        (r#"{"reason":"","error":"closed"}"#, "closed"),
        (r#"{"reason":42,"error":"busy"}"#, "busy"),
        (r#"{"error":"closed","reason":"gone"}"#, "gone"),
        (r#"{"error":"first","error":"last"}"#, "last"),
        (
            r#"{"reason":"first","error":"fallback","reason":null}"#,
            "fallback",
        ),
        ("{}", ""),
        ("", ""),
        (r#"["x"]"#, ""),
        (r#""x""#, ""),
        (r#"{"error":23}"#, ""),
        (r#"{"error":false}"#, ""),
        (r#"{"error":{"reason":"nested"}}"#, ""),
        (r#"{"error":["nested"]}"#, ""),
        (r#"{"error":null}"#, ""),
        (r#"{"error":""}"#, ""),
        (r#"[{"error":"nested"}]"#, ""),
        (r#"{"error":"invalid"}x"#, ""),
    ];
    let check = |source: &str, status: u16, field: &str| {
        let configured = source.replace("refusal \"error\"", &format!("refusal \"{field}\""));
        let plain = source
            .lines()
            .filter(|line| !line.trim().starts_with("refusal "))
            .collect::<Vec<_>>()
            .join("\n");
        let mut steps = Vec::new();
        let mut expected = Vec::new();
        let mut renamed = Vec::new();
        let mut ask = |button: &str, body: &str, reason: &str, key: &str| {
            let reply = expected.len();
            if reply > 0 || status == 409 {
                steps.push(json!({"press":button}));
                renamed.push(json!({"press":button}));
            }
            let answer = |raw: &str| json!({"reply":reply,"status":status,"rawBody":raw,"pollute":body=="{}"});
            steps.push(answer(body));
            let value = serde_json::from_str::<Value>(body).unwrap_or_default();
            let builtin = value["reason"].as_str().is_some_and(|s| !s.is_empty());
            renamed.push(if builtin || key.is_empty() {
                answer(body)
            } else {
                let raw = body.replace(r#""reason":"#, r#""unused":"#);
                answer(&raw.replace(&format!(r#""{key}":"#), r#""reason":"#))
            });
            let code = if reason.is_empty() { "error" } else { reason };
            expected.push((steps.len(), format!("{code}|{reason}")));
        };
        let button = if status == 409 { "add" } else { "again" };
        for (body, reason) in cases {
            let named = body.replace(r#""error":"#, &format!(r#""{field}":"#));
            ask(button, &named, reason, field);
        }
        if status == 409 {
            for (body, _) in &cases[..5] {
                let data: Value = serde_json::from_str(body).unwrap();
                let reason = data["reason"].as_str();
                let code = data["code"].as_str();
                ask("edit", body, reason.or(code).unwrap_or(""), "code");
                ask("remove", body, reason.unwrap_or(""), "");
            }
        }
        let frames = failure_frames(&configured, json!(steps));
        // Renamed answers are the same whatever the field was called, so one field compares them.
        if field == "error" {
            assert_eq!(frames, failure_frames(&plain, json!(renamed)), "{status}");
        }
        if status == 409 {
            let html = mounted_html(&configured, MOUNTED_APP, true);
            let inherited = r#"["demo__add"]:"\u0065\u0072\u0072\u006f\u0072""#;
            for (from, to) in [
                (
                    "read('reason')||(field?read(field):'')",
                    "(field?read(field):'')||read('reason')",
                ),
                ("Object.hasOwn(data,k)&&", ""),
                ("JSON.parse(body)", "JSON.parse(body).data"),
                ("typeof data[k]==='string'?data[k]", "true?String(data[k])"),
                (inherited, r#"["demo__add"]:null"#),
                (
                    inherited,
                    r#"["demo__add"]:"error",["demo__remove"]:"error""#,
                ),
            ] {
                let page = json!({"html":html.replacen(from, to, 1), "steps":steps, "ids":["why"]});
                assert_ne!(hostless(&page).unwrap()["frames"], frames, "{from} -> {to}");
            }
        }
        for (index, want) in expected {
            assert_eq!(frames[index]["why"], want, "{}", steps[index - 1]);
        }
    };
    std::thread::scope(|scope| {
        for field in ["error", "toString", "0", "échec"] {
            let read = read.as_str();
            scope.spawn(move || check(read, 404, field));
        }
        check(send, 409, "error");
    });
}

/// Each pointer has its own source on one page, and all of them answer like the engine.
#[test]
fn seeded_declared_http_failure_reason_follows_a_json_pointer() {
    let cases = [
        (
            "/error/code",
            r#"{"error":{"code":"not_available","message":"Gone."}}"#,
            "not_available",
        ),
        (
            "/error/code",
            r#"{"error":{"code":"gone"},"reason":"duplicate"}"#,
            "duplicate",
        ),
        (
            "/error/code",
            r#"{"error":{"code":"closed"},"reason":""}"#,
            "closed",
        ),
        ("/error/code", "{}", ""),
        ("/error/code", r#"{"code":"top"}"#, ""),
        ("/error/code", r#"{"error":"gone"}"#, ""),
        ("/error/code", r#"{"error":null}"#, ""),
        ("/error/code", r#"{"error":[{"code":"gone"}]}"#, ""),
        ("/error/code", r#"{"error":{"code":7}}"#, ""),
        ("/error/code", r#"{"error":{"code":""}}"#, ""),
        ("/error/code", r#"{"error":{"code":{"code":"deep"}}}"#, ""),
        (
            "/error/code",
            r#"{"error":{"code":"first"},"error":{"code":"last"}}"#,
            "last",
        ),
        (
            "/error/code",
            r#"{"error":{"code":"first"},"error":{}}"#,
            "",
        ),
        ("/error/code", r#"{"error":{"code":"invalid"}}x"#, ""),
        ("/error/code", "", ""),
        ("/error", r#"{"error":"flat"}"#, "flat"),
        ("/reason/code", r#"{"reason":{"code":"inside"}}"#, "inside"),
        (
            "/errors/0/code",
            r#"{"errors":[{"code":"one"},{"code":"two"}]}"#,
            "one",
        ),
        ("/errors/0/code", r#"{"errors":[]}"#, ""),
        (
            "/errors/0/code",
            r#"{"errors":{"0":{"code":"member"}}}"#,
            "member",
        ),
        ("/errors/00/code", r#"{"errors":[{"code":"one"}]}"#, ""),
        ("/errors/length", r#"{"errors":["one"]}"#, ""),
        ("/0/code", r#"[{"code":"listed"}]"#, "listed"),
        (
            "/a~1b/~0c/~01",
            r#"{"a/b":{"~c":{"~1":"escaped"}}}"#,
            "escaped",
        ),
        ("/a.b/échec", r#"{"a.b":{"échec":"dotted"}}"#, "dotted"),
        // The publisher uses these texts as markers.
        ("/*}else{*/x", r#"{"*}else{*":{"x":"mark"}}"#, "mark"),
        (
            "/*refusal-path{*/x",
            r#"{"*refusal-path{*":{"x":"mark"}}"#,
            "mark",
        ),
        ("/*}refusal*/x", r#"{"*}refusal*":{"x":"mark"}}"#, "mark"),
        (
            "/function snapshot(",
            r#"{"function snapshot(":"mark"}"#,
            "mark",
        ),
        (
            "/data-exact-route-requests",
            r#"{"data-exact-route-requests":"mark"}"#,
            "mark",
        ),
        ("/</script>", r#"{"<":{"script>":"mark"}}"#, "mark"),
    ];
    let mut pointers = cases.map(|(pointer, ..)| pointer).to_vec();
    pointers.dedup();
    // The plain name on the `api` shares the page with the pointers that replace it.
    let mut source = "api demo:\n  url \"https://posts.example\"\n  refusal \"error\"\n  source plain() -> string:\n    post \"/posts\"\n".to_owned();
    let mut actions = "  action plain:\n    send result = demo.plain()\n".to_owned();
    let mut buttons = "      button(\"Send\", press=plain, testId=\"plain\")\n".to_owned();
    for (i, pointer) in pointers.iter().enumerate() {
        source += &format!(
            "  source s{i}() -> string:\n    post \"/posts\"\n    refusal {}\n",
            json!(pointer)
        );
        actions += &format!("  action s{i}:\n    send result = demo.s{i}()\n");
        buttons += &format!("      button(\"Send\", press=s{i}, testId=\"s{i}\")\n");
    }
    source += &format!("component App:\n  mutation result as shape string\n{actions}  view:\n    column:\n{buttons}      text(match failure(result) {{ case some(f) => `${{f.code}}|${{f.reason}}`, case none => \"none\" }}, testId=\"why\")\n");
    let mut asked = cases
        .map(|(pointer, body, reason)| {
            let at = pointers.iter().position(|p| *p == pointer).unwrap();
            (format!("s{at}"), body, reason)
        })
        .to_vec();
    asked.push(("plain".into(), r#"{"error":"named"}"#, "named"));
    asked.push(("plain".into(), r#"{"error":{"code":"nested"}}"#, ""));
    let mut steps = Vec::new();
    for (i, (button, body, _)) in asked.iter().enumerate() {
        steps.push(json!({"press":button}));
        steps.push(json!({"reply":i,"status":409,"rawBody":body,"pollute":*body=="{}"}));
    }
    let frames = failure_frames(&source, json!(steps));
    for (i, (_, body, reason)) in asked.iter().enumerate() {
        let code = if reason.is_empty() { "error" } else { reason };
        assert_eq!(
            frames[2 * i + 2]["why"],
            format!("{code}|{reason}"),
            "{body}"
        );
    }
    let html = mounted_html(&source, MOUNTED_APP, true);
    for (from, to) in [
        ("field[0]==='/'?at(field):", ""),
        (".replaceAll('~1','/').replaceAll('~0','~')", ""),
        ("typeof value==='string'?value:''", "String(value)"),
    ] {
        assert!(html.contains(from), "{from}");
        let page = json!({"html":html.replacen(from, to, 1), "steps":steps, "ids":["why"]});
        assert_ne!(hostless(&page).unwrap()["frames"], frames, "{from}");
    }

    // One reader serves the answer and the error when a source has both pointers.
    let read = REFUSAL_READ.replace("\"error\"", "\"/error/code\"");
    let steps = json!([{"reply":0,"status":404,"body":{"error":{"code":"gone"},"data":"private"}},
        {"press":"again"},{"reply":1,"body":{"error":{"code":"ignored"},"data":"accepted"}}]);
    for (source, readers) in [
        (read.clone(), 1),
        (read.replace("  pointer \"/data\"\n", ""), 1),
        (REFUSAL_READ.replace("  pointer \"/data\"\n", ""), 0),
    ] {
        let html = mounted_html(&source, MOUNTED_APP, false);
        assert_eq!(html.matches("function $pointer(").count(), readers);
        if readers == 1 {
            assert_eq!(
                failure_frames(&source, steps.clone())[1]["why"],
                "gone|gone"
            );
        }
    }
}

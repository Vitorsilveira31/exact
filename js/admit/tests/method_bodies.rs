//! A package may read a host global inside any function, also where the token scan sees none.
use exact_js_admit::*;

fn admit(src: &str, origin: ModuleOrigin) -> AdmissionReport {
    admit_source(src, origin, GrantedCapabilities::default())
}

#[test]
fn a_method_of_a_package_traps_as_a_function_does() {
    for global in [
        "window.name",
        "Date.now()",
        "Math.random()",
        "setTimeout(f)",
    ] {
        for shape in [
            "export class A { m() { return READ; } }",
            "export class A { static async *m(a, b = 1) { if (a) { yield READ; } } }",
            "export class A { constructor() { this.now = READ; } }",
            "export class A { get now() { return READ; } }",
            "export class A { #m() { return READ; } }",
            "export class A { class() { return READ; } }",
            "export class A { f = () => READ; }",
            "export const a = { with() { return READ; }, get process() { return READ; } };",
            "export const a = { class: 1 }; export function g() { return READ; }",
            "export const a = b.class; export function g() { return READ; }",
            "export const a = () => READ;",
            "export const a = (get = () => READ) => get();",
        ] {
            let src = shape.replace("READ", global);
            let report = admit(&src, ModuleOrigin::NodeModules);
            assert!(report.passed_after_trap_rewrite(), "{src}: {report:?}");
            assert!(!report.admitted_traps.is_empty(), "{src}");
            let (out, _) =
                admit_and_rewrite_traps(&src, ModuleOrigin::NodeModules, Default::default())
                    .unwrap();
            assert!(
                out.contains("new function(){throw new ReferenceError("),
                "{out}"
            );
            assert!(!admit(&src, ModuleOrigin::AppAuthored).passed(), "{src}");
        }
    }
}

#[test]
fn a_trap_takes_the_place_of_the_read_alone() {
    let package = |src: &str| {
        admit_and_rewrite_traps(src, ModuleOrigin::NodeModules, Default::default())
            .unwrap_or_else(|report| panic!("{src}: {report:?}"))
            .0
    };
    let trap = |what: &str| {
        format!("new function(){{throw new ReferenceError(\"Native code may not read {what}\")}}()")
    };
    // `new` takes the trap for its constructor. A trap that began with a parenthesis would call
    // what the line before it ends with.
    assert_eq!(
        package("class A { constructor() { this.at = new Date(); } }"),
        format!(
            "class A {{ constructor() {{ this.at = new {}(); }} }}",
            trap("`Date` without the `clock` grant")
        )
    );
    assert_eq!(
        package("class A { m(a) { if (a) b()\nwindow.alert() } }"),
        format!(
            "class A {{ m(a) {{ if (a) b()\n{}.alert() }} }}",
            trap("`window`")
        )
    );
    let src = "class A { m() { return { setTimeout(f) { f(); } }; } }";
    let report = admit(src, ModuleOrigin::NodeModules);
    assert!(report.admitted_traps.is_empty(), "{report:?}");
}

#[test]
fn code_of_a_package_that_runs_as_it_loads_stays_refused() {
    for src in [
        "class A { static now = window.name; }",
        "class A { static { window.name; } }",
        "class A { static { if (a) { window.name; } } }",
        "class A { [window.name]() { return 1; } }",
        "class A { m(a = window.name) { return a; } }",
        "class A extends window.Base { m() { return 1; } }",
        "const a = { m() { return 1; }, now: window.name };",
        "const a = b.class; { if (a) { window.name; } }",
        "const a = { m() { return 1; } }; if (a) { window.name; }",
        "switch (a) { case 1: { if (b) { window.name; } } }",
        // An assignment to a global has no place for a throw.
        "class A { m() { window = 1; } }",
        "class A { m() { return [...window]; } }",
        "class A { m() { window++; } }",
        "class A { m() { [window] = [1]; } }",
    ] {
        let report = admit(src, ModuleOrigin::NodeModules);
        let refused: Vec<_> = report.findings.iter().map(|f| &f.symbol).collect();
        assert_eq!(refused, ["window"], "{src}");
        assert!(report.admitted_traps.is_empty(), "{src}");
    }
}

#[test]
fn a_function_that_runs_as_the_package_loads_is_no_deferral() {
    let check = |src: &str, refused: bool| {
        let report = admit(src, ModuleOrigin::NodeModules);
        assert_eq!(report.findings.len(), usize::from(refused), "{src}");
        assert_eq!(report.admitted_traps.len(), usize::from(!refused), "{src}");
    };
    for src in [
        "(() => READ)();",
        "(() => { return READ; })();",
        "const a = (() => READ)();",
        "(function () { const a = 1; return READ; })();",
        "!function () { READ; }();",
        "(function () { READ; }).call(this);",
        "(() => { (() => READ)(); })();",
        "(() => { if (READ) return 1; })();",
        "(() => { try { READ; } finally { a(); } })();",
        "(() => { const f = () => { return 1; }; READ; })();",
        "(() => { class A { static a = READ; } })();",
        "new (function () { this.a = READ; })();",
        "(() => READ)()?.a;",
    ] {
        for global in ["window.name", "Date.now()", "Math.random()"] {
            check(&src.replace("READ", global), true);
        }
    }
    for src in [
        // The function is only kept, passed on or called by one that is.
        "export const a = () => window.name;",
        "export const a = { m() { return window.name; } };",
        "a(() => window.name);",
        "(() => () => window.name)();",
        "export function f() { return (() => window.name)(); }",
        "(() => { class A { a = window.name; } })();",
        // Calling these starts no body, or rejects a promise.
        "(function* () { yield window.name; })();",
        "(async () => window.name)();",
        // The package can hold the read behind a test, or recover from the throw.
        "(() => { if (a) window.name; })();",
        "(() => a ? window.name : 1)();",
        "(() => a && window.name)();",
        "(() => { try { return window.name; } catch { return 1; } })();",
        "(() => { if (!a) return 1; return window.name; })();",
        "(() => { for (const b of a) window.name; })();",
        "(() => { a?.b(window.name); })();",
    ] {
        check(src, false);
    }
}

#[test]
fn a_trap_names_the_grant_that_admits_its_call() {
    let grants = |clock, crypto_random| GrantedCapabilities {
        clock,
        crypto_random,
        timers: false,
    };
    for (read, grant) in [
        ("Date.now()", Some("clock")),
        ("new Date()", Some("clock")),
        ("crypto.randomUUID()", Some("crypto.random")),
        ("crypto.getRandomValues(a)", Some("crypto.random")),
        ("crypto.subtle.digest('SHA-256', a)", Some("crypto.random")),
        ("Math.random()", Some("crypto.random")),
        ("(0, Math.random)()", None),
        ("Math.valueOf()", None),
        ("crypto.subtle.encrypt(a)", None),
        ("crypto.randomBytes(1)", None),
        ("setTimeout(a)", None),
        ("window.name", None),
    ] {
        let src = format!("export function run(a) {{ return {read}; }}");
        let bundle = Bundle::confined_stateless(&src).unwrap();
        let admit = |grants| {
            let admitted = bundle.admit_segment(0..src.len(), ModuleOrigin::NodeModules, grants);
            admitted.unwrap().0
        };
        let denied = admit(grants(false, false));
        match grant {
            Some(grant) => {
                let named = format!(" without the `{grant}` grant\")");
                assert!(denied.contains(&named), "{denied}");
                let given = grants(grant == "clock", grant == "crypto.random");
                assert_eq!(admit(given), src);
            }
            None => {
                assert!(denied.contains("may not read"), "{denied}");
                assert!(!denied.contains("grant"), "{denied}");
                assert_eq!(admit(grants(true, true)), denied);
            }
        }
    }
    // Output that every host can load never admits the call.
    let src = "export function run() { return Math.random(); }";
    let (shared, _) =
        admit_and_rewrite_traps(src, ModuleOrigin::NodeModules, grants(false, false)).unwrap();
    assert!(!shared.contains("grant"), "{shared}");
}

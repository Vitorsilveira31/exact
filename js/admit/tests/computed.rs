use exact_js_admit::{Bundle, GrantedCapabilities, ModuleOrigin::*};

#[test]
fn method_and_field_keys_keep_shared_admission() {
    for src in [
        r#"({ [flag ? "start" : "stop"]() {} })"#,
        "({ [n - 1]() {} })",
        "({ [Symbol.iterator]() {} })",
        "class C { [k] = 1 }",
        "class C { [k]() {} }",
    ] {
        for origin in [AppAuthored, NodeModules] {
            for bundle in [Bundle::new(src), Bundle::confined_stateless(src).unwrap()] {
                let result = bundle.admit_segment(0..src.len(), origin, Default::default());
                assert!(result.is_ok(), "{src} {origin:?} {result:?}");
            }
        }
    }
}

#[test]
fn app_uses_shared_diagnostics() {
    for src in ["x[k]", "({[k]:v})", "o.constructor", "o[k].constructor"] {
        let check = |b: Bundle<'_>| {
            b.admit_segment(0..src.len(), AppAuthored, Default::default())
                .unwrap_err()
        };
        assert_eq!(
            check(Bundle::new(src)),
            check(Bundle::confined_stateless(src).unwrap())
        );
    }
}

#[test]
fn key_lists_require_a_locale_provider() {
    let grants = GrantedCapabilities {
        clock: true,
        ..Default::default()
    };
    for src in [
        r#"const methods = ["toLocaleDateString", "toLocaleTimeString"]; new Date(ms)[methods[i]]("fr-FR")"#,
        r#"var methods = ["toString", "toLocaleDateString"]; new Date(ms)[methods[i]]("fr-FR")"#,
        r#"const m = ["toLocaleDateString"]; d[m[i]].call(d, "fr-FR")"#,
        r#"n[["toString", "toLocaleString"][i]]()"#,
        r#"const key = ["toString", "toLocaleString"][i]; key + "=" + n[key]()"#,
    ] {
        let bundle = Bundle::confined_stateless(src).unwrap();
        assert!(bundle
            .admit_segment(0..src.len(), AppAuthored, grants)
            .is_err());
        bundle
            .admit_segment(0..src.len(), NodeModules, grants)
            .unwrap();
        let finding = bundle.intl().1.expect(src);
        assert!(finding.symbol.starts_with("toLocale"), "{finding:?}");
        assert!(finding.reason.contains("formatDate"));
    }
}

#[test]
fn uncertain_method_lists_need_a_provider() {
    let read = r#"const m = ["toLocaleString"]; n[m[i]]"#;
    assert_eq!(
        Bundle::confined_stateless(read).unwrap().intl(),
        (true, None)
    );
    for src in [
        r#"const m = []; m.push("toLocaleDateString"); d[m[i]]()"#,
        r#"let m = ["toString"]; m = ["toLocaleTimeString"]; d[m[i]]()"#,
        r#"const m = ["toString"]; m[i] = name; const key = m[i]; d[key]()"#,
        r#"const m = ["toString"]; function f(m) { return d[m[i]]() }"#,
        r#"const m = [name]; d[m[i]]()"#,
        "d[k]?.apply(d, args)",
        "d[k]['call'](d)",
        "const Symbol = custom; d[Symbol()]()",
        "Symbol = custom; d[Symbol()]()",
        r#"const Symbol = custom; const key = Symbol.for("x"); d[key]()"#,
    ] {
        let bundle = Bundle::confined_stateless(src).unwrap();
        bundle
            .admit_segment(0..src.len(), NodeModules, Default::default())
            .unwrap();
        assert!(bundle.intl().1.expect(src).reason.contains("formatDate"));
    }
    for src in [
        r#"const m = ["toString", "valueOf"]; const key = m[i]; d[key]()"#,
        r#"var key = Symbol.for("x"); d[key]()"#,
        r#"const m = [name]; d[m[i]]"#,
    ] {
        let bundle = Bundle::confined_stateless(src).unwrap();
        assert_eq!(bundle.intl(), (false, None), "{src}");
    }
}

#[test]
fn symbol_keys_cannot_select_a_formatter() {
    for src in ["d[Symbol()]()", "const k = Symbol('x'); d[k].call(d)"] {
        let bundle = Bundle::confined_stateless(src).unwrap();
        bundle
            .admit_segment(0..src.len(), NodeModules, Default::default())
            .unwrap();
        assert_eq!(bundle.intl(), (false, None), "{src}");
    }
}

#[test]
fn confined_data_and_disabled_compiler_stay_in_the_guest() {
    for src in [
        "function probe(){let F = Function; return new F('')}",
        "var t; (t = globalThis).__zod_globalConfig ?? (t.__zod_globalConfig = {});",
        "const registry = globalThis.__zod_globalRegistry",
    ] {
        let run = |bundle: Bundle<'_>, origin| {
            bundle
                .admit_segment(0..src.len(), origin, Default::default())
                .map(|(_, report)| report.runtime_keys)
        };
        assert!(run(Bundle::new(src), NodeModules).is_err());
        assert!(run(Bundle::confined_stateless(src).unwrap(), AppAuthored).is_err());
        assert_eq!(
            run(Bundle::confined_stateless(src).unwrap(), NodeModules).unwrap(),
            [1],
            "{src}"
        );
    }
    for src in [
        "new Function('')",
        "function probe(){return Function('')}",
        "function probe(){let F = Function; return F}",
        "const registry = globalThis.crypto",
        "const clock = globalThis.__ibex_now_ms",
        "const t = globalThis; t.__zod_globalConfig",
        "globalThis.__zod_globalConfig()",
        "var t; (t = globalThis).__zod_globalRegistry ?? (t.crypto = {});",
        "var t; (t = globalThis).__zod_globalConfig ?? (t.__zod_globalConfig = {}); leak(t)",
        "function f(t){ (t = globalThis).__zod_globalConfig ?? (t.__zod_globalConfig = {}) }",
    ] {
        assert!(
            Bundle::confined_stateless(src)
                .unwrap()
                .admit_segment(0..src.len(), NodeModules, Default::default())
                .is_err(),
            "{src}"
        );
    }
}

#[test]
fn private_arrow_dispatch_needs_no_locale_provider() {
    let dispatch =
        "const f = () => 1, g = x => () => x, table = {a: f, b: g(2), c: () => 3}; table[k]?.()";
    assert_eq!(
        Bundle::confined_stateless(dispatch).unwrap().intl(),
        (false, None)
    );
    for src in [
        "const t = {a: () => 1}; leak(t); t[k]()",
        "const t = {a: f}; t[k]()",
        "const t = {a() {return this}}; t[k]()",
        "const t = {__proto__: x}; t[k]()",
        "const t = {a: () => 1}; t[k].call(n)",
        "const t = { ...obj }; t[k]()",
    ] {
        Bundle::confined_stateless(src)
            .unwrap()
            .intl()
            .1
            .expect(src);
    }
}

use exact_js_admit::*;

#[test]
fn unpaired_surrogate_escapes_are_admitted_in_strings_alone() {
    for origin in [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules] {
        let admit = |src: &str| admit_source(src, origin, GrantedCapabilities::default());
        for literal in [
            r#""\uD800""#,
            r#""\uDFFF""#,
            r#""\u{D800}""#,
            r#""\uD800\u0041""#,
            r#""\uD835\uDC00""#,
            r#""\u{0000000061}""#,
            r"`\uDC00${c}\uD800`",
        ] {
            let src = format!("export function f(c) {{ return c >= {literal}; }}");
            let report = admit(&src);
            assert!(report.passed(), "{literal} {origin:?}: {report:?}");
            let report = admit(&format!("{src} eval(\"1\");"));
            assert!(
                !report.passed_after_trap_rewrite(),
                "{literal} hides eval from {origin:?}"
            );
        }
        assert!(admit(r"export const \u{0000000061}\u{1D400} = 1;").passed());
        let hidden = admit(r"export const r = \u{00000065}val('1');");
        assert_eq!(hidden.findings[0].symbol, "eval");
        for malformed in [
            r#"const s = "\u{110000}";"#,
            r#"const s = "\uD800\uZZZZ";"#,
            r"const a\uD800 = 1;",
            r"const \uD835\uDC00 = 1;",
            r"const \u{+61} = 1;",
            r"const \u+061 = 1;",
            r"const \u{} = 1;",
            r#"const s = "\u{+61}";"#,
            r#"const s = "\x+6";"#,
        ] {
            let report = admit(malformed);
            assert!(
                !report.passed_after_trap_rewrite(),
                "{malformed} {origin:?}: {report:?}"
            );
        }
    }
}

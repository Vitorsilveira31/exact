use exact_js_admit::*;

fn admit(src: &str, origin: ModuleOrigin) -> AdmissionReport {
    admit_source(src, origin, GrantedCapabilities::default())
}

fn refuses_eval(src: &str) {
    for origin in [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules] {
        let report = admit(src, origin);
        assert!(
            report.findings.iter().any(|f| f.symbol == "eval"),
            "{origin:?} hides eval in {src}: {report:?}"
        );
    }
}

#[test]
fn a_private_name_spelled_as_a_keyword_is_an_operand() {
    for name in [
        "return", "typeof", "in", "void", "delete", "case", "of", "await", "yield",
    ] {
        refuses_eval(&format!(
            "class A {{ #{name} = 4; m() {{ return this.#{name} / eval(\"2\") / 1; }} }}"
        ));
        refuses_eval(&format!(
            "class A {{ #{name} = 4; m() {{ return this.#{name}++ / eval(\"2\") / 1; }} }}"
        ));
    }
    for name in ["if", "while", "for", "with"] {
        refuses_eval(&format!(
            "class A {{ #{name}() {{ return 1; }} m() {{ return this.#{name}(1) / eval(\"2\") / 1; }} }}"
        ));
    }
    refuses_eval("class A { #x = 4; m() { return this.#x / eval(\"2\") / 1; } }");
    for name in ["x", "return", "in", "of", "yield", "await"] {
        let src = format!(
            "export class A {{ #{name} = Math.abs; async m(k) {{ return this.#{name}[k]; }} }}"
        );
        let report = admit(&src, ModuleOrigin::AppAuthored);
        assert!(
            report.findings.iter().any(|f| f.symbol == "[<dynamic>]"),
            "{src}: {report:?}"
        );
    }
    // `of` after a line break in a function body is a variable, also inside a `for` header.
    for name in ["#return", "x"] {
        for body in [
            "this.#for(() => { BODY });",
            "for (let f = () => { BODY };;) f();",
        ] {
            let body = body.replace("BODY", &format!("this.{name}\nof[k]"));
            let src =
                format!("export class A {{ #return = 1; #for = Math.abs; m(of, k) {{ {body} }} }}");
            let report = admit(&src, ModuleOrigin::AppAuthored);
            assert!(
                report.findings.iter().any(|f| f.symbol == "[<dynamic>]"),
                "{src}: {report:?}"
            );
        }
    }
    let src = "export class A { #return = 1; m(k) { for (this.#return of [k]) k(); } }";
    let report = admit(src, ModuleOrigin::AppAuthored);
    assert!(report.passed(), "{src}: {report:?}");
    for origin in [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules] {
        let report = admit(
            "export class A { #return = 4; m() { return this.#return / 2; } }",
            origin,
        );
        assert!(report.passed(), "{origin:?}: {report:?}");
    }
}

#[test]
fn a_for_await_header_ends_before_a_statement() {
    refuses_eval("export const y = [1];\nfor await (const x of y) /'/; eval(\"40+2\"); //'\n");
    refuses_eval(
        "export async function f(y) { for await (const x of y) /'/; return eval(\"40+2\"); //'\n}\n",
    );
    refuses_eval("export const y = [1];\nfor (const x of y) /'/; eval(\"40+2\"); //'\n");
    // A property named `for` can end the line before an await expression.
    refuses_eval("const a = { for: 8 }, x = 2;\na.for\nawait (x) / eval(\"2\") / 1;");
    refuses_eval("class A { #for = 8; async m(x) { this.#for\nawait (x) / eval(\"2\") / 1; } }");
    for origin in [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules] {
        let src = "export async function f(y) { let n = 0; for await (const x of y) /x/.test(x) && n++; return n; }";
        assert!(admit(src, origin).passed(), "{origin:?}");
        let src = "export async function g(y) { return (await (y)) / 2; }";
        assert!(admit(src, origin).passed(), "{origin:?}");
    }
}

#[test]
fn a_string_may_hold_a_line_or_paragraph_separator() {
    for origin in [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules] {
        for src in [
            "export const a = \"x\u{2028}y\";",
            "export const a = 'x\u{2029}y';",
            "export const a = `x\u{2028}y`;",
        ] {
            let report = admit(src, origin);
            assert!(report.passed(), "{origin:?} {src:?}: {report:?}");
        }
        for src in ["export const a = \"x\ny\";", "export const a = 'x\ry';"] {
            assert!(!admit(src, origin).passed(), "{origin:?} {src:?}");
        }
        let hidden = "export const a = \"x\u{2028}\"; eval(\"1\");";
        assert!(admit(hidden, origin)
            .findings
            .iter()
            .any(|f| f.symbol == "eval" && f.line == 2));
    }
}

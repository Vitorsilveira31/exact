//! A word after `#` names a private class element, whatever global or keyword it spells.
use exact_js_admit::*;

const ORIGINS: [ModuleOrigin; 2] = [ModuleOrigin::AppAuthored, ModuleOrigin::NodeModules];

fn admit(src: &str, origin: ModuleOrigin) -> AdmissionReport {
    admit_source(src, origin, GrantedCapabilities::default())
}

/// The refused symbols and the lines they are on.
fn refused(src: &str, origin: ModuleOrigin) -> Vec<(String, usize)> {
    let report = admit(src, origin);
    let found = report.findings.into_iter();
    found.map(|f| (f.symbol, f.line)).collect()
}

#[test]
fn a_private_name_may_spell_a_global_or_a_keyword() {
    for name in [
        "window",
        "process",
        "Math",
        "Date",
        "crypto",
        "setTimeout",
        "setInterval",
        "globalThis",
        "eval",
        "Function",
        "require",
        "import",
        "with",
        "new",
        "class",
        "function",
        "async",
        "typeof",
        r"\u0077indow",
    ] {
        let field = format!(
            "export class A {{
  #{name} = 1;
  read(o) {{ return this.#{name} + o.#{name} + o?.#{name} + typeof o.#{name}; }}
  write(o) {{ this.#{name} = 2; o.#{name}++; [o.#{name}] = [3]; }}
  static is(o) {{ return #{name} in o; }}
}}"
        );
        let method = format!(
            "export class A {{
  #{name}(x) {{ return x; }}
  call(o, x) {{ return this.#{name}(x) + o.#{name}(\"fs\") + o?.#{name}(x); }}
}}"
        );
        for src in [field, method] {
            // In a package a read inside a function is a trap, which cannot follow `#`.
            let inner = format!("export function f() {{ {} }}", src.replace("export ", ""));
            for origin in ORIGINS {
                for src in [&src, &inner] {
                    let report = admit(src, origin);
                    assert!(report.passed(), "{origin:?} {src}: {report:?}");
                    let (out, _) =
                        admit_and_rewrite_traps(src, origin, Default::default()).unwrap();
                    assert_eq!(&out, src, "{origin:?}");
                }
            }
        }
    }
}

#[test]
fn a_private_name_hides_nothing_beside_it() {
    for (src, symbol, line) in [
        ("class A { #f = 1; m(o) { o.#f\neval(\"1\"); } }", "eval", 2),
        ("class A { #window\neval = 1 }", "eval", 2),
        ("class A { #window =\nwindow; }", "window", 2),
        (
            "class A { #new = 1; m() { this.#new\nFunction(\"1\"); } }",
            "Function",
            2,
        ),
        (
            "class A { #window = 1; m(k) { return this\n.#window[k]; } }",
            "[<dynamic>]",
            2,
        ),
        (
            "class A { #window = 1; m() { return this\n.#window.constructor; } }",
            ".constructor",
            2,
        ),
        (
            "class A { #import = 1; m(x) { this.#import\nimport(x); } }",
            "import(...)",
            2,
        ),
    ] {
        for origin in ORIGINS {
            let expected = [(symbol.to_owned(), line)];
            assert_eq!(refused(src, origin), expected, "{origin:?} {src}");
        }
    }
}

#[test]
fn a_name_spelled_typeof_probes_nothing() {
    for origin in ORIGINS {
        for name in [".typeof", ".#typeof"] {
            let src = format!("class A {{ #typeof = 1; m(a) {{ a{name}\nDate = 2; }} }}");
            assert_eq!(refused(&src, origin), [("Date".to_owned(), 2)], "{src}");
        }
    }
}

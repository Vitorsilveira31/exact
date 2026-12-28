//! TypeScript syntax that leaves no trace at run time.

use super::*;

#[test]
fn seeded_typescript_index_needs_a_runtime_proof() {
    check_entry(
        "function read(i: number) { return a[i] } type R = ReturnType<typeof read>; read(1)",
    )
    .unwrap();
    let check = |body: &str| {
        let src = format!("export function read(a: any, k: any, n: number) {{ {body} }}");
        check_entry(&src)
    };
    for body in [
        "const i: number = 1; return a[i];",
        "const i = 1 as number; return a[i as any];",
        "let i = 0; i = 2 satisfies number; return a[i!];",
        "return a[<number>(n * 2)];",
        "return <string[]>{ 0: [] }[0];",
        "<any>function() {}[0];",
        "<any>class {}[0];",
        "return a![a!.length - 1];",
        "return [![k], !![k], ![k]];",
    ] {
        assert_eq!(check(body), Ok(()), "{body}");
    }
    for body in [
        "return a[n];",
        "return a[k as number];",
        "return a[<number>k];",
        "return <any>{}[k];",
        "return <string[]>{ rows: [] }[k];",
        "return typeof <string[]>{ rows: [] }[k];",
        "<any>function() {}[k];",
        "<any>class {}[k];",
        "if (a) <any>async function() {}[k];",
        "return a[k!];",
        "return a![k];",
        "return a.b!![k];",
        "return a[k satisfies number];",
        "return a[(k as number) + 1];",
        "const i = k as number; return a[i];",
        "const i: number = k; return a[i];",
        "let i = 0; i = k as number; return a[i];",
        "let i = 0; (i as any) = k; return a[i];",
        "let i = 0; (<any>i) = k; return a[i];",
        "let i = 0; i! = k; return a[i];",
        "let i = 0; (i satisfies any) = k; return a[i];",
        "let i = 0; [i as any] = [k]; return a[i];",
        "let i = 0; ({ x: i as any } = k); return a[i];",
        "let i = 0; for ((i as any) of k) a[i];",
        "enum E { i = k } return a[E.i];",
    ] {
        assert_eq!(check(body), Err("[<dynamic>]".into()), "{body}");
    }
    for module in [
        "declare const i = 0; export const read = (a: any) => a[i];",
        "const i = 0; enum E { i = 'x' as any } enum E { b = a[i] }",
        "const i = 0; namespace N { export let i: any = 'x'; } namespace N { a[i]; }",
        "const i = 0; function read(k: any) { return a[k] } namespace N { export const i = 'constructor' } namespace N { read(i) }",
        "namespace N { export let i = 0; export const read = (a: any) => a[i]; } (N as any).i = 'x';",
    ] {
        let finding = check_standalone(module, GrantedCapabilities::default()).unwrap_err();
        assert_eq!(finding.symbol, "[<dynamic>]", "{module}");
    }
}

/// A type's member names and indexes are not reads. The value beside it still is.
#[test]
fn seeded_typescript_types_are_not_runtime_reads() {
    for (declaration, expression) in [
        (
            "interface Post { id: number; content: string; [key: string]: any }",
            "p as Post",
        ),
        (
            "export type Box = { left: number; top: number };",
            "p satisfies Box & { top: number }",
        ),
        (
            "const rows = [1]; type Row = (typeof rows)[number];",
            "<Row | { content: string }>p",
        ),
        ("type Rows = string[];", "p as Rows[number]"),
        ("import type { content } from './types'", "p"),
        ("import { type content, a } from './types';", "p"),
        ("export type { content } from './types'", "p"),
        ("export { type content, a } from './types';", "p"),
        ("export type * as content from './types'", "p"),
        (
            "function same<T extends { parent: T[] }>(t: T) { return t; }",
            "same<any[]>(p)",
        ),
        (
            "type Make = Function;",
            "new Map<string, Function>(p) as { window: Make }",
        ),
    ] {
        let source = |read: &str| {
            format!("{declaration}\nexport function read(p: any, k: any) {{ return {read}; }}")
        };
        assert_eq!(check_entry(&source(expression)), Ok(()), "{expression}");
        for (read, symbol) in [
            (format!("[{expression}, content]"), "content"),
            (format!("({expression})[k]"), "[<dynamic>]"),
            (format!("[{expression}, p.constructor]"), ".constructor"),
        ] {
            assert_eq!(check_entry(&source(&read)), Err(symbol.into()), "{read}");
        }
    }
    let value = "import { content } from './types';";
    assert_eq!(check_entry(value), Err("content".into()));
}

#[test]
fn seeded_typescript_entry_needs_no_colon() {
    for expr in [
        "[1] as number[]",
        "Array<Function>(1)",
        "Array<typeof document.title>(1)",
    ] {
        let src = format!("export const run = () => {expr};");
        assert_eq!(check_entry(&src), Ok(()), "{src}");
    }
    let src = "type Part = string[][number]\nexport const run = () => parts[0];";
    assert_eq!(check_entry(src), Ok(()));
    assert_eq!(
        check_entry(&src.replace("[0]", "[k]")),
        Err("[<dynamic>]".into())
    );
    let read = "export const run = () => Array<typeof document.title>(document.title);";
    assert_eq!(check_entry(read), Err("document".into()));
    // The same tokens in emitted JavaScript compare values.
    let js = "export const run = () => Array<typeof document.title>(1);";
    let report = admit_source(js, ModuleOrigin::AppAuthored, Default::default());
    assert!(
        report.findings.iter().any(|f| f.symbol == "document"),
        "{report:?}"
    );
}

#[test]
fn seeded_typescript_typeof_requires_a_bare_name() {
    for expr in [
        "typeof window! !== 'undefined' && window!.title",
        "typeof <any>window",
        "typeof <any>window.title",
        "typeof window!",
        "typeof window! === 'undefined'",
        "typeof window! == 'undefined' && window.title",
        "typeof window!.title",
        "typeof window!![0]",
        "typeof window !== 'undefined' && window.title!.extra",
    ] {
        let src = format!("export const read = () => {expr}");
        let finding = check_standalone(&src, Default::default()).expect_err(expr);
        assert_eq!(finding.symbol, "window", "{expr}");
        let module = admit_source(&src, ModuleOrigin::AppAuthored, Default::default());
        assert_eq!(module.findings.first(), Some(&finding), "{expr}");
    }
    let guarded = "export const read = () => typeof window !== 'undefined' && window!.title;";
    check_standalone(guarded, Default::default()).unwrap();
}

#[test]
fn seeded_typescript_array_elements_are_not_property_keys() {
    for key in ["constructor", "eval", "Function", "require"] {
        let array = format!(r#"["{key}"]"#);
        assert_eq!(
            check_entry(&format!("const names: string[] = {array};")),
            Ok(())
        );
        assert_eq!(check_entry(&format!("const read = a!{array};")), Err(array));
    }
}

/// Without semicolons, erasing a type must not join the code on its two sides.
#[test]
fn seeded_typescript_erased_types_end_their_statement() {
    for before in [
        "a\ninterface Row { id: string }",
        "a\ntype Row = { id: string }",
        "a\ntype Row = { id: string };",
        "const b = a as { id: string }",
        "const b = a satisfies { id: string }",
        "let b: { id: string }",
    ] {
        let source =
            |next: &str| format!("export function read(a: any, k: any) {{ {before}\n{next} }}");
        for next in ["[a].length", "[a, k] = [k, a]"] {
            assert_eq!(check_entry(&source(next)), Ok(()), "{before} {next}");
        }
        for next in ["[a[k]].length", "[a][k]", "[a[k]] = [1]"] {
            let found = check_entry(&source(next));
            assert_eq!(found, Err("[<dynamic>]".into()), "{before} {next}");
        }
    }
    let dynamic = Err("[<dynamic>]".into());
    for (next, expected) in [
        ("![a].length", Ok(())),
        ("![a][k]", dynamic),
        (
            "interface Row {}\ntypeof window !== 'undefined' && window.x",
            Ok(()),
        ),
        ("interface Row {}\nwindow.x", Err("window".into())),
    ] {
        let source = format!("export function read(a: any, k: any) {{ a()\n{next} }}");
        assert_eq!(check_entry(&source), expected, "{next}");
    }
}

#[test]
fn seeded_typescript_assertions_preserve_guards() {
    for op in ["as", "satisfies"] {
        let before = format!("const b = a {op} {{ id: string }}\n");
        let guard = "typeof window !== 'undefined' && window.x";
        assert_eq!(check_entry(&format!("{before}{guard}")), Ok(()), "{op}");
        for read in ["window.x", "!typeof window !== 'undefined' && window.x"] {
            assert_eq!(
                check_entry(&format!("{before}{read}")),
                Err("window".into()),
                "{op} {read}"
            );
        }
        let test = format!("typeof window {op} string !== 'undefined' && window.x");
        assert_eq!(check_entry(&test), Ok(()), "{op}");
    }
}

/// Only a declaration that survives type erasure hides a host global.
#[test]
fn seeded_typescript_local_names_must_exist_at_run_time() {
    let report = |src: &str| admit_source(src, ModuleOrigin::AppAuthored, Default::default());
    for name in ["top", "document", "crypto"] {
        let named = |src: &str| src.replace('$', name);
        for src in [
            "export function read(): string { const $ = 'x'; return $; }",
            "export function read($: string): string { return $.trim(); }",
            "export function read({ $ }: { size: number }) { return { $ }; }",
            "export function read(a: any) { try { a(); } catch ($: any) { return $.message; } }",
            "class $ { id: number = 1; } export const made = new $();",
            "function $(a: string): string; function $(a: any) { return a; } export const r = $('');",
            "interface $ { size: number } const $ = { size: 1 }; export const size = $.size;",
            "enum Edge { $, other } export const edge: number = Edge.$;",
            "import { $ } from 'x'; export const size: number = $.size;",
            "import $ from 'x'; export const size: number = $.size;",
            "import * as $ from 'x'; export const size: number = $.size;",
            "import { $ as a } from 'x'; export const size = a.size;",
            "import { type $, a } from 'x'; export const size = a.size;",
            "import type { $ } from 'x'; import { a } from 'x'; export const size = a.size;",
            "import type * as $ from 'x'; export const size = 1;",
            "export type * from 'node:fs'; export type * as $ from 'x'; export const size = 1;",
        ] {
            let src = named(src);
            assert!(report(&src).passed(), "{src}: {:?}", report(&src));
        }
        for src in [
            "declare const $: any;",
            "declare let $: any;",
            "declare var $: any;",
            "declare function $(): any;",
            "declare class $ { static size: number }",
            "declare enum $ { size }",
            "declare namespace $ { const size: number }",
            "declare global { const $: any; }",
            "function $(): any;",
            "interface $ { size: number }",
            "type $ = { size: number };",
            "namespace $ { export type Size = number; }",
            "import type $ from 'x';",
            "import { type $ } from 'x';",
            "import type { $ } from 'x';",
            "import $ = Size.Of;",
            "{ const $: any = 1; }",
            "function other($: number) {}",
            "function other<$>(a: number) {}",
            "namespace N { export const $: any = 1; }",
            "enum Edge { $, other }",
        ] {
            // The read is on its own line, so its finding is not the declaration's.
            let src = named(&format!("{src}\nexport const read = () => $.size;"));
            assert!(
                report(&src)
                    .findings
                    .iter()
                    .any(|f| f.line == 2 && f.symbol.split('.').next() == Some(name)),
                "{src}: {:?}",
                report(&src)
            );
        }
        for src in [
            "const $: any = 1; namespace N { export declare const $: any; } namespace N { $.size; }",
            "const $: any = 1; enum E { a = $.size }",
            "enum E { $ = 1 } enum E { a = $ }",
            "class A { constructor(private $: string) {} }",
        ] {
            let src = named(src);
            assert!(!report(&src).passed(), "{src}");
        }
    }
}

#[test]
fn seeded_an_asserted_type_guards_no_read() {
    let symbols = |src: &str| {
        let report = admit_source(src, ModuleOrigin::AppAuthored, Default::default());
        report
            .findings
            .iter()
            .map(|finding| finding.symbol.clone())
            .collect::<Vec<_>>()
    };
    for operator in ["as", "satisfies"] {
        for operand in ["x", "x()", "x[0]", "'x'", "1", "`x`", "{}"] {
            let body = format!(
                "({operand} {operator} () => typeof navigator !== \"undefined\" && navigator.x)"
            );
            for parameter in ["x", "x: any"] {
                let src = format!("export const y = ({parameter}) => {body};");
                assert_eq!(symbols(&src), ["navigator"], "{src}");
            }
        }
    }
    for src in [
        "export const y = (x) => x as window;",
        "export const y = () => typeof navigator !== \"undefined\" && navigator.x;",
        "import { x as y } from 'a'; export { y as z }; export const n = typeof navigator !== \"undefined\" && navigator.x;",
        "import * as y from 'a'; import b, { default as c } from 'a'; export * as d from 'a';",
    ] {
        assert_eq!(symbols(src), [""; 0], "{src}");
    }
}

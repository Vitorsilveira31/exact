//! What the checker and the bundler refuse, and the place that each refusal names.

use super::*;

#[test]
fn corpus_refusal_missing_export() {
    let Some(tools) = resolve_tools_or_skip("corpus_refusal_missing_export") else {
        return;
    };
    let dir = corpus_dir("refusal-missing-export");
    let before: Vec<_> = std::fs::read_dir(&dir)
        .unwrap()
        .map(|e| e.unwrap().file_name())
        .collect();
    let (dts, sources) = compile_contract_seam(&dir.join("app.contract"));
    let req = BuildRequest {
        app_dir: &dir,
        entry_file: "app.ts",
        contract_dts: &dts,
        expected_sources: &sources,
        dep_root: None,
        grants: GrantedCapabilities::default(),
        mode: BuildMode::Release,
    };
    let err = build(&tools, &req).unwrap_err();
    assert_eq!(err.code(), "contract-ts-typecheck");
    assert!(err.to_string().contains("greet"), "{err}");

    // Even if dev skips typecheck, bundling refuses the missing export by name.
    let dev = BuildRequest {
        mode: BuildMode::Development {
            skip_typecheck: true,
        },
        ..req
    };
    let err2 = build(&tools, &dev).unwrap_err();
    assert_eq!(err2.code(), "contract-ts-exports");
    assert!(err2.to_string().contains("greet"), "{err2}");

    let after: Vec<_> = std::fs::read_dir(&dir)
        .unwrap()
        .map(|e| e.unwrap().file_name())
        .collect();
    assert_eq!(before, after, "refusal must emit nothing in app_dir");
}

#[test]
fn corpus_refusal_wrong_param_type() {
    let Some(tools) = resolve_tools_or_skip("corpus_refusal_wrong_param_type") else {
        return;
    };
    let dir = corpus_dir("refusal-wrong-param-type");
    let (dts, sources) = compile_contract_seam(&dir.join("app.contract"));
    let request = BuildRequest {
        app_dir: &dir,
        entry_file: "app.ts",
        contract_dts: &dts,
        expected_sources: &sources,
        dep_root: None,
        grants: Default::default(),
        mode: BuildMode::Release,
    };
    for mode in [
        BuildMode::Release,
        BuildMode::Development {
            skip_typecheck: false,
        },
    ] {
        let err = build(
            &tools,
            &BuildRequest {
                mode,
                ..request.clone()
            },
        )
        .unwrap_err();
        assert_eq!(err.code(), "contract-ts-typecheck");
        let location = err
            .location
            .as_ref()
            .expect("a mismatch points to the authored export");
        assert_eq!(location.file, dir.join("app.ts"));
        assert_eq!((location.line, location.col), (1, 17));
        let msg = err.to_string();
        assert!(msg.contains("string") && msg.contains("number"), "{msg}");
        assert!(!msg.contains("__exact_check.ts"), "{msg}");
    }
    let built = build(
        &tools,
        &BuildRequest {
            mode: BuildMode::Development {
                skip_typecheck: true,
            },
            ..request
        },
    )
    .expect("only explicit development skip accepts wrong parameter types");
    assert!(built.manifest.tools.checker.is_none());
    let json: serde_json::Value = serde_json::from_str(&built.manifest_json).unwrap();
    assert!(json["tools"]
        .get("checker")
        .is_some_and(serde_json::Value::is_null));
}

#[test]
fn corpus_refusal_misspelled_field_required_and_extra() {
    let Some(tools) = resolve_tools_or_skip("corpus_refusal_misspelled_field") else {
        return;
    };
    let dir = corpus_dir("refusal-misspelled-field");
    let (dts, sources) = compile_contract_seam(&dir.join("app.contract"));
    let err = build(
        &tools,
        &BuildRequest {
            app_dir: &dir,
            entry_file: "app.ts",
            contract_dts: &dts,
            expected_sources: &sources,
            dep_root: None,
            grants: GrantedCapabilities::default(),
            mode: BuildMode::Release,
        },
    )
    .unwrap_err();
    assert_eq!(err.code(), "contract-ts-typecheck");
    let msg = err.to_string();
    assert!(msg.contains("count"), "{msg}");

    // Also test an excess misspelled field when all required fields are present (LLP 1198.001 D2).
    let tmp = tempfile::tempdir().unwrap();
    std::fs::write(
        tmp.path().join("app.ts"),
        "export function loadItem(id: string) { return { id, count: 1, label: null, lable: \"x\" }; }\n",
    )
    .unwrap();
    let err_extra = build(
        &tools,
        &BuildRequest {
            app_dir: tmp.path(),
            entry_file: "app.ts",
            contract_dts: &dts,
            expected_sources: &sources,
            dep_root: None,
            grants: GrantedCapabilities::default(),
            mode: BuildMode::Release,
        },
    )
    .unwrap_err();
    assert_eq!(err_extra.code(), "contract-ts-typecheck");
    assert!(err_extra.to_string().contains("lable"), "{err_extra}");

    std::fs::write(
        tmp.path().join("app.ts"),
        "interface Item { id: string; count: number; label: null; lable: string }\n\
         export function loadItem(id: string): Item { return { id, count: 1, label: null, lable: 'x' }; }\n",
    )
    .unwrap();
    let err = build(
        &tools,
        &BuildRequest {
            app_dir: tmp.path(),
            entry_file: "app.ts",
            contract_dts: &dts,
            expected_sources: &sources,
            dep_root: None,
            grants: GrantedCapabilities::default(),
            mode: BuildMode::Release,
        },
    )
    .expect_err("a named interface cannot add fields to a Contract return");
    assert_eq!(err.code(), "contract-ts-typecheck");
    assert!(err.message.contains("lable"), "{err}");
}

#[test]
fn corpus_refusal_unguarded_global() {
    let Some(tools) = resolve_tools_or_skip("corpus_refusal_unguarded_global") else {
        return;
    };
    let dir = corpus_dir("refusal-unguarded-global");
    let (dts, sources) = compile_contract_seam(&dir.join("app.contract"));
    let req = BuildRequest {
        app_dir: &dir,
        entry_file: "app.ts",
        contract_dts: &dts,
        expected_sources: &sources,
        dep_root: None,
        grants: GrantedCapabilities::default(),
        mode: BuildMode::Release,
    };
    // Stage 1 passes (valid TypeScript); Stage 2 admission refuses the unguarded global.
    let err = build(&tools, &req).unwrap_err();
    assert_eq!(err.code(), "contract-ts-admission");
    let msg = err.to_string();
    assert!(msg.contains("window"), "{msg}");
}

#[test]
fn corpus_refusal_unexpected_extra_export() {
    let Some(tools) = resolve_tools_or_skip("corpus_refusal_unexpected_extra_export") else {
        return;
    };
    let src = corpus_dir("web-fixture");
    let (dts, sources) = compile_contract_seam(&src.join("app.contract"));
    let tmp = tempfile::tempdir().unwrap();
    std::fs::write(
        tmp.path().join("app.ts"),
        "export function countLetters(text: string): number { return text.length; }\nexport function extraHelper(): number { return 1; }\n",
    )
    .unwrap();
    let err = build(
        &tools,
        &BuildRequest {
            app_dir: tmp.path(),
            entry_file: "app.ts",
            contract_dts: &dts,
            expected_sources: &sources,
            dep_root: None,
            grants: GrantedCapabilities::default(),
            mode: BuildMode::Release,
        },
    )
    .unwrap_err();
    assert_eq!(err.code(), "contract-ts-exports");
    assert!(err.to_string().contains("extraHelper"), "{err}");
}

#[test]
fn corpus_refuses_additional_css_output() {
    let Some(tools) = resolve_tools_or_skip("additional_css_output") else {
        return;
    };
    let dir = tempfile::tempdir().unwrap();
    let dependency = dir.path().join("node_modules/css-side-effect");
    std::fs::create_dir_all(&dependency).unwrap();
    std::fs::write(dependency.join("style.css"), "div { color: red }").unwrap();
    std::fs::write(
        dependency.join("index.ts"),
        "import './style.css'; export const offset = 1;",
    )
    .unwrap();
    std::fs::write(dir.path().join("styles.d.ts"), "declare module '*.css';\n").unwrap();
    with_source(
        dir.path(),
        concat!(
            "/// <reference path=\"./styles.d.ts\" />\n",
            "import { offset } from './node_modules/css-side-effect/index';\n",
            "export function countLetters(text: string) { return text.length + offset; }\n",
        ),
        |req| {
            let err = build(&tools, &req).unwrap_err();
            assert_eq!(err.code(), "contract-ts-bundle", "{err}");
            assert!(err.message.contains("app.bundle.css"), "{err}");
        },
    );
}

#[test]
fn corpus_helper_diagnostic_names_authored_file() {
    let Some(tools) = resolve_tools_or_skip("helper_diagnostic") else {
        return;
    };
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(
        dir.path().join("helper.ts"),
        "\nexport const bad: number = ;\n",
    )
    .unwrap();
    with_source(
        dir.path(),
        concat!(
            "import { bad } from './helper';\n",
            "export function countLetters(text: string) { return text.length + bad; }\n",
        ),
        |req| {
            let err = build(&tools, &req).unwrap_err();
            assert_eq!(err.code(), "contract-ts-typecheck");
            let location = err.location.expect("helper error has a location");
            assert_eq!(location.file, dir.path().join("helper.ts"));
            assert_eq!((location.line, location.col), (2, 28));
        },
    );
}

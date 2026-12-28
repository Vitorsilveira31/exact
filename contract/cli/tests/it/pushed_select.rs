//! A `select` can ask for its options as a page of the navigation stack (LLP 1172.007 E4).

use exact_core_plan::pushes_select;

const SETTINGS: &str = r#"routes nav:
  home "/"

component App:
  state voice = "Alto"
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" position="absolute" inset=0:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0:
          select bind=voice navigationPresentation="push" aria-label="Voice":
            option "Alto" value="Alto"
            option "Bass" value="Bass"
"#;

#[test]
fn only_the_ios_plan_asks_for_the_page() {
    let path = std::path::Path::new("app.contract");
    let mut session = contract::CompileSession::new();
    for asks in [true, false] {
        let source = match asks {
            true => SETTINGS.to_owned(),
            false => SETTINGS.replace(r#" navigationPresentation="push""#, ""),
        };
        session.set_contract_overlay(path, source.as_str());
        for host in ["ios", "macos", "linux", "windows"] {
            let checked = session.check_target(path, Some(host), &mut Default::default());
            let Ok(contract::PortCompiled::Ordinary(plan, _)) = checked else {
                panic!("{host} refuses the app")
            };
            assert_eq!(pushes_select(&plan), asks && host == "ios", "{host}");
        }
        assert!(!pushes_select(&contract::compile(&source).unwrap()));
    }
}

#[test]
fn a_select_asks_for_nothing_but_the_page() {
    for (from, to, named) in [
        (r#"="push""#, r#"="modal""#, "is `\"push\"`"),
        (
            r#"="push""#,
            r#"=(voice == "Alto" ? "push" : "")"#,
            "is `\"push\"`",
        ),
        (
            r#"="push""#,
            r#"="push" toolbarPlacement="-exact-search-scopes""#,
            "shows its options as segments",
        ),
        (
            r#"position="absolute" inset=0:
          select"#,
            r#"position="absolute" inset=0:
          button "Other" navigationPresentation="push"
          select"#,
            "navigationKey",
        ),
    ] {
        assert!(SETTINGS.contains(from));
        let error = contract::compile(&SETTINGS.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(error.contains(named), "{to}: {error}");
    }
}

#[test]
fn a_wheel_belongs_to_a_plain_ios_select() {
    let path = std::path::Path::new("app.contract");
    let source = SETTINGS.replace(
        r#"navigationPresentation="push""#,
        r#"appearance="-exact-wheel""#,
    );
    let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
    assert!(!pushes_select(&plan));
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if host == "ios" {
            built.unwrap();
            saved.unwrap();
        } else {
            let refusal = &built.unwrap_err()[0];
            assert_eq!(refusal.span.line, 10);
            assert!(
                refusal
                    .message
                    .contains(r#"Remove `appearance="-exact-wheel"`"#),
                "{refusal:?}"
            );
            assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        }
    }
    for (from, to, word) in [
        ("-exact-wheel", "wheel", "iOS wheel"),
        (
            "select bind",
            r#"select navigationPresentation="push" bind"#,
            "navigationPresentation",
        ),
        (
            "option \"Alto\"",
            "optgroup label=\"High\":\n              option \"Alto\"",
            "optgroup",
        ),
        (
            "option \"Bass\" value=\"Bass\"",
            "option value=\"Bass\":\n              text \"Bass\"\n              text \"Low\"",
            "one line",
        ),
    ] {
        let error = contract::compile(&source.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(
            error.contains(word) && error.contains("-exact-wheel"),
            "{error}"
        );
    }
}

#[test]
fn a_select_resolves_the_wheel_only_from_a_literal() {
    let optional = r#"component App:
  view:
    Delay(look=none)
component Delay(look: string?):
  state seconds = "5"
  view:
    select bind=seconds appearance=(look ?? "-exact-wheel") aria-label="Delay in seconds":
      option "5" value="5"
"#;
    let conditional = SETTINGS.replace(
        r#"navigationPresentation="push""#,
        r#"appearance=(voice == "Alto" ? "-exact-wheel" : "auto")"#,
    );
    for source in [optional, &conditional] {
        let error = contract::compile(source).unwrap_err().to_string();
        assert!(
            error.contains("-exact-wheel") && error.contains("literal"),
            "{error}"
        );
    }
    contract::compile(
        &conditional.replace(r#""Alto" ? "-exact-wheel""#, r#""-exact-wheel" ? "none""#),
    )
    .unwrap();
}

use super::*;

#[test]
fn a_param_is_named_by_its_identity() {
    let t = token_name("post.contract#PostButton", "radius");
    assert!(
        t.starts_with("param.f") && t.ends_with(".PostButton.radius"),
        "{t}"
    );
    assert_ne!(t, token_name("screens/post.contract#PostButton", "radius"));
}

#[test]
fn two_files_whose_names_hash_alike_are_refused_naming_both() {
    let (a, b) = ("f6059.contract", "f264602.contract");
    assert_eq!(file_hash(a), file_hash(b));
    let token = |file: &str| ParamToken {
        token: token_name(&format!("{file}#C"), "x"),
        full: full_name(&format!("{file}#C"), "x"),
        identity: format!("{file}#C"),
        param: ComponentParam {
            name: "x".into(),
            kind: "length".into(),
            default: "1px".into(),
            default_span: Span::default(),
            attrs: Vec::new(),
            span: Span::default(),
        },
        package: None,
        root: None,
    };
    let e = collisions(&[token(a), token(b)]);
    assert_eq!(e.len(), 1);
    assert_eq!(e[0].id, "forma-param-collision");
    assert!(
        e[0].message.contains(a) && e[0].message.contains(b),
        "{}",
        e[0].message
    );
    assert!(
        collisions(&[token(a), token(a)]).is_empty(),
        "one file twice is one identity"
    );
}

/// `shown` by lookup at each token's start gives what a replace per param, longest first,
/// gave: tokens that prefix others, repeats, a token twice in the list, text around and
/// between.
#[test]
fn shown_by_lookup_is_the_replace_per_param() {
    let old = |message: &str, params: &[ParamToken]| {
        let mut out = message.to_string();
        let mut by_len: Vec<&ParamToken> = params.iter().collect();
        by_len.sort_by_key(|p| std::cmp::Reverse(p.token.len()));
        for p in by_len {
            out = out.replace(&p.token, &p.full);
        }
        out
    };
    let token = |identity: &str, name: &str| ParamToken {
        token: token_name(identity, name),
        full: full_name(identity, name),
        identity: identity.into(),
        param: ComponentParam {
            name: name.into(),
            kind: "length".into(),
            default: "1px".into(),
            default_span: Span::default(),
            attrs: Vec::new(),
            span: Span::default(),
        },
        package: None,
        root: None,
    };
    let params = vec![
        token("a.contract#Card", "gap"),
        token("a.contract#Card", "gap2"),
        token("a.contract#Card", "g"),
        token("b.contract#Row", "gap"),
        token("a.contract#Card", "gap"),
    ];
    let t = |i: usize| params[i].token.clone();
    for message in [
        String::from("no params here"),
        format!("`{}` and `{}`", t(0), t(1)),
        format!("{}{}{} param. {}", t(2), t(1), t(0), t(3)),
        format!("calc({} + {}) param.x {}", t(0), t(0), t(2)),
        format!("param.{}", t(3)),
    ] {
        assert_eq!(
            shown(&message, &params),
            old(&message, &params),
            "{message}"
        );
    }
}

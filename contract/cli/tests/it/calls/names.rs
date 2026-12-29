//! Calls of a name that a host command, a prop, a derive or an app `fn` shares.
use super::*;

#[test]
fn restart_session_binds_an_action_but_refuses_an_ambiguous_call() {
    let src = r#"component App:
  state n = 0
  action restartSession:
    n = n + 1
  view:
    button press=restartSession testId="again":
      text n.toString() testId="count"
"#;
    let mut app = boot(src);
    press(&mut app, "again");
    assert_eq!(text_of(&app, "count"), "1");
    let e = refused(&src.replace("  view:", "  action again:\n    restartSession()\n  view:"));
    assert_eq!(e.id, "syntax-call-ambiguous", "{e}");
}

#[test]
fn a_call_naming_a_host_command_and_an_action_is_refused_even_in_its_wrapper() {
    // Caltrain's old `setScheme` wrapper: no self-wrapper exemption (LLP 1089 D1).
    let src = r#"component App
  state scheme = "light"
  action setScheme(s: string)
    scheme = s
    setScheme(s)
  view
    button press=setScheme("dark") testId="dark"
      text scheme
"#;
    let e = refused(src);
    assert_eq!(e.id, "syntax-call-ambiguous", "{e}");
    assert_eq!(
        e.message,
        "`setScheme()` names both a host command and action `App.setScheme`. Rename the action and update its bindings. Call the renamed action to invoke it; keep `setScheme()` to invoke the host command"
    );
    assert_eq!((e.span.line, e.span.col), (5, 5));
    let related: Vec<_> = e
        .related
        .iter()
        .map(|r| (r.span.line, r.note.as_str()))
        .collect();
    assert_eq!(related, [(3, "the action `setScheme` is declared here")]);
}

#[test]
fn a_renamed_wrapper_calls_the_host_command() {
    // Caltrain's wrapper as it is now: `chooseScheme` wraps `setScheme`.
    let src = r#"component App
  state scheme = "light"
  action chooseScheme(s: string)
    scheme = s
    setScheme(s)
  view
    button press=chooseScheme("dark") testId="dark"
      text scheme testId="scheme"
"#;
    let mut r = boot(src);
    press(&mut r, "dark");
    assert_eq!(text_of(&r, "scheme"), "dark");
}

#[test]
fn a_call_naming_a_host_command_and_an_action_prop_or_inject_is_refused_anywhere() {
    // The Signal Clone's viewer: an `action` prop named like `close()`,
    // called inside an arm, with and without arguments.
    let prop = r#"component App
  state open = true
  action dismiss
    open = false
  view
    Viewer(close=dismiss)

component Viewer
  props
    close: action
  state n = 0
  action swiped(far: bool)
    if far
      close()
    else
      n = n + 1
  view
    button press=swiped(true) testId="swipe"
      text "x"
"#;
    let restart = refused(&prop.replace("close", "restartSession"));
    assert_eq!(restart.id, "syntax-call-ambiguous", "{restart}");
    let e = refused(prop);
    assert_eq!(e.id, "syntax-call-ambiguous", "{e}");
    assert_eq!(
        e.message,
        "`close()` names both a host command and action prop `Viewer.close`. Rename the prop and update its bindings. Call the renamed action prop to invoke it; keep `close()` to invoke the host command"
    );
    assert_eq!(e.related.first().map(|r| r.span.line), Some(10));
    let inject = r#"component App:
  state n = 0
  action again:
    n = n + 1
  provide:
    reload = again
  view:
    Row()

component Row:
  inject:
    reload: action
  action go:
    match some(1):
      some(x):
        reload()
      none:
        reload()
  view:
    button press=go testId="go":
      text "go"
"#;
    let restart = refused(&inject.replace("reload", "restartSession"));
    assert_eq!(restart.id, "syntax-call-ambiguous", "{restart}");
    let e = refused(inject);
    assert_eq!(e.id, "syntax-call-ambiguous", "{e}");
    assert!(e.message.contains("injected action `Row.reload`"), "{e}");
}

#[test]
fn binding_such_a_name_or_calling_the_command_elsewhere_compiles() {
    // Declared and bound, never called: legal. Another component's action
    // of the name does not make `close()` here ambiguous.
    let src = r#"component App
  state open = true
  action close
    open = false
  view
    column
      Viewer(close=close)
      Quit()

component Viewer
  props
    close: action
  view
    button press=close testId="close"
      text "x"

component Quit
  action leave
    close()
  view
    button press=leave testId="leave"
      text "quit"
"#;
    contract::compile(src).unwrap_or_else(|e| panic!("{e}"));
}

/// A handler names an action, as lowering binds it, though an app `fn` of
/// the same name is what a call in an expression reaches.
#[test]
fn a_handler_calls_the_action_an_app_fn_shares_a_name_with() {
    let src = "fn pick(xs: string[], i: number) -> string = match xs.at(i) { case some(s) => s, case none => \"\" }\ncomponent App:\n  state v = \"\"\n  action pick(s: string):\n    v = s\n  view:\n    column:\n      text v testId=\"v\"\n      text pick([\"a\", \"b\"], 1) testId=\"fn\"\n      button \"pick\" press=pick(\"x\") testId=\"pick\"\n";
    let mut r = boot(src);
    assert_eq!(text_of(&r, "fn"), "b");
    press(&mut r, "pick");
    assert_eq!(text_of(&r, "v"), "x");
    // An argument the action does not take is refused as the action's.
    let e = refused(&src.replace("press=pick(\"x\")", "press=pick(1)"));
    assert_eq!(e.message, "`pick` expects `string`, given `number`", "{e}");
}

/// An action prop named like an app `fn` is refused where it is declared when its component
/// calls the name in an expression: inlined, that call is the bound action's, where the
/// checker typed it as the fn. A handler's own call is the action's both ways, so a prop
/// only handlers call, or nothing does, is no clash.
#[test]
fn an_action_prop_named_like_an_app_fn_is_refused_where_an_expression_calls_it() {
    const FN: &str = "fn pick(xs: string[], i: number) -> string = match xs.at(i) { case some(s) => s, case none => \"\" }\n";
    let src = format!("{FN}component App\n  state v = \"\"\n  action choose(s: string)\n    v = s\n  view\n    Seg(labels=[\"a\", \"b\"], pick=choose)\ncomponent Seg\n  props\n    labels: string[]\n    pick: action\n  view\n    row\n      for o, i in labels key=o\n        button press=pick(o)\n          text pick(labels, i)\n");
    let e = refused(&src);
    assert_eq!(e.id, "type-prop-hides-fn", "{e}");
    assert_eq!(
        e.message,
        "rename the action prop `pick` (as in `onPick`) or `fn pick`: in `Seg` the call `pick(…)` at line 16 cannot be both the prop and the fn"
    );
    assert_eq!(e.span.line, 11);
    // A call in a handler's argument, a derive, or a use's argument is an
    // expression's too; an injected action is checked as a prop is.
    let argument = src
        .replace("text pick(labels, i)", "text o")
        .replace("press=pick(o)", "press=pick(pick(labels, i))");
    assert_eq!(refused(&argument).id, "type-prop-hides-fn");
    let derive = src.replace("text pick(labels, i)", "text o").replace(
        "  view\n    row",
        "  derive first = pick(labels, 0)\n  view\n    row",
    );
    assert_eq!(refused(&derive).id, "type-prop-hides-fn");
    let inject = format!("{FN}component App\n  state v = \"\"\n  action choose(s: string)\n    v = s\n  provide\n    pick = choose\n  view\n    Seg()\ncomponent Seg\n  inject\n    pick: action\n  view\n    text pick([\"a\"], 0)\n");
    let e = refused(&inject);
    assert_eq!(e.id, "type-prop-hides-fn", "{e}");
    assert_eq!(
        e.message,
        "rename the action inject `pick` (as in `onPick`) or `fn pick`: in `Seg` the call `pick(…)` at line 14 cannot be both the inject and the fn"
    );
    // Handlers alone: the prop is the action, curried or bare, and the fn
    // is the fn where the app calls it.
    let handlers = format!("{FN}component App\n  state v = \"\"\n  action choose(s: string)\n    v = s\n  view\n    column\n      text v testId=\"v\"\n      text pick([\"x\", \"y\"], 1) testId=\"fn\"\n      Seg(labels=[\"a\", \"b\"], pick=choose)\ncomponent Seg\n  props\n    labels: string[]\n    pick: action\n  view\n    row\n      for o in labels key=o\n        button o press=pick(o) testId=`pick-${{o}}`\n");
    let mut r = boot(&handlers);
    assert_eq!(text_of(&r, "fn"), "y");
    press(&mut r, "pick-b");
    assert_eq!(text_of(&r, "v"), "b");
    let bare = handlers
        .replace("press=pick(o)", "press=pick")
        .replace("pick=choose)", "pick=choose(\"bare\"))");
    let mut r = boot(&bare);
    press(&mut r, "pick-a");
    assert_eq!(text_of(&r, "v"), "bare");
    // Never called: nothing clashes.
    let unused = src.replace(
        "        button press=pick(o)\n          text pick(labels, i)\n",
        "        text o\n",
    );
    assert!(
        contract::compile(&unused).is_ok(),
        "{:?}",
        contract::compile(&unused).err()
    );
}

/// A child's handler names an action of its own component or an action
/// prop (analyze's `check_handler`), never the root's, and never a `fn`:
/// where the root declares the action and an app `fn` shares its name, the
/// child's `press=pick("x")` was typed as the fn and refused for its arity.
#[test]
fn a_childs_handler_naming_the_roots_action_is_refused_as_a_handler_not_typed_as_a_fn() {
    const FN: &str = "fn pick(xs: string[], i: number) -> string = match xs.at(i) { case some(s) => s, case none => \"\" }\n";
    let app = "component App\n  state v = \"\"\n  action pick(s: string)\n    v = s\n  view\n    column\n      text v testId=\"v\"\n      Row()\ncomponent Row\n  view\n    button \"pick\" press=pick(\"x\") testId=\"pick\"\n";
    let message = "`pick` is an action of `App`, not in `Row`'s scope: `press=` names an action of its own component or an `action` prop; pass it as one (`pick: action` under `props`, `pick=pick` at the use) or `provide` it";
    for src in [format!("{FN}{app}"), app.to_string()] {
        let e = refused(&src);
        assert_eq!(e.id, "type-handler-action", "{e}");
        assert_eq!(e.message, message);
        assert_eq!(e.span.col, 25);
    }
    // Bare, and with the fn's own arity, the same.
    let e = refused(&format!("{FN}{app}").replace("press=pick(\"x\")", "press=pick([\"a\"], 0)"));
    assert_eq!(e.id, "type-handler-action", "{e}");
    let e = refused(&app.replace("press=pick(\"x\")", "press=pick"));
    assert_eq!(
        (e.id.as_str(), e.message.as_str()),
        ("type-handler-action", message)
    );
    // A handler naming only a fn is told it is one.
    let e = refused(&format!(
        "{FN}component App\n  state v = \"\"\n  view\n    button \"pick\" press=pick([\"a\"], 0)\n"
    ));
    assert_eq!(e.id, "type-handler-action", "{e}");
    assert_eq!(
        e.message,
        "`pick` is a `fn`, not an action: `press=` names an action of its own component or an `action` prop"
    );
    // Passed as the prop the message names, it runs.
    let passed = format!("{FN}{app}")
        .replace("Row()", "Row(pick=pick)")
        .replace(
            "component Row\n",
            "component Row\n  props\n    pick: action\n",
        );
    let mut r = boot(&passed);
    press(&mut r, "pick");
    assert_eq!(text_of(&r, "v"), "x");
}

/// `press=pick()` is the action `pick()`, as `press=pick` is, though an app
/// `fn pick` takes an argument: a local action, an action prop and an
/// injected action alike.
#[test]
fn a_handler_called_with_no_arguments_is_the_action_not_the_fn() {
    const FN: &str = "fn pick(n: number) -> number = n + 1\n";
    let local = format!("{FN}component App\n  state v = 0\n  action pick\n    v = pick(v)\n  view\n    column\n      text `${{v}}` testId=\"v\"\n      button \"pick\" press=pick() testId=\"pick\"\n");
    let mut r = boot(&local);
    press(&mut r, "pick");
    assert_eq!(text_of(&r, "v"), "1");
    let prop = format!("{FN}component App\n  state v = 0\n  action bump\n    v = pick(v)\n  view\n    column\n      text `${{v}}` testId=\"v\"\n      Seg(pick=bump)\ncomponent Seg\n  props\n    pick: action\n  view\n    button \"pick\" press=pick() testId=\"pick\"\n");
    let mut r = boot(&prop);
    press(&mut r, "pick");
    assert_eq!(text_of(&r, "v"), "1");
    let inject = format!("{FN}component App\n  state v = 0\n  action bump\n    v = pick(v)\n  provide\n    pick = bump\n  view\n    column\n      text `${{v}}` testId=\"v\"\n      Seg()\ncomponent Seg\n  inject\n    pick: action\n  view\n    button \"pick\" press=pick() testId=\"pick\"\n");
    let mut r = boot(&inject);
    press(&mut r, "pick");
    assert_eq!(text_of(&r, "v"), "1");
    // An argument the parameterless action does not take is the handler's
    // refusal (analyze's, which knows the event's payload), never the fn's.
    let e = refused(&local.replace("press=pick()", "press=pick(1)"));
    assert_eq!(e.id, "analyze-handler-arity", "{e}");
}

/// A child's `provide` is substituted with its props as its view is, so a
/// provided value calling an action prop named like an app `fn` is the
/// clash too: typed as the fn, lifted as the action's name.
#[test]
fn an_action_prop_named_like_an_app_fn_is_refused_where_a_provide_calls_it() {
    let src = "fn pick(xs: string[], i: number) -> string = match xs.at(i) { case some(s) => s, case none => \"\" }\ncomponent App:\n  state v = \"\"\n  action choose(s: string):\n    v = s\n  view:\n    Seg(labels=[\"a\", \"b\"], pick=choose)\ncomponent Seg:\n  props:\n    labels: string[]\n    pick: action\n  provide:\n    label = pick(labels, 0)\n  view:\n    Leaf()\ncomponent Leaf:\n  inject:\n    label: string\n  view:\n    text label\n";
    let e = refused(src);
    assert_eq!(e.id, "type-prop-hides-fn", "{e}");
    assert_eq!(
        e.message,
        "rename the action prop `pick` (as in `onPick`) or `fn pick`: in `Seg` the call `pick(…)` at line 13 cannot be both the prop and the fn"
    );
}

#[test]
fn expression_binders_protect_calls_from_a_prop_named_like_an_app_fn() {
    let src = "fn pick(n: number) -> number = n + 1\ncomponent App:\n  state v = 0\n  action choose(n: number):\n    v = n\n  view:\n    Seg(pick=choose)\ncomponent Seg:\n  props:\n    pick: action\n  view:\n    text `${EXPR}` testId=\"result\"\n";
    let same_action = src.replace("choose", "pick");
    let extra = src
        .replace("Seg(pick=choose)", "Seg(pick=choose, extra=pick(3))")
        .replace(
            "    pick: action\n",
            "    pick: action\n    extra: number\n",
        );
    for source in [src, &same_action, &extra] {
        for expr in [
            "match some(7) { case some(pick) => pick(1), case none => 0 }",
            "match [7].map(pick => pick(1)).at(0) { case some(n) => n, case none => 0 }",
        ] {
            assert_eq!(text_of(&boot(&source.replace("EXPR", expr)), "result"), "2");
        }
    }
    // The binder covers only the some arm, and ends with the expression.
    for expr in [
        "match some(pick(1)) { case some(pick) => pick, case none => 0 }",
        "match some(7) { case some(pick) => pick, case none => pick(1) }",
        "[7].map(pick => pick(1)).length + pick(1)",
    ] {
        assert_eq!(refused(&src.replace("EXPR", expr)).id, "type-prop-hides-fn");
    }
}

#[test]
fn node_binders_do_not_protect_calls_from_a_prop_named_like_an_app_fn() {
    let src = "fn pick(n: number) -> number = n + 1\ncomponent App\n  state v = 0\n  action choose(n: number)\n    v = n\n  view\n    Seg(pick=choose)\ncomponent Seg\n  props\n    pick: action\n  view\nBODY";
    for body in [
        "    for pick in [7] key=pick\n      text `${pick(1)}`\n",
        "    for n, pick in [7] key=pick\n      text `${pick(1)}`\n",
        "    match some(7)\n      case some(pick)\n        text `${pick(1)}`\n      case none\n        text \"none\"\n",
    ] {
        assert_eq!(refused(&src.replace("BODY", body)).id, "type-prop-hides-fn");
    }
}

#[test]
fn derive_binders_protect_calls_from_a_prop_named_like_an_app_fn() {
    let src = "fn pick(n: number) -> number = n + 1\ncomponent App:\n  state v = 0\n  action choose(n: number):\n    v = n\n  view:\n    Seg(pick=choose)\ncomponent Seg:\n  props:\n    pick: action\n  derive shown = EXPR\n  view:\n    text `${shown}` testId=\"result\"\n";
    let no_props = src
        .replace("Seg(pick=choose)", "Seg()")
        .replace("  props:\n    pick: action\n", "");
    let same_derive = no_props.replace("shown", "pick");
    for source in [src, &no_props, &same_derive] {
        for expr in [
            "match some(7) { case some(pick) => pick(1), case none => 0 }",
            "match [7].map(pick => pick(1)).at(0) { case some(n) => n, case none => 0 }",
        ] {
            assert_eq!(text_of(&boot(&source.replace("EXPR", expr)), "result"), "2");
        }
    }
}

fn derive_call_source(body: &str, declarations: &str, view: &str) -> String {
    format!(
        "fn pick(n: number) -> number = n + 1\nfn other(n: number) -> number = n + 100\ncomponent App\n  view\n    Seg()\ncomponent Seg\n  derive pick = {body}\n{declarations}  view\n{view}\ncomponent Frame\n  slot\n  view\n    children\ncomponent Label\n  props\n    value: string\n  view\n    text value testId=\"result\"\n"
    )
}

#[test]
fn a_derive_named_like_an_app_fn_is_not_a_dependency_of_its_call() {
    for (body, expected) in [("pick(1)", "2 6"), ("other(1)", "101 6")] {
        for view in [
            "    text `${pick} ${pick(5)}` testId=\"result\"",
            "    Frame()\n      text `${pick} ${pick(5)}` testId=\"result\"",
            "    Label(value=`${pick} ${pick(5)}`)",
        ] {
            let src = derive_call_source(body, "", view);
            assert_eq!(text_of(&boot(&src), "result"), expected);
        }
    }
}

#[test]
fn a_derive_named_like_an_app_fn_leaves_state_initializer_calls_alone() {
    for (body, expected) in [("pick(1)", "2 6"), ("other(1)", "101 6")] {
        let src = derive_call_source(
            body,
            "  state shown = pick(5)\n",
            "    text `${pick} ${shown}` testId=\"result\"",
        );
        assert_eq!(text_of(&boot(&src), "result"), expected);
    }
}

#[test]
fn a_derive_named_like_an_app_fn_leaves_action_body_calls_alone() {
    for (body, value) in [("pick(1)", "2"), ("other(1)", "101")] {
        let src = derive_call_source(
            body,
            "  state shown = 0\n  action update(n: number)\n    shown = pick(n)\n  action relay()\n    update(5)\n",
            "    column\n      text `${pick} ${shown}` testId=\"result\"\n      button \"Update\" press=update(5) testId=\"update\"\n      button \"Reset\" press=update(0) testId=\"reset\"\n      button \"Relay\" press=relay testId=\"relay\"",
        );
        let mut r = boot(&src);
        assert_eq!(text_of(&r, "result"), format!("{value} 0"));
        for (button, expected) in [("update", 6), ("reset", 1), ("relay", 6)] {
            press(&mut r, button);
            assert_eq!(text_of(&r, "result"), format!("{value} {expected}"));
        }
    }
}

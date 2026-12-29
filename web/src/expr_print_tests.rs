use super::*;

#[test]
fn short_circuit_chains_print_each_operand_once() {
    let mut js = "(start)".to_owned();
    for _ in 0..6 {
        js = conditional(&js, "ready", &js);
        js = conditional(&format!("(!{js})"), "allow", &js);
    }
    assert_eq!(js.matches("start").count(), 1);
    assert_eq!(js.matches("||").count(), 6);
    assert_eq!(js.matches("&&").count(), 6);
}

#[test]
fn badge_ink_tests_presence_without_structural_equality() {
    let html = crate::expr_tests::build(
        r#"component App:
  state ink: string? = none
  action change:
    ink = some("low.ink")
  view:
    column:
      button "Change" press=change
      text "Fixed" color-scheme=(match some("low.ink") { case some(_) => none, case none => "dark" })
      text "Live" color-scheme=(match ink { case some(_) => none, case none => "light" })
"#,
    )
    .unwrap();
    assert!(html.contains("color-scheme:light;"));
    assert!(!html.contains("color-scheme:dark;"));
    assert!(!html.contains("const equal="));
}

#[test]
fn bounded_lists_count_each_occurrence_in_utf8_bytes() {
    let chunk = Value::str(&"é".repeat(32_768));
    let mut list = vec![
        Entry {
            value: Some(chunk),
            ..Default::default()
        };
        (MAX_VALUE_BYTES / 65_536) as usize
    ];
    assert!(bounded_list(&list));
    list.push(known(Value::str("x")).unwrap());
    assert!(!bounded_list(&list));
    list[0].value = None;
    assert!(!bounded_list(&list));
    list[0].value = Some(Value::Option(None));
    assert!(!bounded_list(&list));
}

#[test]
fn joining_a_literal_list_checks_the_result_and_keeps_dynamic_list_checks() {
    let compiled = contract::compile(
        r#"component App:
  state result = ""
  action update(v: string):
    let label = ["茶", "柿"].join(v)
    result = [label, v].join("/")
  view:
    main:
      input input=update aria-label="Separator"
      text result
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let scope = Scope {
        turns: true,
        ..Scope::default()
    };
    let js = crate::expr::lower(&plan, plan.actions[0].body, &scope).unwrap();
    assert!(js.contains(r#"$checkedJoin(["茶","柿"],"#), "{js}");
    assert_eq!(js.matches("$checkedJoin(").count(), 2, "{js}");
    assert_eq!(js.matches("$checkedList(").count(), 1, "{js}");
}

#[test]
fn seeded_option_matches_read_each_subject_once() {
    let compiled = contract::compile(
        r#"fn part(s: string) -> string = match s.split("/").at(0) { case some(x) => x, case none => "missing" }
component App:
  state raw = "a/b"
  derive chain = part(part(part(part(part(raw)))))
  derive nested = match raw.split("/").at(1) {
    case some(x) => match x.split(":").at(1) { case some(y) => x + y + y, case none => x },
    case none => "missing"
  }
  derive label = match raw.split("/").at(1) {
    case some(x) => x == "b" ? "short" : "long",
    case none => "missing"
  }
  action pick:
    match raw.split("/").at(1):
      some(x):
        raw = x
      none:
        raw = "missing"
  view:
    button press=pick:
      text (chain + nested + label)
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let chain = crate::expr::expr(&plan, plan.derives[0].body).unwrap();
    let nested = crate::expr::expr(&plan, plan.derives[1].body).unwrap();
    let mut scope = Scope::default();
    scope.turns = true;
    let action = crate::expr::lower(&plan, plan.actions[0].body, &scope).unwrap();
    scope.string_choices = true;
    let (label, _) = crate::expr::finite(&plan, plan.derives[2].body, &scope, &mut |v| {
        Ok(quote(v.as_str().unwrap()))
    })
    .unwrap();
    assert_eq!(chain.matches(".split(").count(), 5);
    assert_eq!(nested.matches(".split(").count(), 2);
    let probe = format!(
        r#"let reads = 0;
const at = Array.prototype.at;
Array.prototype.at = function(i) {{ reads++; return at.call(this, i); }};
for (const [s0, first, rest, count, label, picked] of [
    ["", "", "missing", 1, "missing", "missing"],
    ["a/b", "a", "b", 2, "short", "b"],
    ["a/b:c", "a", "b:ccc", 2, "long", "b:c"]
]) {{
    reads = 0;
    if ({chain} !== first || reads !== 5) throw Error("chain " + s0);
    reads = 0;
    if ({nested} !== rest || reads !== count) throw Error("nested " + s0);
    reads = 0;
    if ({label} !== label || reads !== 1) throw Error("label " + s0);
    let result;
    const write = (slot, value) => result = value;
    reads = 0;
    {action}
    if (result !== picked || reads !== 1) throw Error("pick " + s0);
}}"#
    );
    crate::tests::run_js(&probe);
}

#[test]
fn large_statement_arms_keep_the_turn_and_the_join() {
    let text = "x".repeat(16 * 1024);
    let compiled = contract::compile(&format!(
        r#"component App:
  state take = false
  state label = ""
  state end = ""
  state count = 0
  action pick:
    let first = label
    count = count + 1
    if take:
      if take:
        label = first + "{text}"
    else:
      label = "skip"
    end = take ? "yes" : first + "{text}"
  view:
    button press=pick:
      text `${{label}}${{end}}${{count}}`
"#
    ))
    .unwrap();
    let plan = Plan::new(&compiled);
    let mut scope = Scope::default();
    scope.turns = true;
    let action = crate::expr::lower(&plan, plan.actions[0].body, &scope).unwrap();
    assert_eq!(action.matches("const $arm=").count(), 1);
    crate::tests::run_js(&format!(
        r#"const finite = n => n, s1 = "first", s3 = 4, text = s1 + "x".repeat(16384);
for (const s0 of [false, true]) {{
    const writes = [], write = (slot, value) => writes.push([slot, value]);
    const run = $concat => {{ {action} }};
    try {{
        run(() => {{ throw Error("refused"); }});
        throw Error("missing refusal");
    }} catch (e) {{
        if (e.message !== "refused" || writes.length) throw e;
    }}
    run((a, b) => a + b);
    const expected = [[3, 5], [1, s0 ? text : "skip"], [2, s0 ? "yes" : text]];
    if (JSON.stringify(writes) !== JSON.stringify(expected)) throw Error("wrong writes");
}}"#
    ));
}

#[test]
fn an_actions_arguments_are_bound_in_one_declaration() {
    let html = crate::expr_tests::build(
        r#"source save() -> string:
  url "https://expr.example/save"
  method "POST"
component App:
  state first = "a"
  state seen = ""
  derive joined = first + "!"
  mutation saved as shape string
  action edit(value: string):
    first = value
  action pick(left: string, right: string):
    seen = left + right
  action submit:
    send saved = save()
  view:
    column:
      input value=first input=edit aria-label="First"
      button "Pick" press=pick(first, joined)
      button "Save" press=submit
      text seen
"#,
    )
    .unwrap();
    let values = html
        .split("const p0=")
        .skip(1)
        .filter_map(|rest| rest.split_once(';'))
        .map(|(values, _)| values)
        .find(|values| values.contains(",p1="))
        .expect("both arguments in one declaration");
    assert!(!values.contains("=>"), "{values}");
}

#[test]
fn a_checked_choice_runs_only_the_selected_initializer_before_writing() {
    let compiled = contract::compile(
        r#"component App:
  state name = "item"
  state first = true
  action pick:
    name = first ? name + "!" : (name + "?").trim()
  view:
    button press=pick:
      text name
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let mut scope = Scope::default();
    scope.turns = true;
    let pick = crate::expr::lower(&plan, plan.actions[0].body, &scope).unwrap();
    assert_eq!(pick.matches("var ").count(), 1, "{pick}");
    crate::tests::run_js(&format!(
        r#"for (const s1 of [true, false]) {{
    const s0 = " item", trace = [];
    const $concat = (a,b) => {{ trace.push(b); return a+b; }};
    const write = (id, value) => trace.push(value);
    {pick}
    if (trace.join() !== (s1 ? "!, item!" : "?,item?")) throw Error(trace);
}}"#
    ));
}

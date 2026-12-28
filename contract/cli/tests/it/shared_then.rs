//! `lower-shared-then`: an action that several mutations run asks which of them answered.

const CLUB: &str = r#"type Reply = { ok: bool }
source join(id: string) -> Reply:
  url "https://club.example/join"
  method "POST"
  body json
source leave(id: string) -> Reply:
  url "https://club.example/leave"
  method "POST"
  body json
fn accepted(r: Reply?) -> bool = match r { case some(a) => a.ok, case none => false }
component App:
  state note = ""
  state asked = ""
  mutation joined as shape Reply then answered
  mutation left as shape Reply then answered
  derive isIn = accepted(joined)
  action enter:
    asked = "join"
    send joined = join("m1")
  action exit:
    asked = "leave"
    send left = leave("m1")
  action answered:
    if accepted(joined):
      note = "Welcome"
    elif accepted(left):
      note = "Goodbye"
  view:
    column:
      button "Join" press=enter
      button "Leave" press=exit
      if failed(joined) || failed(left):
        text "No connection."
      text `${note} ${isIn} ${asked}`
"#;

fn named(edits: &[(&str, &str)]) -> Vec<String> {
    let source = edits.iter().fold(CLUB.to_owned(), |app, (from, to)| {
        assert!(app.contains(from), "{from}");
        app.replace(from, to)
    });
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-shared-then")
        .map(|w| w.message)
        .collect()
}

#[test]
fn the_first_branch_that_an_old_answer_keeps_taking_is_named() {
    let said = "`answered` runs after an answer to `joined` and after one to `left`, and each keeps its last answer. Once this is true for `joined`, a later answer to `left` takes this branch too. Write an action for each after `then`, and put what they share in a third action that both call";
    assert_eq!(named(&[]), [said]);
    // Through a derive, and past a branch that asks something else.
    let derived = [(
        "if accepted(joined)",
        "if asked == \"\":\n      note = \"\"\n    elif isIn",
    )];
    assert_eq!(named(&derived), [said]);
}

#[test]
fn an_action_that_can_tell_the_answers_apart_is_quiet() {
    let none: [String; 0] = [];
    for (from, to) in [
        // Each mutation has its own action.
        (
            "  mutation left as shape Reply then answered\n",
            "  mutation left as shape Reply then gone\n  action gone:\n    note = \"Goodbye\"\n",
        ),
        // The branch asks what the person did last.
        (
            "if accepted(joined)",
            "if asked == \"join\" && accepted(joined)",
        ),
        // The next send clears the old answer.
        (
            "    send left = leave",
            "    joined = none\n    send left = leave",
        ),
        // A branch for each state of one answer.
        ("elif accepted(left)", "elif joined != none"),
    ] {
        assert_eq!(named(&[(from, to)]), none, "{to}");
    }
}

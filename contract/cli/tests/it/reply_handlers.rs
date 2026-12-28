//! An action after `then` may take the answer that ran it (LLP 1172.013 E11).

use exact_plan::{Plan, PlanError};

fn app(head: &str, mutation: &str) -> String {
    format!(
        "type Ack = {{ error: string }}
component App:
  state problem = \"\"
  action save:
    send decided = decide()
  action {head}:
    problem = \"heard\"
  mutation decided as shape Ack {mutation}
  view:
    column:
      button \"Save\" press=save
      text problem
"
    )
}

#[test]
fn only_the_answer_can_follow_then() {
    let says = "After `then`, `note` takes no parameter or only the answer of `decided`: `action note(reply: Ack)`";
    for head in ["note(r: string)", "note(r: Ack, n: number)"] {
        let error = contract::compile(&app(head, "then note")).unwrap_err();
        assert_eq!(
            (error.id.as_str(), error.message.as_str()),
            ("analyze-handler-arity", says)
        );
    }
}

#[test]
fn mutations_share_a_handler_whose_parameter_has_no_type() {
    let source = r#"enum Kind = "saved" | "kept"
component App:
  state log = ""
  mutation saved as shape Kind then landed
  mutation again as shape Kind queue then landed
  mutation other as shape Kind parallel then landed
  action save:
    send saved = store()
    send again = store_again()
    send other = store()
  action landed(reply):
    log = reply == "saved" ? "yes" : ""
  view:
    button log press=save
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    assert!((0..3).all(|i| plan.receives_replies(i)));
    assert_eq!(Plan::decode(&plan.encode()).unwrap(), plan);
    let error = contract::compile(&source.replace("again as shape Kind", "again as shape number"));
    assert_eq!(error.unwrap_err().id, "analyze-handler-arity");
}

#[test]
fn a_reply_handler_adds_two_rows_and_other_plans_keep_their_bytes() {
    let plain = contract::compile(&app("note", "then note")).unwrap();
    assert!(plain.mutation_failures.is_empty());
    let plan = contract::compile(&app("note(r: Ack)", "then note")).unwrap();
    assert!(plan.receives_replies(0) && plan.failure_action(0).is_none());
    assert_eq!(plan.mutation_failures.len(), 2);
    let both = "then note\n    on failed(e):\n      problem = e.code";
    let both = contract::compile(&app("note(r: Ack)", both)).unwrap();
    assert_eq!(both.mutation_failures.len(), 2);
    assert!(both
        .failure_action(0)
        .is_some_and(|id| Some(id) != both.mutations[0].then));
    assert_eq!(Plan::decode(&both.encode()).unwrap(), both);

    let refused = |plan: &Plan, change: fn(&mut Plan)| {
        let mut plan = plan.clone();
        change(&mut plan);
        assert!(matches!(
            Plan::decode(&plan.encode()),
            Err(PlanError::BadReference { .. })
        ));
    };
    refused(&plan, |p| p.mutation_failures.clear());
    refused(&plan, |p| p.mutation_failures[0].action.0 = 0);
    refused(&both, |p| p.mutation_failures.reverse());
    refused(&both, |p| {
        p.mutation_failures.pop();
    });
}

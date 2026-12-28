use super::*;
use crate::boot_selected;

const CARDS: &str = r#"component App:
  state log = ""
  state names = ["a", "b"]
  action heard(line: string):
    log = `${log}${line}, `
  action drop:
    names = ["a"]
  action restore:
    names = ["a", "b"]
  view:
    column:
      button "Drop" press=drop testId="drop"
      button "Restore" press=restore testId="restore"
      for name in names key=name:
        Card(name=name, tell=heard)

component Card(name: string, tell: action(string)):
  state times = 0
  state open = true
  action seen(outcome: string):
    let next = times + 1
    times = next
    tell(`${name}${next} ${outcome}`)
  action look:
    open = false
    scrollIntoView(name, then=seen)
  view:
    column id=name:
      button "Look" press=look testId=`look-${name}`
      if open:
        Menu(name=name, pick=look)

component Menu(name: string, pick: action):
  state picks = 0
  action choose:
    picks = picks + 1
    pick()
  view:
    button `Look ${picks}` press=choose testId=`menu-${name}`
"#;

/// A UIKit session, as the tests of an app admit it.
fn session(source: &str) -> Session {
    open(&contract::compile(source).unwrap())
}

fn open(plan: &exact_plan::Plan) -> Session {
    let mut links = crate::tests::DYNAMIC.in_column(crate::StyleColumn::Ios);
    links.native = Some(&crate::native_tables::NativeTables::UIKIT_TEST);
    links.property_mask |= crate::HOST_COMMANDS | crate::COMPONENTS;
    boot_selected(plan, 1, Constraints::new(20480, 40960), "/", 0., links).unwrap()
}

/// Press a button and return the ticket of the reveal that it makes.
fn press(s: &mut Session, name: &str) -> Option<f64> {
    let target = s.target(name).unwrap();
    s.dispatch(target, EventKind::Press, None).unwrap();
    let then = s.drain_matching_commands(|c| c.starts_with(exact_plan::REVEAL_THEN));
    then.first().map(|(_, args)| args[0].as_number().unwrap())
}

#[test]
fn an_answer_runs_in_the_row_that_called_while_the_row_stands() {
    let mut s = session(CARDS);
    let answer = |s: &mut Session, ticket: Option<f64>, outcome: &str| {
        let ran = s.finish_reveal(ticket.unwrap() as u64, outcome, None);
        if let Some((_, result)) = &ran {
            result.as_ref().unwrap();
        }
        let log = s.slot_by_name("log").unwrap().as_str().unwrap().to_owned();
        (ran.is_some(), log)
    };
    // The menu that calls the first reveal closes in the same turn.
    let first = press(&mut s, "menu-b");
    let second = press(&mut s, "look-b");
    assert_ne!(first, second);
    let log = "b1 arrived, ".to_owned();
    assert_eq!(answer(&mut s, second, "arrived"), (true, log.clone()));
    assert_eq!(answer(&mut s, second, "removed"), (false, log.clone()));
    let log = log + "b2 superseded, ";
    assert_eq!(answer(&mut s, first, "superseded"), (true, log.clone()));

    let (stays, goes) = (press(&mut s, "look-a"), press(&mut s, "look-b"));
    press(&mut s, "drop");
    assert_eq!(answer(&mut s, goes, "removed"), (false, log.clone()));
    let goes = {
        press(&mut s, "restore");
        let ticket = press(&mut s, "look-b");
        press(&mut s, "drop");
        press(&mut s, "restore");
        ticket
    };
    // A row that takes the same place did not make the call.
    assert_eq!(answer(&mut s, goes, "removed"), (false, log.clone()));
    let log = log + "a1 arrived, ";
    assert_eq!(answer(&mut s, stays, "arrived"), (true, log));
}

#[test]
fn a_row_that_a_later_reveal_took_away_was_superseded() {
    let source = r#"component App:
  state last = ""
  state rows = ["a", "b", "c", "d"]
  action finished(outcome: string):
    last = outcome
  action look:
    scrollIntoView("rows", "c", behavior="smooth", then=finished)
  action same:
    rows = ["a", "b", "c"]
  action drop:
    rows = ["a", "b"]
  view:
    column:
      button "Look" press=look testId="look"
      button "Same" press=same testId="same"
      button "Drop" press=drop testId="drop"
      list id="rows" virtualized=true estimated-item-height=20 height=40 width=100:
        for row in rows key=row:
          text row height=20
"#;
    for (began, then, outcome, expected) in [
        (true, "same", "interrupted", "interrupted"),
        (true, "same", "removed", "removed"),
        (false, "same", "removed", "superseded"),
        (false, "drop", "removed", "removed"),
    ] {
        let mut s = session(source);
        let ticket = press(&mut s, "look").unwrap() as u32;
        let key = Value::str("c");
        let row = s.reveal_row("rows", &key, ["start"; 2], None, None, true);
        let (row, _) = row.unwrap().unwrap();
        s.aim_reveal(ticket, Some(row));
        if began {
            s.aim_reveal(ticket, None);
        }
        press(&mut s, then);
        s.finish_reveal(ticket.into(), outcome, None);
        let last = s.slot_by_name("last").unwrap().as_str();
        assert_eq!(last, Some(expected), "{then}, {outcome}, {began}");
    }
}

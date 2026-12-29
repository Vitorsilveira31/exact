//! The root's lists that stand among other content (see `rows::beside`): every turn against
//! the same session rendered whole, and the work of a turn that reaches one row.
use super::*;

const LONG: usize = rows::beside::LEAST + 6;

/// A root whose content is `view`, where `LIST` stands for the list of `items`.
fn plan(view: &str) -> Plan {
    let mut lines = String::new();
    for line in view.lines() {
        let depth = line.len() - line.trim_start().len();
        let pad = " ".repeat(6 + depth);
        match line.trim_start() {
            "LIST" => {
                lines += &format!("{pad}for item in items key=item:\n");
                lines += &format!("{pad}  Row(item=item, chosen=chosen)\n");
            }
            line => lines += &format!("{pad}{line}\n"),
        }
    }
    contract::compile(&format!(
        r#"component App:
  state error = false
  state title = "a"
  state chosen = -1
  state items = [0]
  state divisor = 1
  action flip:
    error = !error
  action rename(next: string):
    title = next
  action choose(next: number):
    chosen = next
  action set(next: number[]):
    items = next
  action both(next: number[]):
    items = next
    error = !error
  action zero:
    divisor = 0
  action fail(next: string):
    title = next
    divisor = 0
  view:
    column:
{lines}component Row:
  props:
    item: number
    chosen: number
  state count = 0
  action more:
    count = count + 1
  view:
    button press=more testId=`row-${{item}}`:
      text `${{item}} ${{count}} ${{item == chosen ? "chosen" : ""}}`
component Second:
  props:
    item: number
  state count = 0
  action more:
    count = count + 1
  view:
    button press=more testId=`second-${{item}}`:
      text `${{item}} ${{count}}`
component Title:
  props:
    text: string
  state open = false
  action toggle:
    open = !open
  view:
    button press=toggle testId="title":
      text (open ? text : "title")
"#
    ))
    .unwrap_or_else(|e| panic!("{e:?}\n{lines}"))
}

/// The nodes of a session in document order, each with its slots numbered in that order:
/// content and rows that change in one turn take their slots in another order than in a
/// whole render.
fn scene(s: &Session) -> Vec<String> {
    let reader = s.reader();
    let mut order = vec![reader.node_at(0).expect("a root").id];
    let mut at = 0;
    while let Some(&id) = order.get(at) {
        let children = reader.child_order(id);
        order.extend((0..children.len()).map(|i| children.get(i).expect("a child")));
        at += 1;
    }
    let numbers: BTreeMap<SlotId, usize> = order.iter().copied().zip(0..).collect();
    let numbered = |&id: &SlotId| {
        let mut node = reader.get(id).expect("a shown node");
        (node.id, node.number, node.mount_generation) = (order[0], 0, 0);
        let parent = node.layout.as_mut().and_then(|l| l.parent.take());
        let parent = parent.map(|slot| numbers[&slot]);
        // Bit 0 of `edge_flags` flips when a button's caption changes direction. It tells one
        // reading of a row from the next, so its value can differ between two sessions.
        let extended = format!("{:?}", reader.extended(id).unwrap_or_default());
        let extended = extended.replace("edge_flags: 1 }", "edge_flags: 0 }");
        format!("{node:?} in {parent:?} {extended}")
    };
    order.iter().map(numbered).collect()
}

/// Run `turn` in both sessions, compare them, and answer what each rendered.
pub(super) fn step(
    sessions: &mut [Session; 2],
    what: &str,
    turn: impl Fn(&mut Session),
) -> [usize; 2] {
    let worked = sessions.each_mut().map(|s| {
        s.state.as_mut().unwrap().evaluations = 0;
        turn(s);
        while let Some(revision) = s.take_revision() {
            s.acknowledge(revision.epoch).unwrap();
        }
        s.state.as_ref().unwrap().evaluations
    });
    let [fast, full] = &*sessions;
    for name in ["title", "row-0", "row-60", "second-60"] {
        let answers = |s: &Session| s.target(name).is_some();
        assert_eq!(answers(fast), answers(full), "{what}: {name}");
    }
    let (rows, whole) = (scene(fast), scene(full));
    for (at, (a, b)) in rows.iter().zip(&whole).enumerate() {
        assert_eq!(a, b, "{what}: node {at}");
    }
    assert_eq!(rows.len(), whole.len(), "{what}");
    assert_eq!(fast.journal(), full.journal(), "{what}");
    worked
}

pub(super) fn sessions(p: &Plan) -> [Session; 2] {
    let mut sessions = core::array::from_fn(|_| {
        boot_selected(p, 1, Default::default(), "/", 0., crate::DYNAMIC).unwrap()
    });
    sessions[1].state.as_mut().unwrap().force_whole = true;
    step(&mut sessions, "boot", |_| ());
    sessions
}

fn list(items: impl IntoIterator<Item = usize>) -> Value {
    Value::list(items.into_iter().map(|i| Value::Number(i as f64)).collect())
}

fn press(s: &mut Session, name: &str) {
    let target = s.target(name).unwrap_or_else(|| panic!("no {name}"));
    s.dispatch(target, EventKind::Press, None).unwrap();
}

const KEPT: [(&str, &str); 9] = [
    ("between conditions", "if error:\n  text title\nLIST\ntext title\nif error:\n  text `end`"),
    ("in a condition", "if title == `b`:\n  text title\nif !error:\n  LIST\nif error:\n  text `end`"),
    ("beside content in a condition", "text title\nif !error:\n  text title\n  LIST\n  text `end`"),
    ("in a condition on its length", "if error:\n  text title\nif items.length == 0:\n  text `none`\nelse:\n  LIST"),
    ("in a node", "view:\n  if error:\n    text title\nview aria-label=title:\n  text title\n  LIST\nif error:\n  text `end`"),
    ("beside a component", "if !error:\n  Title(text=title)\nLIST"),
    ("after a short list", "for i in (error ? [1, 2, 3] : [1]) key=i:\n  text `${i}`\nLIST\nif error:\n  text `end`"),
    ("beside another list", "LIST\nview:\n  if error:\n    text title\n  for item in items key=item:\n    Second(item=item)"),
    (
        "beside another list of its node",
        "LIST\nif error:\n  text title\nfor item in items key=item:\n  Second(item=item)",
    ),
];

/// Every kind of turn over a list that is empty, short and long, with its neighbours.
fn script(sessions: &mut [Session; 2], name: &str) {
    let ids: Vec<usize> = (0..LONG).collect();
    let mut turned = ids.clone();
    turned.rotate_left(3);
    let without = || ids.iter().copied().filter(|i| i % 7 != 2);
    let lists = [
        list(0..LONG),
        list([500].into_iter().chain(0..LONG)),
        list(turned.iter().copied()),
        list(without()),
        list((0..LONG).chain(600..610)),
        list(700..700 + LONG),
        list([]),
        list(0..3),
        list(0..LONG + 1),
    ];
    for (i, next) in lists.iter().enumerate() {
        for action in [3, 4] {
            let what = format!("{name}: list {i} by action {action}");
            step(sessions, &what, |s| {
                s.action(ActionsId(action), core::slice::from_ref(next))
                    .unwrap()
            });
            for name in ["row-0", "title"] {
                if sessions[0].target(name).is_some() {
                    step(sessions, &format!("{what}, {name}"), |s| press(s, name));
                }
            }
            let title = Value::str(if action == 3 { "b" } else { "a" });
            for (action, value) in [
                (1, Some(title)),
                (2, Some(Value::Number(i as f64))),
                (0, None),
            ] {
                step(sessions, &format!("{what}, action {action}"), |s| {
                    s.action(ActionsId(action), value.as_slice()).unwrap()
                });
            }
        }
    }
}

#[test]
fn a_root_list_and_its_neighbours_change_as_in_a_whole_render() {
    for (name, view) in KEPT {
        let mut sessions = sessions(&plan(view));
        assert_eq!(
            sessions[0].keeps_rows(),
            Some(false),
            "{name}: a short list"
        );
        script(&mut sessions, name);
        #[cfg(debug_assertions)]
        assert_eq!(sessions[0].retained(), sessions[1].retained(), "{name}");
    }
}

#[test]
fn a_turn_renders_what_it_reaches_of_a_root_with_a_long_list() {
    for (name, view) in KEPT {
        let mut sessions = sessions(&plan(view));
        let set = list(0..LONG);
        step(&mut sessions, name, |s| {
            s.action(ActionsId(3), core::slice::from_ref(&set)).unwrap()
        });
        assert_eq!(sessions[0].keeps_rows(), Some(true), "{name}");
        // A row is a button and its text. Each list is kept, a second one too.
        let second = view.contains("Second").then_some("second-60");
        for row in ["row-3", "row-3", "row-60"].into_iter().chain(second) {
            let [fast, full] = step(&mut sessions, name, |s| press(s, row));
            assert_eq!(fast, 2, "{name}: a press on {row}");
            assert!(
                full >= 2 * LONG,
                "{name}: a whole render makes {full} nodes"
            );
        }
        if name == "in a condition" || name.contains("content in") {
            // The list goes with its condition, and is kept again when it returns.
            for _ in 0..2 {
                step(&mut sessions, name, |s| {
                    s.action(ActionsId(0), &[]).unwrap()
                });
            }
        } else {
            for (action, value) in [(0, None), (1, Some(Value::str("b"))), (0, None)] {
                let [fast, _] = step(&mut sessions, name, |s| {
                    s.action(ActionsId(action), value.as_slice()).unwrap()
                });
                assert!(fast < 8, "{name}: action {action} renders {fast} nodes");
            }
        }
        assert_eq!(sessions[0].keeps_rows(), Some(true), "{name}");
        // A row added at the front moves the others.
        let more = list([900].into_iter().chain(0..LONG));
        step(&mut sessions, name, |s| {
            s.action(ActionsId(3), core::slice::from_ref(&more))
                .unwrap()
        });
        let [fast, _] = step(&mut sessions, name, |s| press(s, "row-60"));
        assert_eq!(fast, 2, "{name}: a press after an insertion");
    }
}

/// Rows of two shapes: a row that takes the other one is not the row it replaces, so the
/// list renders whole once, and its rows are sites from then on.
#[test]
fn a_root_list_whose_rows_change_shape_is_no_longer_kept() {
    let view = "if error:\n  text title\nfor item in items key=item:\n  if item == chosen:\n    text `chosen`\n  else:\n    Row(item=item, chosen=chosen)";
    let mut sessions = sessions(&plan(view));
    let set = list(0..LONG);
    let what = "two shapes";
    step(&mut sessions, what, |s| {
        s.action(ActionsId(3), core::slice::from_ref(&set)).unwrap()
    });
    assert_eq!(sessions[0].keeps_rows(), Some(true));
    let [first, _] = step(&mut sessions, what, |s| {
        s.action(ActionsId(2), &[Value::Number(4.)]).unwrap()
    });
    assert!(first > LONG, "{first}");
    assert_eq!(sessions[0].keeps_rows(), Some(false));
    let [next, _] = step(&mut sessions, what, |s| {
        s.action(ActionsId(2), &[Value::Number(5.)]).unwrap()
    });
    assert!(next < LONG, "{next}");
    script(&mut sessions, what);
}

/// Content and rows that a turn refuses together: the refusal names the site that a whole
/// render meets first, and both sessions stay as they were.
#[test]
fn a_root_refuses_a_turn_where_a_whole_render_does() {
    let refused = |sessions: &mut [Session; 2], what: &str, action, value: Option<Value>| {
        let [fast, full] = sessions.each_mut().map(|s| {
            let epoch = s.reader().epoch();
            let refused = s.action(ActionsId(action), value.as_slice()).err();
            assert_eq!(refused.is_some(), s.reader().epoch() == epoch, "{what}");
            refused.map(|e| format!("{e:?}"))
        });
        assert_eq!(fast, full, "{what}");
        fast.is_some()
    };
    let trap = "for i in [1] key=(i / divisor):\n  text `${i}`";
    let rows = "for item in items key=(item / divisor):\n  text `${item} ${title}`";
    for (view, limited) in [
        (format!("if error:\n  text title\n{trap}\n{rows}"), false),
        (format!("if error:\n  text title\n{rows}\n{trap}"), false),
        (
            format!("if !error:\n  text `a ${{title}}`\n{rows}\nif !error:\n  text `b ${{title}}`\nelse:\n  text `c ${{title}}`\n  text `d ${{title}}`\n  text `e ${{title}}`"),
            true,
        ),
    ] {
        let mut sessions = sessions(&plan(&view));
        let set = list(1..=LONG);
        step(&mut sessions, &view, |s| {
            s.action(ActionsId(3), core::slice::from_ref(&set)).unwrap()
        });
        assert_eq!(sessions[0].keeps_rows(), Some(true), "{view}");
        assert!(refused(&mut sessions, &view, 5, None), "{view}");
        step(&mut sessions, &view, |s| {
            s.action(ActionsId(0), &[]).unwrap()
        });
        step(&mut sessions, &view, |s| {
            s.action(ActionsId(0), &[]).unwrap()
        });
        if limited {
            // Each row holds the title, and so do two texts around the rows, or three where
            // `error` is set. The rows alone stay within the limit with the first title, and
            // the root with the second.
            let near = |n: usize| {
                let title = exact_plan::strings::MAX_STRING / n - 64;
                Some(Value::str(&"x".repeat(title)))
            };
            assert!(refused(&mut sessions, &view, 1, near(LONG)));
            assert!(!refused(&mut sessions, &view, 1, near(LONG + 2)));
            assert!(refused(&mut sessions, &view, 0, None), "one title more");
        }
    }
}

/// Every key of a list counts on top of the content before it, before a later key is run:
/// where both refuse, the size is reported, as where the rows are the root's own sites.
#[test]
fn a_root_list_charges_every_key_after_the_content_before_it() {
    let view = "if !error:\n  text `${title}`\nfor item in items key=(item == 69 ? item / divisor : item):\n  text `${item}`";
    let mut sessions = sessions(&plan(view));
    let set = list(0..LONG);
    step(&mut sessions, view, |s| {
        s.action(ActionsId(3), core::slice::from_ref(&set)).unwrap()
    });
    assert_eq!(sessions[0].keeps_rows(), Some(true));
    let near = Value::str(&"b".repeat(exact_plan::strings::MAX_STRING - 1_000));
    for s in &mut sessions {
        let mut refused = |action, args: &[Value]| {
            let error = s.action(ActionsId(action), args).unwrap_err();
            format!("{error:?}")
        };
        let key = refused(5, &[]);
        assert!(
            key.contains("NonFiniteKey") && key.contains("Region("),
            "{key}"
        );
        let size = refused(6, core::slice::from_ref(&near));
        assert!(
            size.contains("ValueTooLarge") && size.contains("Region("),
            "{size}"
        );
    }
}

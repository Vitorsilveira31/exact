//! A list whose keys stand keeps its rows' nodes and evaluates only their bound styles.
use super::*;

const SOURCE: &str = r#"type Dot = { id: number, x: number, y: number, n: number }

component App:
  state dots: Dot[64] = []
  state near = 0
  state shown = true
  state odd: Dot[64] = []
  action put(next: Dot[64]):
    dots = next
  action shift(by: number):
    near = by
  action toggle:
    shown = !shown
  action both(next: Dot[64], by: number):
    dots = next
    near = by
  action part(next: Dot[64]):
    odd = next
  view:
    main position="relative":
      if shown:
        view position="relative":
          for d in dots key=d.id:
            view position="absolute" left=(d.x - near) top=d.y width=10 height=10 background-color=(d.x > 50 ? "red" : "blue")
      for d in dots key=d.id:
        view position="absolute" width=10 height=10 translate=`${d.x - near}px ${d.y}px` opacity=(d.y > 50 ? 1 : 0.5)
      for d, i in dots key=i:
        view height=4 translate=`${d.x > 50 ? 1 : i}px ${near}px` opacity=(d.y > 0 ? 0.25 : 0.75)
      for d in odd key=d.id:
        view height=4 translate=`${range(d.n).length}px ${d.y}px`
      if near < 90:
        if shown:
          for d in dots key=d.id:
            view height=4 translate=`${d.y}px ${d.x + near}px`
      for o in odd key=o.id:
        view:
          for d in dots key=d.id:
            view height=4 translate=`${d.x + o.id}px ${d.y}px`
"#;
const PUT: u32 = 0;
const SHIFT: u32 = 1;
const TOGGLE: u32 = 2;
const BOTH: u32 = 3;
const PART: u32 = 4;

struct Random {
    seed: u64,
    /// Whether this turn's numbers include some that no length can hold.
    wild: bool,
}
impl Random {
    fn next(&mut self, below: u64) -> u64 {
        self.seed ^= self.seed << 13;
        self.seed ^= self.seed >> 7;
        self.seed ^= self.seed << 17;
        self.seed % below
    }
    fn number(&mut self) -> Value {
        Value::Number(match self.next(40) + 5 * u64::from(!self.wild) {
            0 => f64::NAN,
            1 => f64::INFINITY,
            2 => -1e39,
            3 => f64::from(f32::MAX),
            4 => 1e21,
            5 => -0.,
            6 => 1e-9,
            // Halfway between two 32-bit numbers.
            7 => 1. + 0.5_f64.powi(24),
            8..=15 => self.next(200) as f64 - 50.,
            _ => (self.next(2_000_000) as f64 - 500_000.) / 7e3,
        })
    }
    fn dots(&mut self, ids: &[u64], n: impl Fn(u64) -> f64) -> Value {
        let number = |id: u64| Value::Number(id as f64);
        let mut dot = |&id: &u64| {
            let fields = vec![
                number(id),
                self.number(),
                self.number(),
                Value::Number(n(id)),
            ];
            Value::Record(fields.into())
        };
        Value::list(ids.iter().map(&mut dot).collect())
    }
}

/// Run one action in both sessions. Both must accept it or refuse it alike.
fn act(sessions: &mut [Session; 2], id: u32, args: &[Value]) -> (usize, bool) {
    let mut answers = Vec::new();
    let saved = saved_nodes(sessions, |s| {
        answers.push(format!("{:?}", s.action(ActionsId(id), args)));
    });
    assert_eq!(answers[0], answers[1]);
    (saved, answers[0].starts_with("Ok"))
}

#[test]
fn refreshed_rows_equal_rendered_rows() {
    let p = contract::compile(SOURCE).unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    let mut random = Random {
        seed: 0x2545_F491_4F6C_DD1D,
        wild: false,
    };
    let mut ids: Vec<u64> = (0..12).collect();
    let (mut refreshed, mut refused) = (0, 0);
    let first = random.dots(&ids, |_| 1.);
    act(&mut sessions, PUT, &[first]);
    for turn in 0..600 {
        random.wild = random.next(6) == 0;
        // Mostly the keys stand. Otherwise a row leaves, comes or moves.
        match random.next(12) {
            0 if ids.len() > 1 => drop(ids.remove(random.next(ids.len() as u64) as usize)),
            1 if ids.len() < 20 => ids.push(100 + turn),
            2 => ids.reverse(),
            _ => {}
        }
        let (saved, accepted) = match random.next(8) {
            0 => act(&mut sessions, TOGGLE, &[]),
            1 => {
                let by = random.number();
                act(&mut sessions, SHIFT, &[by])
            }
            2 => {
                let (dots, by) = (random.dots(&ids, |_| 1.), random.number());
                act(&mut sessions, BOTH, &[dots, by])
            }
            3 => {
                // One row's text traps, and the turn leaves every row as it was.
                let bad = random.next(3) == 0;
                let dots = random.dots(&ids, |id| if bad && id % 5 == 0 { 1e6 } else { 2. });
                act(&mut sessions, PART, &[dots])
            }
            _ => {
                let dots = random.dots(&ids, |_| 1.);
                act(&mut sessions, PUT, &[dots])
            }
        };
        refreshed += usize::from(saved >= 2 * ids.len());
        refused += usize::from(!accepted);
    }
    assert!(refreshed > 300, "{refreshed} turns refreshed a list");
    assert!((10..100).contains(&refused), "{refused} turns were refused");
}

/// The root keeps the rows of a long list whose rows hold text. A long list that a refresh can
/// update is not kept, and the two stand beside each other in one node.
#[test]
fn long_lists_are_refreshed_beside_lists_whose_rows_are_kept() {
    let p = contract::compile(
        r#"type Dot = { id: number, x: number, y: number, n: number }

component App:
  state dots: Dot[128] = []
  state near = 0
  state shown = true
  action put(next: Dot[128]):
    dots = next
  action shift(by: number):
    near = by
  action toggle:
    shown = !shown
  action both(next: Dot[128], by: number):
    dots = next
    near = by
  view:
    main position="relative":
      if shown:
        text `${near}`
      for d in dots key=d.id:
        view position="absolute" width=10 height=10 translate=`${d.x - near}px ${d.y}px` opacity=(d.y > 50 ? 1 : 0.5)
      for d in dots key=d.id:
        text `${d.n}`
      if near < 90:
        for d in dots key=d.id:
          view height=4 translate=`${d.y}px ${d.x + near}px`
"#,
    )
    .unwrap();
    let mut sessions = root_lists::sessions(&p);
    let mut random = Random {
        seed: 0x9E37_79B9_7F4A_7C15,
        wild: false,
    };
    let least = rows::beside::LEAST as u64;
    let mut ids: Vec<u64> = (0..least + 4).collect();
    let mut refreshed = 0;
    for turn in 0..200 {
        // Mostly the keys stand. The lists also grow and shrink past the least that is kept.
        let stand = match random.next(8) {
            0 => ids.remove(random.next(ids.len() as u64) as usize) == u64::MAX,
            1 | 2 if ids.len() < 80 => {
                ids.push(1000 + turn);
                false
            }
            3 => {
                ids.reverse();
                false
            }
            _ => true,
        };
        let long = ids.len() as u64 >= least;
        let (kind, by) = (random.next(6), Value::Number(random.next(200) as f64));
        let dots = random.dots(&ids, |id| (id % 7) as f64);
        let worked = root_lists::step(&mut sessions, &format!("turn {turn}"), |s| {
            let (id, args) = match kind {
                0 => (TOGGLE, vec![]),
                1 => (SHIFT, vec![by.clone()]),
                2 => (BOTH, vec![dots.clone(), by.clone()]),
                _ => (PUT, vec![dots.clone()]),
            };
            s.action(ActionsId(id), &args).unwrap();
        });
        if kind > 2 && stand && long && turn > 0 && sessions[0].keeps_rows() == Some(true) {
            // Only the texts, whose items changed, render again.
            refreshed += usize::from(worked[0] <= ids.len() + 1);
        }
    }
    assert!(refreshed > 30, "{refreshed} turns refreshed both lists");
}

/// Positions kept as numbers charge the most text they could take. Only a render that spends
/// the budget on the text itself refuses the turn.
#[test]
fn a_refresh_near_the_text_limit_refuses_only_what_a_render_would() {
    const ROWS: usize = 8;
    let list = "for r in rows key=r.id:\n        view height=1 translate=`${r.x}px ${r.x}px`";
    // The list that fills the budget comes before the long text, and then after it.
    for places in [[list, ""], ["", list]] {
        let source = r#"type Row = { id: number, x: number }

component App:
  state big = ""
  state rows: Row[8] = []
  action grow(text: string):
    big = text
  action move(next: Row[8]):
    rows = next
  view:
    column:
      LIST
      if big != "":
        text "" testId=big
      LIST
"#;
        let source = source
            .replacen("LIST", places[0], 1)
            .replacen("LIST", places[1], 1);
        let p = contract::compile(&source).unwrap();
        let mut sessions = pair(&p, crate::DYNAMIC);
        let row = |id, x| Value::Record(vec![Value::Number(id as f64), Value::Number(x)].into());
        let at = |x: f64| Value::list((0..ROWS).map(|id| row(id, x)).collect());
        assert!(act(&mut sessions, 1, &[at(1.)]).1);
        // The rows need between 400 and 600 bytes with short numbers and 240 more with long
        // ones. Their upper bounds are 384 above the short.
        let spare = 600;
        let long = "x".repeat(exact_plan::strings::MAX_STRING - spare);
        assert!(act(&mut sessions, 0, &[Value::str(&long)]).1);
        for (x, fits) in [(7., true), (123456.789012345, false), (9., true)] {
            assert_eq!(act(&mut sessions, 1, &[at(x)]).1, fits, "{x}");
        }
    }
}

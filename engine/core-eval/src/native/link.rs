//! Writes the function for a callback, at build time. Each place on the callback's stack
//! and each of its locals is a variable of the kind it holds there. Jumps only go forward,
//! so each target is the end of a labelled block that opens at the start.
use crate::Step;
use alloc::{collections::BTreeMap, format, string::String, vec, vec::Vec};
use core::fmt::Write;
use exact_plan::{Opcode, Plan, Stdlib};

/// A shorter callback saves too little time to repay a function in every product that has one.
const FEWEST_STEPS: usize = 8;

/// The functions one product links. Equal callbacks share one.
#[derive(Default)]
pub struct Functions(BTreeMap<String, usize>);

impl Functions {
    /// The items that define the functions.
    pub fn write(&self, out: &mut String) {
        for (body, index) in &self.0 {
            writeln!(
                out,
                "    #[allow(unused)]\n    fn native_{index}(f: &mut exact_core_eval::Frame<'_>, s: &exact_core_eval::Step) -> Result<(), exact_core_eval::Trap> {{\n        use exact_core_eval::native::*;\n{body}    }}"
            )
            .unwrap();
        }
    }

    /// The name of the function for the callback of the `Map` or `Filter` at `at`.
    pub(crate) fn callback(&mut self, plan: &Plan, body: &[Linked], at: usize) -> Option<String> {
        let text = callback(plan, body, at)?;
        let next = self.0.len();
        let index = self.0.entry(text).or_insert(next);
        Some(format!("native_{index}"))
    }
}

/// A resolved instruction. Its jump target, if any, is a step.
pub(crate) struct Linked {
    pub op: Opcode,
    pub call: Option<Stdlib>,
    pub operand: u64,
}

impl Linked {
    pub fn new(op: Opcode, call: Option<Stdlib>, step: &Step) -> Self {
        let operand = step.operand;
        Self { op, call, operand }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
enum Kind {
    Number,
    Flag,
    /// A borrowed value of any kind.
    Any,
    /// What `at` found.
    Found,
    /// A value the callback made.
    Made,
}

impl Kind {
    fn letter(self) -> char {
        match self {
            Kind::Number => 'n',
            Kind::Flag => 'b',
            Kind::Any => 'a',
            Kind::Found => 'o',
            Kind::Made => 'v',
        }
    }

    /// The kind that holds both, where two paths meet.
    fn join(self, other: Self) -> Option<Self> {
        match (self, other) {
            (a, b) if a == b => Some(a),
            (Kind::Any, b @ (Kind::Number | Kind::Flag | Kind::Made)) => Some(b),
            (a @ (Kind::Number | Kind::Flag | Kind::Made), Kind::Any) => Some(a),
            _ => None,
        }
    }
}

#[derive(Clone, Default, PartialEq)]
struct Shape {
    stack: Vec<Kind>,
    locals: Vec<Kind>,
}

impl Shape {
    fn join(&self, other: &Self) -> Option<Self> {
        let both = |a: &[Kind], b: &[Kind]| -> Option<Vec<Kind>> {
            let pairs = a.iter().zip(b).map(|(a, b)| a.join(*b));
            pairs.collect::<Option<_>>().filter(|_| a.len() == b.len())
        };
        Some(Self {
            stack: both(&self.stack, &other.stack)?,
            locals: both(&self.locals, &other.locals)?,
        })
    }

    fn places(&self) -> impl Iterator<Item = (char, usize, Kind)> + '_ {
        let place = |side| move |(at, kind): (usize, &Kind)| (side, at, *kind);
        let locals = self.locals.iter().enumerate().map(place('x'));
        self.stack.iter().enumerate().map(place('s')).chain(locals)
    }
}

/// The locals in scope at each step; `None` where no path arrives.
fn locals(body: &[Linked]) -> Option<Vec<Option<usize>>> {
    let mut found = vec![None; body.len() + 1];
    let mut now = Some(0usize);
    for (at, step) in body.iter().enumerate() {
        now = found[at].or(now);
        found[at] = now;
        let Some(depth) = now else { continue };
        let target = step.operand as usize;
        match step.op {
            Opcode::BindLocal => now = Some(depth + 1),
            Opcode::DropLocal => now = Some(depth.checked_sub(1)?),
            Opcode::Jump | Opcode::JumpIfFalse | Opcode::JumpIfNone => {
                *found.get_mut(target)? = Some(depth);
                now = (step.op != Opcode::Jump).then_some(depth);
            }
            Opcode::Map | Opcode::Filter => {
                *found.get_mut(target)? = Some(depth);
                now = Some(depth + 2);
            }
            Opcode::Return => now = None,
            _ => {}
        }
    }
    Some(found)
}

fn callback(plan: &Plan, body: &[Linked], at: usize) -> Option<String> {
    let (run, end) = (at + 1, body[at].operand as usize);
    if end.checked_sub(run)? < FEWEST_STEPS {
        return None;
    }
    let mut writer = Writer {
        plan,
        outer: locals(body)?[at]?,
        labels: BTreeMap::new(),
        inputs: Vec::new(),
        records: Vec::new(),
        variables: Vec::new(),
        out: String::new(),
        branched: false,
        settled: false,
    };
    // A later path can narrow what a place holds where it joins an earlier one.
    while !writer.settled {
        writer.settled = true;
        writer.out.clear();
        writer.steps(body, run, end)?;
    }
    let mut out = String::from(
        "        fn body(o: &Outer<'_>, item: &Value, index: f64) -> Option<Value> {\n",
    );
    for (side, at, kind) in &writer.variables {
        let start = match kind {
            Kind::Number => "0f64",
            Kind::Flag => "false",
            Kind::Any => "item",
            Kind::Found => "Some(item)",
            Kind::Made => "Value::Unit",
        };
        let name = kind.letter();
        writeln!(out, "            let mut {side}{at}{name} = {start};").unwrap();
    }
    for target in writer.labels.keys().rev() {
        write!(out, "            'b{}: {{ ", target - run).unwrap();
    }
    write!(out, "\n{}        }}\n        ", writer.out).unwrap();
    let list = if body[at].op == Opcode::Filter {
        "filter"
    } else {
        "map"
    };
    let inputs = writer.inputs.iter().map(|(op, id)| match op {
        Opcode::LoadSlot => format!("Input::Slot({id}), "),
        _ => format!("Input::Derive({id}), "),
    });
    writeln!(
        out,
        "{list}(f, s, &Reads {{ inputs: &[{}], records: &{:?} }}, body)",
        inputs.collect::<String>(),
        writer.records,
    )
    .unwrap();
    Some(out)
}

/// Whether a derive is one literal, as `data` declares it.
fn constant(plan: &Plan, derive: u64) -> bool {
    let Some(row) = plan.derives.get(derive as usize) else {
        return false;
    };
    let code = plan.code_at(row.body);
    let mut body = exact_plan::bytecode::instructions(&code).map_while(Result::ok);
    let literal = matches!(
        body.next().map(|i| i.op),
        Some(Opcode::Number | Opcode::Bool)
    );
    literal && body.next().is_some_and(|i| i.op == Opcode::Return)
}

struct Writer<'a> {
    plan: &'a Plan,
    /// The locals of the code around the callback. Its item and index come next.
    outer: usize,
    labels: BTreeMap<usize, Shape>,
    inputs: Vec<(Opcode, u32)>,
    records: Vec<(u32, u32)>,
    variables: Vec<(char, usize, Kind)>,
    out: String,
    /// A jump was written, so what follows may not run for every item.
    branched: bool,
    settled: bool,
}

impl Writer<'_> {
    fn steps(&mut self, body: &[Linked], run: usize, end: usize) -> Option<()> {
        let mut now = Some(Shape::default());
        self.branched = false;
        for at in run..=end {
            if let Some(met) = self.labels.get(&at).cloned() {
                if let Some(shape) = &now {
                    self.meet(shape, at)?;
                }
                self.out.push_str("            }\n");
                now = Some(met);
            }
            let shape = now.as_mut()?;
            if at == end {
                let [kind] = shape.stack[..] else { return None };
                let value = self.value(0, kind)?;
                writeln!(self.out, "            Some({value})").unwrap();
                return shape.locals.is_empty().then_some(());
            }
            if !self.step(&body[at], shape, run..end)? {
                now = None;
                // Nothing reaches the steps up to the next target.
                self.labels.contains_key(&(at + 1)).then_some(())?;
            }
        }
        None
    }

    /// Convert what `from` holds to what the target holds, and remember a new target.
    fn meet(&mut self, from: &Shape, target: usize) -> Option<()> {
        let joined = match self.labels.get(&target) {
            Some(met) => met.join(from)?,
            None => from.clone(),
        };
        if self.labels.get(&target) != Some(&joined) {
            self.settled = false;
        }
        for ((side, at, had), (_, _, has)) in from.places().zip(joined.places()) {
            if had != has {
                let (a, b) = (had.letter(), has.letter());
                let read = match has {
                    Kind::Number => format!("num({side}{at}{a})?"),
                    Kind::Flag => format!("flag({side}{at}{a})?"),
                    _ => format!("{side}{at}{a}.clone()"),
                };
                self.name(side, at, has);
                writeln!(self.out, "            {side}{at}{b} = {read};").unwrap();
            }
        }
        self.labels.insert(target, joined);
        Some(())
    }

    fn name(&mut self, side: char, at: usize, kind: Kind) -> String {
        let found = self.variables.iter();
        if !found.clone().any(|v| *v == (side, at, kind)) {
            self.variables.push((side, at, kind));
        }
        format!("{side}{at}{}", kind.letter())
    }

    fn set(&mut self, side: char, places: &mut Vec<Kind>, kind: Kind, value: &str) {
        let name = self.name(side, places.len(), kind);
        places.push(kind);
        writeln!(self.out, "            {name} = {value};").unwrap();
    }

    fn number(&self, at: usize, kind: Kind) -> Option<String> {
        match kind {
            Kind::Number => Some(format!("s{at}n")),
            Kind::Any => Some(format!("num(s{at}a)?")),
            _ => None,
        }
    }

    fn flag(&self, at: usize, kind: Kind) -> Option<String> {
        match kind {
            Kind::Flag => Some(format!("s{at}b")),
            Kind::Any => Some(format!("flag(s{at}a)?")),
            _ => None,
        }
    }

    fn value(&self, at: usize, kind: Kind) -> Option<String> {
        match kind {
            Kind::Number => Some(format!("Value::Number(s{at}n)")),
            Kind::Flag => Some(format!("Value::Bool(s{at}b)")),
            Kind::Any => Some(format!("s{at}a.clone()")),
            Kind::Made => Some(format!("core::mem::take(&mut s{at}v)")),
            Kind::Found => None,
        }
    }

    /// Write one step. `false` if control never passes to the next.
    fn step(
        &mut self,
        step: &Linked,
        shape: &mut Shape,
        within: core::ops::Range<usize>,
    ) -> Option<bool> {
        use Opcode as O;
        let operand = step.operand;
        let Shape { stack, locals } = shape;
        match step.op {
            O::Number => {
                let bits = format!("f64::from_bits({operand})");
                self.set('s', stack, Kind::Number, &bits);
            }
            O::Bool => {
                let value = if operand == 0 { "false" } else { "true" };
                self.set('s', stack, Kind::Flag, value);
            }
            O::LoadLocal => {
                let index = usize::try_from(operand).ok()?;
                match index.checked_sub(self.outer) {
                    None => {
                        let value = format!("o.outer({index})?");
                        self.set('s', stack, Kind::Any, &value);
                    }
                    Some(0) => self.set('s', stack, Kind::Any, "item"),
                    Some(1) => self.set('s', stack, Kind::Number, "index"),
                    Some(own) => {
                        let own = own - 2;
                        let kind = *locals.get(own)?;
                        let copy = if kind == Kind::Made { ".clone()" } else { "" };
                        let value = format!("x{own}{}{copy}", kind.letter());
                        self.set('s', stack, kind, &value);
                    }
                }
            }
            // The list's one read of an input stands for a read by each item. A value
            // that can change is an input only if every item reads it.
            O::LoadSlot if !self.branched => self.input(step, stack)?,
            O::LoadDerive if !self.branched || constant(self.plan, operand) => {
                self.input(step, stack)?
            }
            O::BindLocal => {
                let kind = stack.pop()?;
                let from = format!("s{}{}", stack.len(), kind.letter());
                let from = match kind {
                    Kind::Made => format!("core::mem::take(&mut {from})"),
                    _ => from,
                };
                self.set('x', locals, kind, &from);
            }
            O::DropLocal => _ = locals.pop()?,
            O::Pop => _ = stack.pop()?,
            O::Field => {
                let at = stack.len().checked_sub(1)?;
                let Kind::Any = stack.pop()? else { return None };
                let value = format!("field(s{at}a, {operand})?");
                self.set('s', stack, Kind::Any, &value);
            }
            O::Unwrap => {
                let kind = stack.pop()?;
                let at = stack.len();
                let value = match kind {
                    Kind::Found => format!("s{at}o?"),
                    Kind::Any => format!("held(s{at}a)??"),
                    _ => return None,
                };
                self.set('s', stack, Kind::Any, &value);
            }
            O::Neg => {
                let kind = stack.pop()?;
                let value = format!("-{}", self.number(stack.len(), kind)?);
                self.set('s', stack, Kind::Number, &value);
            }
            O::Not => {
                let kind = stack.pop()?;
                let value = format!("!{}", self.flag(stack.len(), kind)?);
                self.set('s', stack, Kind::Flag, &value);
            }
            O::Add | O::Sub | O::Mul | O::Div | O::Rem | O::Lt | O::Le | O::Gt | O::Ge => {
                let (right, left) = (stack.pop()?, stack.pop()?);
                let a = self.number(stack.len(), left)?;
                let b = self.number(stack.len() + 1, right)?;
                let (sign, kind) = match step.op {
                    O::Add => ("+", Kind::Number),
                    O::Sub => ("-", Kind::Number),
                    O::Mul => ("*", Kind::Number),
                    O::Div => ("/", Kind::Number),
                    O::Lt => ("<", Kind::Flag),
                    O::Le => ("<=", Kind::Flag),
                    O::Gt => (">", Kind::Flag),
                    O::Ge => (">=", Kind::Flag),
                    _ => {
                        self.set('s', stack, Kind::Number, &format!("rem({a}, {b})"));
                        return Some(true);
                    }
                };
                self.set('s', stack, kind, &format!("{a} {sign} {b}"));
            }
            O::Eq | O::Ne => {
                let (right, left) = (stack.pop()?, stack.pop()?);
                let at = stack.len();
                let same = if (left, right) == (Kind::Any, Kind::Any) {
                    format!("equal(s{at}a, s{}a)?", at + 1)
                } else if [left, right].contains(&Kind::Flag) {
                    let (a, b) = (self.flag(at, left)?, self.flag(at + 1, right)?);
                    format!("{a} == {b}")
                } else {
                    let (a, b) = (self.number(at, left)?, self.number(at + 1, right)?);
                    format!("{a} == {b}")
                };
                // The step holds which of the two it answers.
                let not = if operand == 0 { "" } else { "!" };
                self.set('s', stack, Kind::Flag, &format!("{not}({same})"));
            }
            O::Call => self.call(step.call?, stack)?,
            O::Record => {
                let ty = u32::try_from(operand).ok()?;
                let count = self.plan.types.get(ty as usize)?.fields.len;
                let from = stack.len().checked_sub(count as usize)?;
                let fields: Option<Vec<String>> = (from..stack.len())
                    .map(|at| self.value(at, stack[at]))
                    .collect();
                let value = format!("record([{}])?", fields?.join(", "));
                stack.truncate(from);
                if !self.records.contains(&(ty, count)) {
                    self.records.push((ty, count));
                }
                self.set('s', stack, Kind::Made, &value);
            }
            O::Jump | O::JumpIfFalse | O::JumpIfNone => {
                let target = usize::try_from(operand).ok().filter(|t| *t <= within.end)?;
                let test = match step.op {
                    O::Jump => String::from("true"),
                    O::JumpIfFalse => {
                        let kind = stack.pop()?;
                        format!("!{}", self.flag(stack.len(), kind)?)
                    }
                    _ => match (stack.last()?, stack.len() - 1) {
                        (Kind::Found, at) => format!("s{at}o.is_none()"),
                        (Kind::Any, at) => format!("held(s{at}a)?.is_none()"),
                        _ => return None,
                    },
                };
                self.branched = true;
                writeln!(self.out, "            if {test} {{").unwrap();
                self.meet(shape, target)?;
                writeln!(
                    self.out,
                    "            break 'b{}; }}",
                    target - within.start
                )
                .unwrap();
                return Some(step.op != O::Jump);
            }
            _ => return None,
        }
        Some(true)
    }

    fn input(&mut self, step: &Linked, stack: &mut Vec<Kind>) -> Option<()> {
        let input = (step.op, u32::try_from(step.operand).ok()?);
        let found = self.inputs.iter().position(|i| *i == input);
        let index = found.unwrap_or_else(|| {
            self.inputs.push(input);
            self.inputs.len() - 1
        });
        self.set('s', stack, Kind::Any, &format!("o.input({index})?"));
        Some(())
    }

    fn call(&mut self, call: Stdlib, stack: &mut Vec<Kind>) -> Option<()> {
        let at = stack.len().checked_sub(call.arity())?;
        let kinds = stack.split_off(at);
        if call == Stdlib::At {
            let [Kind::Any, index] = kinds[..] else {
                return None;
            };
            let value = format!("at(s{at}a, {})?", self.number(at + 1, index)?);
            self.set('s', stack, Kind::Found, &value);
            return Some(());
        }
        let name = match call {
            Stdlib::Min => "min",
            Stdlib::Max => "max",
            Stdlib::Floor => "floor",
            Stdlib::Ceil => "ceil",
            Stdlib::Round => "round",
            Stdlib::Sin => "sin",
            Stdlib::Cos => "cos",
            Stdlib::Sqrt => "sqrt",
            _ => return None,
        };
        let arguments: Option<Vec<String>> = (kinds.iter().enumerate())
            .map(|(i, kind)| self.number(at + i, *kind))
            .collect();
        let value = format!("{name}({})", arguments?.join(", "));
        self.set('s', stack, Kind::Number, &value);
        Some(())
    }
}

use super::{
    call_form, entry, known, opcode, Checked, Condition, Disposition, Entry, Helper, Scope,
    StyleType,
};
use crate::plan::Plan;
use crate::resource::{comma, quote, slots};
use crate::visit_writes::finite_writes;
use exact_plan::bytecode::{
    js_binary_operator, js_number_literal, stdlib_list_stepped, stdlib_returns_option, Instruction,
    MAX_LIST_STEPS, MAX_VALUE_BYTES, MAX_VALUE_DEPTH, MAX_VALUE_NODES,
};
use exact_plan::{Code, Opcode, Stdlib, TypeKind, Value};

/// `form` with `{0}`, `{1}` and `{2}` replaced by the arguments, in one pass.
pub(crate) fn print(form: &str, args: &[impl AsRef<str>]) -> String {
    let mut out = String::new();
    let mut rest = form;
    while let Some(at) = rest.find('{') {
        out.push_str(&rest[..at]);
        match rest[at + 1..]
            .split_once('}')
            .and_then(|(n, after)| Some((args.get(n.parse::<usize>().ok()?)?, after)))
        {
            Some((arg, after)) => {
                out.push_str(arg.as_ref());
                rest = after;
            }
            None => {
                out.push('{');
                rest = &rest[at + 1..];
            }
        }
    }
    out + rest
}

impl Entry {
    pub(super) fn simple_read(&self) -> bool {
        !self.js.starts_with('[')
            && self
                .js
                .chars()
                .all(|c| c.is_ascii_alphanumeric() || "_$.[]".contains(c))
    }
}

pub(super) struct Subject {
    name: String,
    argument: String,
}

pub(super) fn option_test(top: &mut Entry, depth: usize, scope: &Scope, traps: bool) -> Entry {
    // A known arm can still have a subject whose evaluation may refuse.
    let tag = top.option_tag.filter(|_| scope.string_choices);
    let mut test = Entry {
        condition_taken: tag.filter(|_| traps),
        value: tag.filter(|_| !traps).map(Value::Bool),
        ..Entry::default()
    };
    if test.value.is_none() && top.value.is_none() && !top.simple_read() {
        // JumpIfNone leaves the subject on the stack for Unwrap. The test
        // and its arm share a name until the two paths meet.
        let name = format!("m{depth}");
        let argument = std::mem::replace(&mut top.js, name.clone());
        test.condition_key = scope.alternatives.then(|| format!("{name}={argument}"));
        test.subject = Some(std::rc::Rc::new(Subject { name, argument }));
    }
    test.js = format!("({}!==null)", top.js);
    test
}

impl Condition {
    pub(super) fn printed_len(&self) -> usize {
        self.js.len() + self.subject.as_ref().map_or(0, |s| s.argument.len())
    }

    pub(super) fn select(&self, yes: &str, no: &str) -> String {
        if let (None, Some(s)) = (self.taken, &self.subject) {
            if yes == s.name {
                return format!("({}??{no})", s.argument);
            }
        }
        let body = match self.taken {
            Some(taken) => format!("({},{})", self.js, if taken { yes } else { no }),
            None => conditional(&self.js, yes, no),
        };
        match &self.subject {
            Some(s) => format!("({}=>{body})({})", s.name, s.argument),
            None => body,
        }
    }

    pub(super) fn branch(&self, yes: &str, no: &str) -> String {
        let body = format!("if({}){{{yes}}}else{{{no}}}", self.js);
        match &self.subject {
            Some(s) => format!("{{const {}={};{body}}}", s.name, s.argument),
            None => body,
        }
    }
}

pub(crate) fn conditional(condition: &str, yes: &str, no: &str) -> String {
    let negated = condition
        .strip_prefix("(!")
        .and_then(|test| test.strip_suffix(')'));
    // A known right side that decides nothing leaves the left side.
    if yes == "true" && condition == no || yes == "false" && negated == Some(no) {
        return no.into();
    }
    // A short-circuit branch keeps its left operand on the stack.
    // Read it once even when the first test decides the result.
    if condition == no {
        return format!("({no}&&{yes})");
    }
    if negated == Some(no) {
        return format!("({no}||{yes})");
    }
    // $num returns a number or null. Its fallback must stay lazy even for zero.
    if yes.starts_with("$num(") && condition == format!("({yes}!==null)") {
        return format!("({yes}??{no})");
    }
    format!("({condition}?{yes}:{no})")
}

pub(crate) use exact_plan_analysis::arguments::primitive_arity;

pub(crate) fn primitive(op: Opcode, args: &[impl AsRef<str>], scalar: bool) -> String {
    if matches!(op, Opcode::Eq | Opcode::Ne) {
        let (a, b) = (args[0].as_ref(), args[1].as_ref());
        match (op, scalar) {
            (Opcode::Eq, true) => format!("({a}==={b})"),
            (Opcode::Ne, true) => format!("({a}!=={b})"),
            (Opcode::Eq, false) => format!("(equal({a},{b}))"),
            _ => format!("(!equal({a},{b}))"),
        }
    } else if let Some(bin) = js_binary_operator(op) {
        format!("({}{bin}{})", args[0].as_ref(), args[1].as_ref())
    } else {
        let Disposition::Lowered(form) = opcode(op) else {
            unreachable!("primitive opcode {op:?}");
        };
        print(form, args)
    }
}

pub(super) fn merge_entries(
    no: &mut [Entry],
    yes: Vec<Entry>,
    start: usize,
    test: &Condition,
    mut arms: Option<(&mut String, &mut String, String)>,
    scope: &super::Scope,
) -> Checked<()> {
    if no.len() != start + yes.len() {
        return Err("resource conditional arms need equal stack and local shapes".into());
    }
    fn source(value: &Entry) -> &str {
        value.binding.as_ref().map_or(&value.js, |(js, _)| js)
    }
    for (index, (no, yes)) in no[start..].iter_mut().zip(yes).enumerate() {
        no.needs_resource_projection |= yes.needs_resource_projection;
        let (yes_js, no_js) = (source(&yes), source(no));
        if yes_js != no_js {
            scope.spend(test.printed_len() + yes_js.len() + no_js.len())?;
            let js = if let Some((yes, no, prefix)) = arms.as_mut() {
                let name = format!("{prefix}{}", index + start);
                yes.push_str(&format!("var {name}={yes_js};"));
                no.push_str(&format!("var {name}={no_js};"));
                name
            } else {
                test.select(yes_js, no_js)
            };
            *no = Entry {
                style_type: yes.join_type(no),
                option: yes.option || no.option,
                needs_resource_projection: no.needs_resource_projection,
                ..entry(js, yes.scalar && no.scalar)
            };
        }
    }
    Ok(())
}

pub(super) fn unprojected_payload(js: String) -> Entry {
    Entry {
        needs_resource_projection: true,
        ..entry(js, false)
    }
}

pub(super) fn resource_failure(js: String) -> Entry {
    Entry {
        failure: true,
        option: true,
        ..unprojected_payload(js)
    }
}

pub(super) fn resource_value(plan: &Plan, id: u32) -> Entry {
    use crate::resource::sources::{form, Form};
    let js = format!("resources[{id}].value");
    let kind = plan.type_(plan.resources[id as usize].ty).kind;
    match form(kind) {
        Form::Scalar(_) => entry(js, true),
        _ => unprojected_payload(js),
    }
}

/// A constant as script, where it has one.
pub(super) fn literal(v: &Value) -> Option<String> {
    match v {
        Value::Number(n) => js_number_literal(*n),
        Value::Bool(b) => Some(b.to_string()),
        Value::Option(None) => Some("null".into()),
        Value::Option(Some(v)) if !matches!(**v, Value::Option(_)) => literal(v),
        v => v.as_str().map(quote),
    }
}

/// Whether `f` answers an option.
pub(super) fn optional_result(f: Stdlib) -> bool {
    stdlib_returns_option(f)
}

/// Apply the evaluator's standard function to arguments the build knows.
pub(crate) fn fold_function(plan: &Plan, f: Stdlib, args: &[Value]) -> Option<Value> {
    if f.arity() == 0 || f == Stdlib::PerformanceNow {
        return None;
    }
    exact_core_eval::calls::handler(f)?;
    fold_values(plan, args, |asm| {
        asm.call(f);
    })
}

pub(crate) fn fold_values(
    plan: &Plan,
    args: &[Value],
    emit: impl FnOnce(&mut exact_plan::asm::Asm),
) -> Option<Value> {
    let mut asm = exact_plan::asm::Asm::new();
    for i in 0..args.len() {
        asm.load_param(i as u16);
    }
    emit(&mut asm);
    let bytes = asm.finish();
    let steps = exact_core_eval::lower(&bytes).ok()?;
    let mut scope = crate::bindings::ConstantScope {
        params: args,
        ..Default::default()
    };
    exact_core_eval::run(&steps, plan, &mut scope).ok()
}

pub(crate) fn event_arguments(
    plan: &Plan,
    census: &mut crate::census::Census,
    scope: &super::Scope,
    handler: &exact_plan::HandlersRow,
    site: &str,
    body: String,
) -> String {
    let action = plan.action(handler.action);
    let (args, body) = if let Some((_, bound)) = plan.view_event(handler) {
        let payload = (bound.len..action.params.len)
            .enumerate()
            .map(|(i, param)| format!("const p{param}=e.args[{i}];"))
            .collect::<String>();
        (bound, payload + &body)
    } else {
        (handler.args, body)
    };
    if args.len == 0 {
        return body;
    }
    let mut scope = scope.clone();
    scope.ordered = true;
    let (bindings, checks, end) = action_arguments(plan, handler.action, args, |_, code| {
        census.expression(plan, code, &scope, site)
    });
    bindings + &checks + &body + &end
}

// Return the bindings, checks and closing code separately. A callback can
// stop propagation between evaluating all its arguments and checking them.
pub(crate) fn action_arguments(
    plan: &Plan,
    action: exact_plan::ActionsId,
    args: exact_plan::ArgsRange,
    mut expression: impl FnMut(usize, Code) -> String,
) -> (String, String, String) {
    use std::fmt::Write;
    let params = plan.action(action).params;
    let mut bindings = String::new();
    let mut checks = String::new();
    for (index, (arg, param)) in args.iter().zip(params.iter()).enumerate() {
        let code = plan.arg(arg).expr;
        let mut value = expression(index, code);
        let place = finite_writes::Site::Argument(code);
        if let Some(check) = finite_writes::argument_check(plan, action, param, place) {
            let name = quote(plan.str(plan.param(param).name));
            if args.len == 1 {
                value = format!("{check}({value},{name})");
            } else {
                checks.push_str(&format!("{check}(p{index},{name});"));
            }
        }
        // Keep the compact single call. The extra declaration costs more
        // after compression on pages with a pair of navigation buttons.
        if args.len == 1 {
            return ("((p0)=>{".into(), checks, format!("}})({value});"));
        }
        bindings.push_str(if index == 0 { "const " } else { "," });
        write!(bindings, "p{index}={value}").unwrap();
    }
    if !bindings.is_empty() {
        bindings.push(';');
    }
    (bindings, checks, String::new())
}

pub(super) fn load_slot(
    plan: &Plan,
    scope: &Scope,
    code: Code,
    id: u32,
    format_numbers: bool,
) -> Checked<Entry> {
    let slot = plan.slots.get(id as usize).ok_or("unreached state")?;
    let kind = plan.type_(slot.ty).kind;
    let fold = scope.string_choices || format_numbers && kind == TypeKind::Number;
    if fold && crate::bindings::fixed_slot(plan, id) {
        if let Some(value) = super::constant(plan, slot.init, &Scope::default()).and_then(known) {
            return Ok(value);
        }
    }
    let option = kind == TypeKind::Option;
    let bool_val = kind == TypeKind::Bool;
    let scalar_text = bool_val || kind == TypeKind::Number;
    let mut value = scope.slot(
        plan,
        id,
        slots(plan)
            .binary_search(&id)
            .map_err(|_| crate::bindings::missing::why(plan, id, code))?,
    );
    if scope.gesture
        && crate::control::gesture_values::slots(plan)
            .values()
            .any(|slot| *slot == id)
    {
        value = format!("(e._fields?.get({id})??{value})");
    }
    Ok(Entry {
        option,
        scalar_text,
        bool_val,
        slot: (option || scope.swatch.is_some() || scope.validate_only).then_some(id),
        ..entry(value, false)
    })
}

// Only skip later rows for comparisons that cannot refuse or run another callback.
pub(super) fn find_first(plan: &Plan, ops: &[Instruction], end: usize) -> bool {
    use Opcode::*;
    for op in ops {
        if op.pc >= end {
            return op.pc == end && op.op == Call && op.args[0] == Stdlib::First as u64;
        }
        match op.op {
            LoadLocal | LoadParam | LoadSlot | LoadItem | LoadIndex | LoadBound | Field
            | Number | Bool | Str | Eq | Ne | Lt | Le | Gt | Ge | Not => (),
            LoadDerive if !crate::derive::read_may_refuse(plan, op.args[0] as u32) => (),
            _ => return false,
        }
    }
    false
}

pub(super) fn selection_slot(
    plan: &Plan,
    code: Code,
    ops: &[Instruction],
    item: usize,
    callback_end: Option<usize>,
) -> Option<u32> {
    let end = ops[0].args[0] as usize;
    if ops[0].op != Opcode::Filter || callback_end == Some(end) {
        return None;
    }
    let mut body = exact_plan::bytes::Reader::new(plan.code(code));
    body.bytes(ops.get(1)?.pc).ok()?;
    let (slot, local) = exact_plan::bytecode::membership_count(body, end)?;
    (usize::from(local) == item && plan.type_(plan.slot(slot).ty).kind == TypeKind::List)
        .then_some(slot.0)
}

pub(super) fn membership_count(visible: &str, selected: &str, budget: Option<bool>) -> Entry {
    let body = if let Some(page) = budget {
        let measure = crate::control_emission::when(page);
        let size = measure(",size");
        let add = measure("size=pageSize(x,size);");
        format!(
            "const s=new Set;let i=0,n=0{size};\
            for(const x of a){{$step(1);while(!s.has(x)&&i<b.length){{$step(1);s.add(b[i++])}}\
            if(s.has(x)){{{add}n++}}}}return n"
        )
    } else {
        "const s=new Set(b);return a.reduce((n,x)=>n+s.has(x),0)".into()
    };
    Entry {
        style_type: Some(StyleType::Number),
        ..entry(
            format!("(a=>{{if(!a.length)return 0;const b={selected};{body}}})({visible})"),
            true,
        )
    }
}

// A flat list has one root and one node per item. Only text consumes bytes.
pub(super) fn bounded_list(values: &[Entry]) -> bool {
    MAX_VALUE_DEPTH > 0
        && values.len() < MAX_VALUE_NODES as usize
        && values
            .iter()
            .try_fold(MAX_VALUE_BYTES, |left, item| {
                let bytes = match item.value.as_ref()? {
                    Value::Bool(_) | Value::Number(_) => 0,
                    s => s.as_str()?.len(),
                };
                left.checked_sub(bytes as u64)
            })
            .is_some()
}

pub(super) fn check_list(plan: &Plan, value: &mut Entry) {
    Helper::CheckedList.require(plan);
    value.js = format!(
        "$checkedList({},{MAX_VALUE_BYTES},{MAX_VALUE_NODES},{MAX_VALUE_DEPTH})",
        value.js
    );
}

pub(super) fn inline_derive(
    plan: &Plan,
    id: u32,
    scope: &Scope,
    errors: Option<&mut Vec<super::CollectedError>>,
    traps: &mut bool,
) -> Checked<Entry> {
    let d = &plan.derives[id as usize];
    let option = plan.type_(d.ty).kind == exact_plan::TypeKind::Option;
    if let Some(kind) = scope.proof_kind {
        return super::analysis::proof_read(plan, scope, kind, id, option);
    }
    let owner = scope.owner(plan, d.owner)?;
    let mut value = super::lower_checked(plan, d.body, &owner, errors, traps, None)?;
    if scope.string_choices && value.condition_key.is_none() {
        value.condition_key = Some(value.js.clone());
    }
    *traps |= finite_writes::finish_derive(plan, id, &mut value.js, false);
    value.option = option;
    // A settled derive is an evaluation of its own.
    if Helper::ListSteps.needed(plan) && !d.unsettled {
        value.js = format!("$derive('',false,()=>{})", value.js);
    }
    Ok(value)
}

pub(super) fn ordered_instruction(plan: &Plan, instruction: &Instruction) -> bool {
    matches!(instruction.op, Opcode::CallFn | Opcode::Div | Opcode::Rem)
        || can_refuse(plan, instruction)
}

pub(crate) fn can_refuse(plan: &Plan, instruction: &Instruction) -> bool {
    let id = instruction.args[0] as usize;
    match instruction.op {
        Opcode::Concat | Opcode::Unwrap => true,
        Opcode::List => id > 1,
        Opcode::Call => Stdlib::from_wire(id as u8).is_some_and(super::call_can_refuse),
        Opcode::LoadDerive => crate::derive::read_may_refuse(plan, id as u32),
        _ => false,
    }
}

pub(crate) fn page_read(plan: &Plan, op: Opcode, id: u32) -> Option<String> {
    if op == Opcode::CurrentResource
        && crate::resource::sources::platform(plan, plan.resource(exact_plan::ResourcesId(id)))
    {
        return Some(format!(
            "(resources[{id}].enabled&&resources[{id}].platform.sequence>0)"
        ));
    }
    let field = match op {
        Opcode::CurrentResource if plan.pagination(exact_plan::ResourcesId(id)).is_none() => {
            return Some(format!("$current({id})"));
        }
        Opcode::CurrentResource => "current",
        Opcode::HasMoreResource => "hasMore",
        Opcode::CappedResource => "capped",
        Opcode::PendingMoreResource => "pendingMore",
        Opcode::FailedMoreResource => "failedMore",
        Opcode::FailureMoreResource => "failureMore",
        _ => return None,
    };
    Some(format!("resources[{id}].{field}"))
}

fn request_scope(plan: &Plan) -> Scope {
    let page = !plan.resource_pages.is_empty();
    Scope {
        page,
        turns: page,
        visit: (!plan.visit_inputs.is_empty()).then_some("p0"),
        ..Default::default()
    }
}

pub(crate) fn request_expr(plan: &Plan, code: exact_plan::Code) -> Checked<String> {
    super::lower(plan, code, &request_scope(plan))
}

/// Why [`request_expr`] refuses `code`, for a caller that does not need the script. A chain of
/// derives can double in print at each link, so the search stops at the limit of a probe.
pub(crate) fn request_refusal(plan: &Plan, code: exact_plan::Code) -> Option<String> {
    let scope = Scope {
        budget: Some(Default::default()),
        ..request_scope(plan)
    };
    super::lower(plan, code, &scope).err()
}

/// Whether an action with this call can lengthen a stored list, so that each turn starts from
/// a longer one.
pub(super) fn joins_lists(i: &Instruction) -> bool {
    i.op == Opcode::Call && i.args[0] == Stdlib::Concat as u64
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum ListWork {
    None,
    Steps,
    Callbacks,
}

pub(super) fn list_work(ops: &[Instruction]) -> ListWork {
    let mut work = ListWork::None;
    for i in ops {
        if matches!(i.op, Opcode::Map | Opcode::Filter) {
            return ListWork::Callbacks;
        }
        if i.op == Opcode::Call
            && Stdlib::from_wire(i.args[0] as u8).is_some_and(stdlib_list_stepped)
        {
            work = ListWork::Steps;
        }
    }
    work
}

// Each evaluation gets one counter, shared by calls and their nested callbacks. Only a page of
// a resource has a limit on the size of a value.
pub(super) fn list_budget(ops: &[Instruction], page: bool, each: bool) -> String {
    let mut out = String::new();
    let work = list_work(ops);
    if work != ListWork::None {
        out.push_str(
            "let $left=pageSteps;const $step=n=>{if(($left-=n)<0)throw Error('IterationLimit');};",
        );
    }
    if work == ListWork::Callbacks && each {
        out.push_str(concat!(
            "const $each=(items,filter,fn)=>{let size;const kept=[];",
            "for(let i=0;i<items.length;i++){$step(1);const v=fn(items[i],i);",
            "if(filter&&!v)continue;const item=filter?items[i]:v;",
            "size=pageSize(item,size);kept.push(item)}return kept};"
        ));
    }
    if page {
        return out;
    }
    out.replace("pageSteps", &MAX_LIST_STEPS.to_string())
        .replace("let size;", "")
        .replace("size=pageSize(item,size);", "")
}

fn counted_list_call(plan: &Plan, f: Stdlib, args: &[Entry], page: bool) -> Checked<Entry> {
    use Stdlib::*;
    let split;
    let body = match f {
        Range => {
            Helper::Range.require(plan);
            "if(Number.isInteger(a)&&a>=0)$step(a);return $range(a)"
        }
        Join => {
            Helper::CheckedJoin.require(plan);
            return Ok(entry(format!(
                "((a,b)=>{{$step(a.length);return $checkedJoin(a,b,{})}})({},{})",
                exact_plan::strings::MAX_STRING, args[0].js, args[1].js
            ), true));
        }
        Sum => "$step(a.length);return a.reduce((s,x)=>s+x,0)",
        Concat => "$step(a.length+b.length);return a.concat(b)",
        Flat => "$step(a.length);for(const list of a)$step(list.length);return a.flat()",
        Split => {
            // One part over the whole limit is refused, whatever the turn has left. A shared
            // function receives `$step` and cannot read what is left.
            split = format!(
                "const parts=a.split(b,{});$step(parts.length);return parts.map(p=>p.toWellFormed())",
                MAX_LIST_STEPS + 1
            );
            &split
        }
        Graphemes => {
            Helper::Graphemes.require(plan);
            "const parts=$segments(a);$step(parts.length);return parts"
        }
        Slice => concat!(
            "if(typeof a==='string')return a.slice(b,c).toWellFormed();",
            "const index=n=>{n=Math.trunc(n)||0;return n<0?Math.max(a.length+n,0):Math.min(n,a.length)};",
            "$step(Math.max(0,index(c)-index(b)));return a.slice(b,c)"
        ),
        Includes => concat!(
            "if(typeof a==='string')return a.includes(b);",
            "for(const x of a){$step(1);if(x===b||x!==x&&b!==b)return true}return false"
        ),
        IndexOf => concat!(
            "if(typeof a==='string')return a.indexOf(b);",
            "for(let i=0;i<a.length;i++){$step(1);if(a[i]===b)return i}return -1"
        ),
        _ => return Err(format!("unhandled stepped list function {f:?}")),
    };
    let args = comma(args.iter().map(|v| v.js.as_str()));
    let mut value = entry(
        format!("((a,b,c)=>{{{body}}})({args})"),
        matches!(f, Sum | Includes | IndexOf),
    );
    if page && matches!(f, Concat | Flat | Split | Graphemes) {
        value.js = format!("pageValue({})", value.js);
    }
    Ok(value)
}

/// A standard call, folded where its arguments are constant, else printed by its disposition.
/// With a `budget`, a call on a list counts its steps; the flag is that of [`list_budget`].
pub(super) fn call(
    plan: &Plan,
    stack: &mut Vec<Entry>,
    f: Stdlib,
    traps: &mut bool,
    ordered: bool,
    budget: Option<bool>,
    analysed: Option<&Entry>,
) -> Checked<Entry> {
    let args = stack.split_off(stack.len().checked_sub(f.arity()).ok_or("call arguments")?);
    if let Some(page) = budget.filter(|_| stdlib_list_stepped(f)) {
        *traps = true;
        return counted_list_call(plan, f, &args, page);
    }
    let folded = match analysed {
        Some(value) => value.value.clone(),
        None => {
            let constant: Option<Vec<Value>> = args.iter().map(|arg| arg.value.clone()).collect();
            constant.and_then(|args| fold_function(plan, f, &args))
        }
    };
    if let Some(folded) = folded.and_then(known) {
        return Ok(folded);
    }
    // The spelling of `range` selects how rows are drawn, so its own steps stay uncounted.
    let counted = plan.facts.development && stdlib_list_stepped(f) && f != Stdlib::Range;
    let mut steps = None;
    if counted {
        Helper::ListSteps.require(plan);
        steps = Some(counted_list_call(plan, f, &args, false)?.js);
    }
    if ordered && f == Stdlib::Join && !counted {
        Helper::CheckedJoin.require(plan);
        *traps = true;
        return Ok(entry(
            format!(
                "$checkedJoin({},{},{})",
                args[0].js,
                args[1].js,
                exact_plan::strings::MAX_STRING
            ),
            true,
        ));
    }
    if ordered && f == Stdlib::Range {
        Helper::RangeLimit.require(plan);
    }
    if f == Stdlib::ParseNumber {
        if let Some((row, index)) = &args[0].projection {
            Helper::Parsed.require(plan);
            return Ok(Entry {
                option: true,
                style_type: Some(StyleType::Number),
                ..entry(format!("$parsed({row},{index})"), false)
            });
        }
    }
    let text = |i: usize| args.get(i)?.value.as_ref()?.as_str();
    use Stdlib::{
        At, Concat, ElementsFromPoint, First, Flat, Graphemes, Range, Slice, SortBy, Split,
    };
    let (disposition, helper) = call_form(f, |i| args[i].value.clone());
    let list = matches!(
        f,
        Concat | Flat | Slice | Split | Graphemes | Range | SortBy | ElementsFromPoint
    );
    let (style_type, empty) = match f {
        First | At => (args[0].selected_type(), false),
        Flat | SortBy => (args[0].style_type, args[0].empty),
        Slice => {
            let bound = |i: usize| args[i].value.as_ref()?.as_number().map(f64::trunc);
            let empty = match (bound(1), bound(2)) {
                (_, Some(0.0)) => true,
                (Some(a), Some(b)) => a >= b && (a < 0.0) == (b < 0.0),
                _ => args[1].simple_read() && args[1].js == args[2].js,
            };
            (args[0].style_type, args[0].empty || empty)
        }
        Concat => (args[0].join_type(&args[1]), args[0].empty && args[1].empty),
        _ => (
            match f.returns() {
                "string" | "list<string>" | "option<string>" => Some(StyleType::Text),
                "number" | "list<number>" | "option<number>" => Some(StyleType::Number),
                _ => None,
            },
            false,
        ),
    };
    let mut value = match disposition {
        Disposition::Lowered(_) if f == Stdlib::ToString && args[0].needs_resource_projection => {
            Err("resource text needs a scalar projection".into())
        }
        Disposition::Lowered(form) => {
            if let Some(helper) = helper {
                *traps |= matches!(helper, Helper::Range);
                helper.require(plan);
            }
            let option = optional_result(f);
            let scalar_text = f == Stdlib::ToString && args[0].scalar_text;
            let bool_text = f == Stdlib::ToString && args[0].bool_val;
            Ok(Entry {
                option,
                text_bound: scalar_text.then_some(32),
                number_text: scalar_text && !bool_text,
                bool_text,
                ..entry(
                    match (f, text(0)) {
                        (Stdlib::FormatShortcut, Some(chord)) => {
                            crate::shortcuts::labels(chord, &args[1].js)
                        }
                        _ => print(form, &args),
                    },
                    !option && !list,
                )
            })
        }
        Disposition::Elsewhere(_) if f == Stdlib::QuerySelectorAll => {
            Helper::SelectIds.require(plan);
            let mut ids = print("$selectIds(r,{0})", &args);
            if let Some(authored) = crate::projection::props::idref::field::authored(plan) {
                ids = format!("{ids}.map(id=>id{authored})");
            }
            Ok(entry(ids, false))
        }
        Disposition::Elsewhere(_) if f == Stdlib::ElementFromPoint => Ok(Entry {
            option: true,
            ..entry(print("elementFromPoint({0},{1})", &args), false)
        }),
        Disposition::Elsewhere(_) if f == ElementsFromPoint => {
            Ok(entry(print("elementsFromPoint({0},{1})", &args), false))
        }
        Disposition::Elsewhere(_) if f == Stdlib::Params => {
            let names = crate::routes::codec::CodecSpec::from_plan(plan).param_names();
            let index = text(1).and_then(|name| names.iter().position(|n| n == name));
            let index = index.ok_or("params() needs the literal name of a path parameter")?;
            let list = format!("{}.stack.flatMap(e=>e[4][{index}]||[])", args[0].js);
            Ok(entry(list, false))
        }
        Disposition::Elsewhere(_) if plan.router.is_some() && f != Stdlib::PerformanceNow => {
            if f == Stdlib::EncodeRouteSegment && (args[0].number_text || args[0].bool_text) {
                let mut e = args.into_iter().next().unwrap();
                if e.number_text {
                    e.js = format!("{}.replace('+','%2B')", e.js);
                    // Only `+` in scientific notation (`1e+21`) escapes to `%2B` (+2 bytes).
                    e.text_bound = e.text_bound.map(|b| b + 2);
                }
                e.number_text = false;
                e.bool_text = false;
                e.scalar = true;
                Ok(e)
            } else {
                Ok(entry(crate::routes::call(plan, f, &args)?, false))
            }
        }
        _ => Err(format!("resource standard function:{f:?}")),
    }?;
    value.js = steps.unwrap_or(value.js);
    value.style_type = style_type;
    value.empty = empty;
    // The escape helper checks expansion before allocating its output on every path.
    if ordered && f == Stdlib::EscapeHtml {
        *traps = true;
    } else if ordered
        && super::calls::check(f) == super::calls::CallCheck::StringExtent
        && value
            .text_bound
            .is_none_or(|b| b > exact_plan::strings::MAX_STRING)
    {
        Helper::CheckedText.require(plan);
        *traps = true;
        value.js = format!(
            "$checkedText({},{})",
            value.js,
            exact_plan::strings::MAX_STRING
        );
    }
    Ok(value)
}

#[cfg(test)]
#[path = "expr_print_tests.rs"]
mod tests;

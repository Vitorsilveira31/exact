//! A dial of the design that changes while the app runs (LLP 1172.020 E3). Its
//! value is one custom property on the app's root. Each token that follows it
//! is a custom property there too, because `var()` is resolved on the element
//! that declares it. A step so writes one property and visits no element.
use crate::{
    census::Census, control_emission::pick, mode, plan::Plan, resource::quote, web_persist,
};
use exact_plan::{BindingsRow, DialsRow, Value};
use exact_plan_kernel_helpers::bridge;
use std::fmt::Write;

pub(crate) fn enabled(plan: &Plan) -> bool {
    !plan.dials.is_empty()
}

/// Whether derive `id` is the value of a dial, which the page computes at each turn.
pub(crate) fn evaluates(plan: &Plan, id: usize) -> bool {
    plan.dials.iter().any(|dial| dial.value.0 as usize == id)
}

/// The text of token `index` in `tuple`, when it follows a dial.
fn formula<'a>(plan: &'a Plan, index: usize, tuple: u32) -> Option<&'a str> {
    let row = &plan.theme[index];
    let text = match row.slices.len {
        0 => row.value,
        n => plan.theme_slices[(row.slices.start + tuple.min(n - 1)) as usize].value,
    };
    let text = plan.str(text);
    text.contains("var(--exact-dial-").then_some(text)
}

/// Whether a colour that reads `names` follows a dial in one of `tuples`.
pub(crate) fn follows(plan: &Plan, names: &[Box<str>], tuples: &mode::Tuples) -> bool {
    enabled(plan)
        && names
            .iter()
            .filter_map(|name| mode::token_index(plan, name))
            .any(|index| tuples.iter().any(|&t| formula(plan, index, t).is_some()))
}

/// The CSS of `value` in `tuple`, with the formula of each token that follows a
/// dial. `print` prints a style. The tokens are found by printing it again with
/// a colour of its own for each, so that another colour with the value a token
/// has at the default stays as it is.
pub(crate) fn print(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    tuple: u32,
    names: &[Box<str>],
    printer: impl Fn(&exact_kernel_style::StyleProps) -> Result<String, String>,
) -> Result<String, String> {
    let plain = printer(&mode::read(plan, binding, value, tuple)?.0)?;
    let open: Vec<_> = names
        .iter()
        .filter(|_| enabled(plan))
        .filter_map(|name| mode::token_index(plan, name))
        .filter_map(|index| Some((index, formula(plan, index, tuple)?)))
        .collect();
    if open.is_empty() {
        return Ok(plain);
    }
    let marked = mode::read(plan, binding, value, tuple + bridge::tuples(plan))?.0;
    let mut css = printer(&marked)?;
    for (index, text) in open {
        let mut mark = String::new();
        let colour = exact_kernel_style::ColorValue::Fixed(bridge::dial_mark(index));
        exact_kernel_style::gradient::color_css(&mut mark, colour);
        if !css.contains(&mark) || plain.contains(&mark) {
            return Err(format!(
                "`{}` changes while the app runs, and {:?} mixes it into another colour. Name the mix as a token of the design",
                plan.str(plan.theme[index].name),
                value.text()
            ));
        }
        css = css.replace(&mark, text);
    }
    Ok(css)
}

/// The element that declares the dial and the tokens that follow it. An embedded
/// app has one sheet for both of its mounts: the first selector is the root in the
/// page's own tree, inside `@scope`, and the second is the root in a shadow tree.
pub(crate) fn root(census: &Census) -> &'static str {
    match (&census.fragment, &census.embed) {
        (Some(_), _) => ":scope",
        (None, Some(_)) => ":scope,[data-exact-app]",
        (None, None) => ":root",
    }
}

/// The dials at their defaults.
pub(crate) fn sheet(plan: &Plan, census: &Census) -> String {
    let mut css = String::new();
    for dial in &plan.dials {
        let (root, name, initial) = (root(census), plan.str(dial.name), dial.initial);
        write!(css, "{root}{{--exact-dial-{name}:{initial}}}").unwrap();
    }
    css
}

/// The slot of a dial that the page keeps.
fn kept(plan: &Plan, census: &Census, dial: &DialsRow) -> Option<u32> {
    let body = plan.derives[dial.value.0 as usize].body;
    crate::derive::dependencies(plan, body)
        .into_iter()
        .find(|&id| web_persist::persisted(plan, census, id))
}

/// The script that gives each kept dial its saved value before the first paint. It
/// computes the value with the dial's own derive, as the page does when it starts. A
/// page with sign-in keeps a value for each account, so it waits for the account. The
/// markup of a request goes into a published document, which has the script.
pub(crate) fn head(plan: &Plan, census: &Census) -> Result<String, String> {
    if census.markup_only || crate::admission::auth::declared(plan) {
        return Ok(String::new());
    }
    let mut rows = Vec::new();
    for dial in &plan.dials {
        let Some(id) = kept(plan, census, &dial) else {
            continue;
        };
        let key = web_persist::key(
            census.app_id.as_deref(),
            plan.str(plan.slots[id as usize].name),
        );
        let slots = crate::resource::slots(plan);
        let slot = slots.binary_search(&id).map_err(|_| "unreached dial")?;
        let value = crate::resource::expr(plan, plan.derives[dial.value.0 as usize].body)?;
        let (key, name) = (quote(&key), plan.str(dial.name));
        rows.push(format!("[{key},'--exact-dial-{name}',s{slot}=>{value}]"));
    }
    Ok(crate::control_emission::optional(!rows.is_empty(), || {
        let script = crate::events::compact_script(include_str!("dial-head.js"));
        let script = script.replacen("KEPT_DIALS", &rows.join(","), 1);
        format!("<script>{script}</script>")
    }))
}

/// `writeDials()`, which writes each property whose value the last turn changed.
pub(crate) fn runtime(plan: &Plan, census: &Census) -> Result<String, String> {
    if !enabled(plan) {
        return Ok(String::new());
    }
    let own = census.fragment.is_some() || census.embed.is_some();
    let root = crate::control_emission::choose(own, "r", "document.documentElement");
    let (mut state, mut writes, mut start) = (String::new(), String::new(), "");
    for (i, dial) in plan.dials.iter().enumerate() {
        let value = crate::resource::expr(plan, plan.derives[dial.value.0 as usize].body)?;
        let name = plan.str(dial.name);
        if kept(plan, census, &dial).is_some() {
            // The head's script has shown the saved value, unless it could not run.
            write!(
                state,
                "let dial{i}=+({root}.style.getPropertyValue('--exact-dial-{name}')||{});",
                dial.initial
            )
            .unwrap();
            start = "writeDials();";
        } else {
            write!(state, "let dial{i}={};", dial.initial).unwrap();
        }
        write!(writes, "{{const v={value};if(v!==dial{i}){root}.style.setProperty('--exact-dial-{name}',dial{i}=v);}}").unwrap();
    }
    Ok(format!("{state}function writeDials(){{{writes}}}{start}"))
}

/// Write the dials where a turn is accepted, and again where it is put back: a
/// turn within it can have been accepted. A field's blur belongs to the turn that
/// leaves its route, which writes for both.
pub(crate) fn turn(plan: &Plan, mut source: String) -> Result<String, String> {
    if enabled(plan) {
        let blur = pick(plan.facts.route_blur.get(), "if(!routeBlur.field)");
        for (anchor, when) in [("/*mode.accept*/", blur), ("/*mode.refuse*/", "")] {
            source = crate::active::events::replace_once(
                &source,
                anchor,
                &format!("{when}writeDials();{anchor}"),
            )?;
        }
    }
    Ok(source)
}

//! Focus uses the same site and row identities as the DOM projection.
use crate::control::Inert;
use crate::control_emission::{choose, optional};
use crate::events::Template;
use crate::{expr, plan::Plan, projection::props};
use exact_kernel_style::PropId;
use exact_plan::{RegionKind, RegionsId, Value};

pub(crate) fn reachable(plan: &Plan, site: usize) -> bool {
    let node = plan.node(exact_plan::NodesId(site as u32));
    crate::regions::included(plan, node.parent, node.arm)
        && enclosing(plan, site).all(|(region, arm)| may_show(plan, region, arm))
}

/// The arms that can show: [`reachable`] accepts them, and no constant subject leaves one out.
/// Published plans hold no arm of the second kind around drawn children, but the census also checks
/// the plan with every arm.
pub(crate) fn shown_arms(plan: &Plan) -> Vec<bool> {
    plan.arms_where(|arm, id| {
        let region = plan.region(id);
        may_show(plan, id, arm)
            && crate::bindings::constant_arm(plan, region)
                .is_none_or(|taken| region.arms.iter().nth(taken) == Some(arm))
    })
}

fn may_show(plan: &Plan, id: RegionsId, arm: exact_plan::ArmsId) -> bool {
    match plan.region(id).kind {
        RegionKind::When => selected_arm(plan, id, arm).unwrap_or(true),
        RegionKind::Each => row_count(plan, id) != Some(0),
        _ => true,
    }
}

fn enclosing<'a>(
    plan: &'a Plan<'_>,
    site: usize,
) -> impl Iterator<Item = (RegionsId, exact_plan::ArmsId)> + 'a {
    props::idref::arms(plan, site)
        .into_iter()
        .map(|arm| (plan.arm(arm).region, arm))
}

fn arm_value(plan: &Plan, id: RegionsId) -> Option<Value> {
    let region = plan.region(id);
    let scope = crate::expr::Scope::at_arm(plan, region.arm);
    expr::constant(plan, region.subject, &scope)
}

fn selected_arm(plan: &Plan, id: RegionsId, arm: exact_plan::ArmsId) -> Option<bool> {
    let Value::Bool(yes) = arm_value(plan, id)? else {
        return None;
    };
    Some(plan.region(id).arms.iter().nth(usize::from(!yes)) == Some(arm))
}

fn row_count(plan: &Plan, id: RegionsId) -> Option<usize> {
    if let Some(Value::List(items)) = arm_value(plan, id) {
        return Some(items.len());
    }
    // A literal range gives its cardinality without materializing its rows.
    crate::list_hint::literal_range(plan, plan.region(id).subject)
        .filter(|&n| n >= 0.0)
        .map(|n| n as usize)
}

fn row_sites(plan: &Plan, site: usize) -> Vec<RegionsId> {
    enclosing(plan, site)
        .map(|(region, _)| region)
        .filter(|region| plan.region(*region).kind == RegionKind::Each)
        .collect()
}

fn mounted_count(plan: &Plan, site: usize, within: bool) -> usize {
    enclosing(plan, site).fold(1usize, |count, (id, arm)| match plan.region(id).kind {
        RegionKind::Each if within => count,
        RegionKind::Each => count.saturating_mul(row_count(plan, id).unwrap_or(0)),
        RegionKind::When if selected_arm(plan, id, arm) == Some(true) => count,
        _ => 0,
    })
}

pub(crate) fn validate(
    plan: &Plan,
    from: Option<usize>,
    id: &str,
    command: &str,
) -> Result<(), String> {
    // With mounted references the calling row supplies the unique target
    // after commit, including IDs whose value depends on live data.
    if plan.facts.mounted_refs || from.is_some_and(|site| !reachable(plan, site)) {
        return Ok(());
    }
    let origin = from.map_or_else(Vec::new, |site| row_sites(plan, site));
    // The acting row breaks ties between mounted copies after the action commits.
    if command == "focus" && !origin.is_empty() {
        return Ok(());
    }
    let mut nearest = 0;
    let mut same_row_mounted = 0usize;
    let mut mounted = 0usize;
    let aliases = plan.facts.dialog_row_ids.borrow();
    for site in 0..plan.nodes.len() {
        let named = aliases.get(&site).map(String::as_str) == Some(id)
            || props::literal(plan, site, PropId::Id).as_deref() == Some(id);
        if !named || !reachable(plan, site) {
            continue;
        }
        let target = row_sites(plan, site);
        if !target.is_empty() && origin.starts_with(&target) {
            if target.len() > nearest {
                nearest = target.len();
                same_row_mounted = 0;
            }
            if target.len() == nearest {
                same_row_mounted += mounted_count(plan, site, true);
            }
        }
        mounted = mounted.saturating_add(mounted_count(plan, site, false));
    }
    let ambiguous = if nearest > 0 {
        same_row_mounted > 1
    } else {
        mounted > 1
    };
    if ambiguous {
        return Err(format!("browser Command {command} target {id:?} is ambiguous; use an id unique to the mount or call {command} from its keyed row"));
    }
    Ok(())
}

pub(crate) fn row(plan: &Plan, site: usize) -> String {
    if !crate::commands::selected(plan).focus || !props::has_prop(plan, site, PropId::Id) {
        return String::new();
    }
    let node = plan.node(exact_plan::NodesId(site as u32));
    let copied = plan.facts.mounted_refs && plan.facts.dialog_row_ids.borrow().contains_key(&site);
    if !plan.repeated(node.arm) && !copied {
        return String::new();
    }
    let alias = props::idref::repeated_id(plan, site)
        .map_or_else(|| "null".into(), |id| crate::resource::quote(&id));
    format!(",focus:[{alias},k]")
}

pub(crate) fn wire_rows(plan: &Plan, hooks: &mut crate::control_emission::RowHooks) {
    if crate::commands::selected(plan).focus {
        hooks.record.push_str("rememberFocusRow(node,row);");
    }
    if plan.facts.mounted_refs {
        hooks
            .attrs
            .push_str("if(name==='id'&&scopedIds.get(node)===value)continue;");
    }
}

/// The selectors of the pages of a plan that keeps covered pages in the document. A covered page
/// has its own copy of each id. After its turn opens a page, `commandTargets` takes the copy in
/// that page. `commandVisit` is the visit that was on top when the turn began. Any other command
/// reaches its own page and what no other page covers, and a covered page does not reach the page
/// on top. The box around all pages also matches `page`, but its element has no key of its own.
pub(crate) struct Pages {
    /// Any page.
    page: &'static str,
    /// A page below the one on top. The list of a wide split stays visible there.
    under: &'static str,
    /// A page below another that is inert.
    pub(crate) covered: &'static str,
}
pub(crate) fn pages(plan: &Plan) -> Option<Pages> {
    let split = crate::routes::split::selected(plan);
    let paged = split
        || crate::resource::outlet_key(plan).is_some()
        || crate::plan::has_prop(
            plan.bindings.iter(),
            exact_kernel_style::PropId::NavigationKey,
        );
    let pick = |plain, all| if split { all } else { plain };
    let covered = r#"[data-route-pane=""][inert]"#;
    (crate::routes::joined(plan) && paged).then(|| Pages {
        page: pick("[data-route-pane]", "[data-route-pane],[data-route-top]"),
        under: pick(
            covered,
            r#"[data-route-pane=""][inert],[data-route-top="false"]"#,
        ),
        covered: pick(
            covered,
            r#":is([data-route-pane=""],[data-route-top="false"])[inert]"#,
        ),
    })
}

/// The elements of `group` that an action with row key `key` can mean.
pub(crate) fn targets(covers: bool) -> &'static str {
    choose(
        covers,
        "commandTargets(group,key)",
        "focusRowTargets(group.rows,key,group.nodes)||group.nodes",
    )
}

/// The reader of the language around an element. An element that cannot take focus has one too.
pub(crate) fn language(covers: bool) -> String {
    include_str!("lang-of.js").replace("/*lang.targets*/", targets(covers))
}

pub(crate) fn runtime(
    plan: &Plan,
    development: bool,
    select_text: bool,
    reveal: bool,
    reveal_end: bool,
    geometry: bool,
    metrics: bool,
    target_action: bool,
    claims: bool,
    pages: Option<Pages>,
    inert: Inert,
) -> Result<String, String> {
    const APPLY: &str = "if(apply)return apply(node);";
    let covers = pages.is_some();
    let targets = targets(covers);
    let ambiguous = choose(
        covers,
        "return warnFocus(id,nodes.size?'ambiguous':'inert');",
        "return warnFocus(id,'ambiguous');",
    );
    // An inert scroller in view can still move, and then its events report where it is.
    let check_inert = optional(metrics, || match &pages {
        Some(pages) => format!("(!includeInert||parent.matches('{}'))&&", pages.covered),
        None => "!includeInert&&".into(),
    });
    let (args, check_aria, action) =
        match (geometry || metrics, select_text || reveal || target_action) {
            (true, _) if metrics => (
                ",apply,includeAriaHidden,includeInert",
                "!includeAriaHidden&&",
                APPLY,
            ),
            (true, _) => (",apply,includeAriaHidden", "!includeAriaHidden&&", APPLY),
            (_, true) => (",apply", "", APPLY),
            _ => ("", "", ""),
        };
    let refusal = |warning| if development { warning } else { "return;" };
    let missing = "const outside=r.ownerDocument.getElementById(id);return warnFocus(id,outside&&!r.contains(outside)?'outside the mount':'missing');";
    let mut target =
        crate::routes::select_template(include_str!("focus-target.js"), "covered", covers);
    let keyed = plan.regions.iter().any(|row| row.kind == RegionKind::Each);
    target = crate::routes::select_template(&target, "keyed", keyed);
    if keyed {
        let blocked = if covers || crate::plan::has_prop(plan.bindings.iter(), PropId::Inert) {
            inert.blocks("node")
        } else {
            "false".into()
        };
        target = target.replace("ROW_BLOCKED", &blocked);
    }
    target = crate::routes::select_template(&target, "focus-claim", claims);
    if let Some(pages) = pages {
        target = target
            .replace("COVERED", pages.covered)
            .replace("UNDER", pages.under)
            .replace("PAGE", pages.page);
    }
    if let Inert::Modal(covered) = inert {
        const INERT: &str = "parent.hasAttribute('inert')";
        let covers = covered.map_or_else(String::new, |c| format!("||parent.matches('{c}')"));
        let blocks = format!("{INERT}&&(parent===node.closest('[inert],dialog:modal'){covers})");
        target = target.replace(INERT, &blocks);
    }
    let mut script = crate::control_emission::parts(
        target,
        &[
            ("targets", targets),
            ("target-arg", args),
            ("check-aria", check_aria),
            ("check-inert", &check_inert),
            ("target-action", action),
            ("focus-missing", refusal(missing)),
            ("focus-ambiguous", refusal(ambiguous)),
            ("focus-inert", refusal("return warnFocus(id,'inert');")),
            (
                "focus-hidden",
                refusal("return warnFocus(id,'aria-hidden');"),
            ),
        ],
    )?;
    script.push_if(geometry, include_str!("geometry.js"));
    let reveals = "function revealById([id,block,inline,behavior],key){focusById(id,key,node=>node.scrollIntoView({block:block??undefined,inline:inline??undefined,behavior:behavior??undefined}));}\n";
    script.push_if(reveal && !reveal_end, reveals);
    if reveal && reveal_end {
        let begins =
            "node=>beginReveal(()=>revealAims(node,block??'start',inline??'nearest'))||node.";
        script.push_str(&reveals.replace("node=>node.", begins));
    }
    if select_text {
        let claim = choose(claims, "r._claim=true;", "");
        // WebKit places a caret on release after focus has selected the text.
        // A drag can end outside the mount, so clear the request on the next press too.
        script.push_str(&format!(
            "let selectedOnPress;
for(const type of ['mousedown','mouseup'])r.addEventListener(type,e=>{{
  const node=selectedOnPress?.deref();
  selectedOnPress=null;
  if(type==='mouseup'&&!e.button&&node?.contains(e.target)&&node.matches(':focus'))e.preventDefault();
}},true);
function selectTextById(id,key){{focusById(id,key,node=>{{
  {claim}node.select?.();
  if(node.select&&node.matches(':active'))selectedOnPress=new WeakRef(node);
}});}}
"
        ));
    }
    script.push_if(development, "function warnFocus(id,reason){console.warn('Focus target '+id+' is '+reason+'. Use a visible, unique id inside the mount.');}\n");
    Ok(script)
}

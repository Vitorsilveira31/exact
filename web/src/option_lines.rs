//! A `select` whose menu shows the line under an option's title: HTML's
//! [customizable select](https://html.spec.whatwg.org/multipage/form-elements.html#the-selectedcontent-element).
//!
//! The option holds a `span` and a `small`, and the closed control copies the chosen option into
//! `selectedcontent`, where the `small` is hidden. The `span` ends with the space that separates
//! the two texts for a parser or a browser that draws an option as plain text.
use crate::plan::Plan;
use crate::projection::{nodes, props};
use exact_kernel_style::PropId;
use exact_plan::NodesId;
use std::collections::BTreeSet;

const LINE: &str = "\t\n";
pub(crate) const ROW: &str = "optionLines";

/// The selects with such a menu, and their options that have a line. A `select multiple` shows its
/// options in the page and has no closed control.
fn sites<'a>(plan: &'a Plan<'_>) -> &'a BTreeSet<usize> {
    plan.facts.option_lines.get_or_init(|| {
        let mut sites = BTreeSet::new();
        for option in exact_core_plan::option_lines(plan) {
            let node = plan.node(option);
            let above = exact_core_plan::ancestor_nodes(plan, node.parent, node.arm);
            let selects = above.into_iter().map(|id| id.0 as usize).filter(|&site| {
                props::direct(plan, site, PropId::Type) == Some("select")
                    && !nodes::several(plan, site)
            });
            let selects: Vec<_> = selects.collect();
            if !selects.is_empty() {
                sites.insert(option.0 as usize);
                sites.extend(selects);
            }
        }
        sites
    })
}

pub(crate) fn any(plan: &Plan) -> bool {
    !sites(plan).is_empty()
}

/// Whether the site is such a select, or an option with a line in one.
pub(crate) fn has(plan: &Plan, site: usize) -> bool {
    sites(plan).contains(&site)
}

/// The first child of the select. `type=button` keeps it from submitting the form in a browser
/// that takes it for an ordinary button.
pub(crate) fn button(site: NodesId, suffix: &str) -> String {
    let id = site.0;
    format!("<button type=\"button\" data-k=\"s{id}{suffix}\"><selectedcontent data-k=\"c{id}{suffix}\"></selectedcontent></button>")
}

pub(crate) fn button_row(site: usize) -> String {
    format!("{{tag:'button',key:'s{site}'+k,attrs:{{type:'button'}},children:[{{tag:'selectedcontent',key:'c{site}'+k,attrs:{{}},children:[]}}]}}")
}

/// The escaped text of an option as its two elements.
pub(crate) fn markup(site: NodesId, suffix: &str, text: &str) -> String {
    let id = site.0;
    let (title, line) = text.split_once(LINE).unwrap_or((text, ""));
    format!("<span data-k=\"t{id}{suffix}\">{title}{LINE}</span><small data-k=\"l{id}{suffix}\">{line}</small>")
}

/// A parser from before the customizable select drops the elements of an option. The rows of such a
/// browser then hold the text alone, as its page does.
pub(crate) const RUNTIME: &str = "const optionTags=(()=>{const s=document.createElement('select');s.innerHTML='<option><small>';return s.querySelector('small')})();\
function optionLines(key,text){if(!optionTags)return {text};const line=text.indexOf('\\t\\n')+2;return {children:[{tag:'span',key:'t'+key,attrs:{},text:text.slice(0,line)},{tag:'small',key:'l'+key,attrs:{},text:text.slice(line)}]}}";

/// The closed control starts with the font and colours of the browser's other selects, and `:where`
/// lets the author's win. A disabled one keeps the browser's ink. A browser without `base-select`
/// draws its own menu.
const CSS: &str = "@supports(appearance:base-select){\
:where(select:has(>button)){font:-webkit-small-control;background:Field}\
:where(select:enabled:has(>button)){color:FieldText}\
select:has(>button),select:has(>button)::picker(select){appearance:base-select}\
select:has(>button)::picker(select){color:CanvasText;background:Canvas;max-width:min(24em,100vw)}\
select:has(>button) option:not([hidden]){display:grid;grid-template-columns:auto 1fr;gap:0 .5em;align-content:center;padding-block:.35em}\
select:has(>button) option small{grid-column:2;font-size:.85em;white-space:normal;color:color-mix(in srgb,currentColor 65%,transparent)}\
selectedcontent small{display:none}}";

pub(crate) fn css(plan: &Plan) -> &'static str {
    crate::control_emission::pick(any(plan), CSS)
}

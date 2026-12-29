//! Navigation projection and development inspection read the same live facts.
use exact_core::{
    scene_delta::{columns::Value, StringProperty, TextNode},
    style_ir::Display,
};
use exact_core_plan::Site;
use exact_plan::Plan;
use exact_schema::{bars::fact, NodeType, PropId};

pub(crate) fn search_control(columns: Option<&dyn exact_core::scene_delta::columns::Set>) -> bool {
    columns.is_some_and(
        |c| matches!(c.get(PropId::ToolbarPlacement as u16), Some(Value::Str(s)) if *s == "search"),
    )
}

/// Whether the scopes of a search field wait for its first character (LLP 1263.002 D1).
fn scopes_on_entry(columns: Option<&dyn exact_core::scene_delta::columns::Set>) -> bool {
    columns.is_some_and(|c| c.get(PropId::SearchScopeActivation as u16).is_some())
}

/// The value of `-exact-button-role` as the item's flags carry it (LLP 1172.023.000 R10).
fn button_role(columns: Option<&dyn exact_core::scene_delta::columns::Set>) -> u32 {
    if !cfg!(any(not(exact_core_product), exact_header_default)) {
        return 0;
    }
    match columns.and_then(|c| c.get(PropId::ButtonRole as u16)) {
        Some(Value::Str(s)) => s.with_str(|word| match word {
            "close" => 1,
            "cancel" => 2,
            "confirm" => 3,
            _ => 0,
        }),
        _ => 0,
    }
}

fn bar_flags(columns: Option<&dyn exact_core::scene_delta::columns::Set>) -> u32 {
    let mut flags = button_role(columns) << 13;
    let pair =
        |key: PropId, first: &str, second: &str| match columns.and_then(|c| c.get(key as u16)) {
            Some(Value::Str(s)) => s.with_str(|word| {
                if word == first {
                    1u32
                } else if word == second {
                    2
                } else {
                    0
                }
            }),
            _ => 0,
        };
    if cfg!(any(not(exact_core_product), exact_bar_axis)) {
        flags |= pair(PropId::BarAxis, "horizontal-only", "vertical-preferred") << 18;
    }
    if cfg!(any(not(exact_core_product), exact_bar_priority)) {
        flags |= pair(PropId::VisibilityPriority, "low", "high") << 21;
    }
    if cfg!(any(not(exact_core_product), exact_bar_placement)) {
        flags |= pair(PropId::ToolbarPlacement, "pinned-trailing", "overflow") << 23;
    }
    flags
}

#[cfg_attr(not(exact_native), allow(dead_code))]
pub(super) struct BarNode {
    pub facts: u32,
    pub role: Option<String>,
    pub bar: Option<String>,
    pub disabled: bool,
    pub node_type: NodeType,
    pub search_control: bool,
    pub scopes_on_entry: bool,
    pub bar_flags: u32,
}

pub(super) fn read(row: &TextNode, site: Site, plan: &Plan) -> Result<BarNode, String> {
    let props_read = &row.properties;
    let owned = |key| props_read.owned(key).map_err(|e| format!("{e:?}"));
    let role = owned(StringProperty::RoleTokens)?;
    let semantic_tag = owned(StringProperty::SemanticTag)?;
    let has_href = props_read
        .string(StringProperty::Href)
        .is_some_and(|s| !s.with_str(str::is_empty));
    let bar = owned(StringProperty::NavigationBar)?;
    let columns = props_read.carried();
    let columns = columns.as_deref();
    let column = |id: PropId| columns?.get(id as u16);
    let disabled = matches!(column(PropId::Disabled), Some(Value::Bool(true)));
    let has_popover = column(PropId::Popover).is_some();
    let opens = matches!(column(PropId::Popovertarget), Some(Value::Str(s)) if !s.with_str(str::is_empty))
        || matches!(column(PropId::Commandfor), Some(Value::Str(s)) if !s.with_str(str::is_empty));
    let node_type = if site.hidden {
        NodeType::View
    } else {
        NodeType::from_wire(site.node_type).expect("admitted node kind")
    };
    let search_control = search_control(columns);
    let facts = fact::from_attrs(fact::BarAttrs {
        node_type: Some(node_type),
        role: role.as_deref(),
        heading_level: props_read.heading_level().map(i64::from),
        control_type: Some(site.control(plan).unwrap_or("text")),
        semantic_tag: semantic_tag.as_deref(),
        has_href,
        has_popover,
        id: None,
        navigation_bar: bar.as_deref(),
        display_none: site.hidden || row.layout.is_some_and(|l| l.display == Display::None),
        authored_appearance_none: row.layout.is_some_and(|l| l.appearance & 0x0b == 10),
        disabled,
        press: site.press,
        opens: opens || search_control,
        back: None,
    });
    Ok(BarNode {
        facts,
        role,
        bar,
        disabled,
        node_type,
        search_control,
        scopes_on_entry: scopes_on_entry(columns),
        bar_flags: bar_flags(columns),
    })
}

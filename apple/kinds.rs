//! Scene kinds for Apple host selection and UIKit admission (LLP 1258.003 D4).
use exact_plan::{BindingKind, NodesId, NodesRow, Plan};
use exact_scene_images::{Host, Kind};
use exact_schema::{ControlKind, NodeType, PropId};

pub use exact_core_plan::native_tables::literal_string;
use exact_core_plan::native_tables::unsupported_field_type;

pub fn control_kind(plan: &Plan, n: &NodesRow) -> Option<ControlKind> {
    let (mut ty, mut role, mut has_val) = (None, None, false);
    for b in n
        .bindings
        .iter()
        .map(|i| plan.binding(i))
        .filter(|b| b.kind == BindingKind::Prop)
    {
        match PropId::from_wire(b.id) {
            Some(PropId::Type) => ty = literal_string(plan, b.expr),
            Some(PropId::AccessibilityRole) => role = literal_string(plan, b.expr),
            Some(PropId::Value | PropId::Start) => has_val = true,
            _ => {}
        }
    }
    ControlKind::from_parts(NodeType::from_wire(n.node_type)?, ty, role, has_val)
}

pub fn native_kind(plan: &Plan, node: &NodesRow) -> Option<Kind> {
    exact_scene_images::kind_of_schema(
        NodeType::from_wire(node.node_type)?,
        control_kind(plan, node),
    )
}

pub fn date_button(plan: &Plan) -> bool {
    use exact_core_plan::{node_bindings, BindingKey};
    plan.nodes.iter().any(|node| {
        native_kind(plan, &node) == Some(Kind::Date)
            && !node_bindings(plan, &node).any(|b| b.is_prop(PropId::Multiple))
    })
}

pub fn scene_table() -> serde_json::Value {
    serde_json::from_str(include_str!("../scene/tables/scene.json")).expect("scene schema")
}

#[derive(Debug)]
pub struct KindRefusal {
    pub key: String,
    pub description: String,
    pub guidance: String,
    pub nodes: Vec<NodesId>,
}

impl KindRefusal {
    pub fn message(&self) -> String {
        format!(
            "UIKit cannot present {}. {}",
            self.description, self.guidance
        )
    }
}

/// A host that checks Canvas surfaces separately supplies its own drawer diagnostics.
pub fn kind_refusals(plan: &Plan, canvas_handled: bool) -> Vec<KindRefusal> {
    let mut sites = std::collections::BTreeMap::<_, Vec<_>>::new();
    for (index, node) in plan.nodes.iter().enumerate() {
        if let Some(kind) = native_kind(plan, &node).filter(|kind| !kind.presented(Host::Uikit)) {
            sites
                .entry(kind.name())
                .or_default()
                .push(NodesId(index as u32));
        }
    }
    let mut refusals = unsupported_fields(plan);
    if sites.is_empty() {
        return refusals;
    }
    let scene = scene_table();
    let kinds = scene["kinds"].as_array().unwrap().iter().filter_map(|row| {
        let refusal = row.get("uikit_refusal")?;
        if canvas_handled && row["uikit_drawer"] == true {
            return None;
        }
        Some(KindRefusal {
            nodes: sites.remove(row["name"].as_str().unwrap())?,
            key: refusal["key"].as_str().unwrap().into(),
            description: refusal["description"].as_str().unwrap().into(),
            guidance: refusal["guidance"].as_str().unwrap().into(),
        })
    });
    refusals.extend(kinds);
    refusals
}

/// The `input` types that UIKit would show as plain text. It has a picker for `color`.
fn unsupported_fields(plan: &Plan) -> Vec<KindRefusal> {
    let mut sites = std::collections::BTreeMap::<_, Vec<_>>::new();
    for (index, node) in plan.nodes.iter().enumerate() {
        let ty = (node.node_type == NodeType::TextInput as u8)
            .then(|| crate::popovers::last_prop(plan, &node, PropId::Type))
            .flatten();
        let word = ty.and_then(|ty| unsupported_field_type(plan, &ty));
        if let Some(word) = word.filter(|word| *word != "color") {
            sites.entry(word).or_default().push(NodesId(index as u32));
        }
    }
    let refusal = |(word, nodes)| KindRefusal {
        key: format!("host.ios.unpresented-control.{word}"),
        description: format!("input type={word:?}"),
        guidance: "Use a `select` of the values to offer, or a text field.".into(),
        nodes,
    };
    sites.into_iter().map(refusal).collect()
}

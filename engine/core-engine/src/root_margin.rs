//! `intersect-margin`, in the order top, right, bottom and left.
use exact_plan::{BindingKind, NodesRow, Plan};

/// How far a viewport reaches past its edges. Each bit of `percent` marks a side that counts in
/// percent of the viewport's width.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub(crate) struct RootMargin {
    pub sides: [f32; 4],
    pub percent: u32,
}

impl RootMargin {
    pub fn read(plan: &Plan, node: &NodesRow) -> Self {
        let mut margin = Self::default();
        let id = exact_schema::PropId::IntersectMargin as u16;
        let binding = (node.bindings.iter().map(|id| plan.binding(id)))
            .find(|b| b.kind == BindingKind::Prop && b.id == id);
        let value = binding.and_then(|b| exact_core_plan::literal_value(plan, &b));
        let Some(text) = value.as_ref().and_then(|v| v.as_str()) else {
            return margin;
        };
        let mut parts = text.split_ascii_whitespace();
        let Some(top) = parts.next() else {
            return margin;
        };
        let right = parts.next().unwrap_or(top);
        let bottom = parts.next().unwrap_or(top);
        let left = parts.next().unwrap_or(right);
        for (i, part) in [top, right, bottom, left].iter().enumerate() {
            let number = if let Some(percent) = part.strip_suffix('%') {
                margin.percent |= 1 << i;
                percent
            } else {
                part.trim_end_matches("px")
            };
            margin.sides[i] = number.parse::<f64>().unwrap_or_default().clamp(-1e30, 1e30) as f32;
        }
        margin
    }
}

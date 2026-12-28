//! What of its shapes a plan binds to state, for the hosts that link their readers separately.
use super::*;

/// Whether a drawing binds an outline, which its host reads from the scene.
pub fn binds_outlines(plan: &Plan) -> bool {
    (0..plan.nodes.len() as u32).any(|site| has_bound_path(plan, site))
}

/// Whether a drawing binds anything of a shape besides its paint. Other elements keep these
/// properties without drawing them.
pub fn binds_shapes(plan: &Plan) -> bool {
    use NodeType::*;
    (0..plan.nodes.len() as u32).any(|site| {
        let node = plan.node(NodesId(site));
        let circle = match NodeType::from_wire(node.node_type) {
            Some(SvgCircle) => true,
            Some(SvgPath | SvgPolyline | SvgPolygon | SvgLine | SvgRect | SvgEllipse) => false,
            _ => return false,
        };
        let scalar = |style| match style {
            StyleId::R => circle,
            StyleId::StrokeWidth | StyleId::StrokeOpacity | StyleId::StrokeDasharray | StyleId::StrokeDashoffset => {
                true
            }
            _ => false,
        };
        has_bound_path(plan, site)
            || node.bindings.iter().any(|id| {
                let b = plan.binding(id);
                b.kind == BindingKind::Style
                    && StyleId::from_bit(b.id.into()).is_some_and(scalar)
                    && matches!(value(plan, b.expr), Value::Bound)
            })
    })
}

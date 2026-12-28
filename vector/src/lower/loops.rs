//! What a drawing holds, in document order, and its loops.

use super::*;

/// Where a child or a region stands: in an arm of a region, or directly in a node.
pub(super) type Place = (Option<ArmsId>, Option<NodesId>);

pub(super) fn inside(site: u32) -> Place {
    (None, Some(NodesId(site)))
}

/// The nodes and regions of each place, with their document order.
pub(super) struct Tree<'a> {
    nodes: Vec<(Place, u32, u32)>,
    regions: Vec<(Place, u32, &'a RegionsRow)>,
}

fn at<T>(items: &[(Place, u32, T)], place: Place) -> &[(Place, u32, T)] {
    let start = items.partition_point(|x| x.0 < place);
    &items[start..start + items[start..].iter().take_while(|x| x.0 == place).count()]
}

impl<'a> Tree<'a> {
    /// Also returns the `svg` nodes.
    pub(super) fn of(plan: &'a Plan) -> (Vec<u32>, Self) {
        // The place of an item is in a drawing when the outermost region around it is.
        let drawn = |mut parent: Option<NodesId>, mut arm: Option<ArmsId>| loop {
            match (parent, arm) {
                (Some(p), _) => {
                    let ty = NodeType::from_wire(plan.node(p).node_type);
                    break ty.is_some_and(|t| t == NodeType::Svg || t.is_svg_element());
                }
                (None, Some(a)) => {
                    let region = plan.region(plan.arm(a).region);
                    (parent, arm) = (region.parent, region.arm);
                }
                (None, None) => break false,
            }
        };
        let mut tree = Tree { nodes: Vec::new(), regions: Vec::new() };
        let mut roots = Vec::new();
        for (i, node) in plan.nodes.iter().enumerate() {
            if node.node_type == NodeType::Svg as u8 {
                roots.push(i as u32);
            }
            if drawn(node.parent, node.arm) {
                tree.nodes.push(((node.arm.filter(|_| node.parent.is_none()), node.parent), node.order, i as u32));
            }
        }
        if roots.is_empty() {
            return (roots, tree);
        }
        for r in plan.regions.iter().filter(|r| drawn(r.parent, r.arm)) {
            tree.regions.push(((r.arm.filter(|_| r.parent.is_none()), r.parent), r.order, r));
        }
        tree.nodes.sort_unstable();
        tree.regions.sort_by_key(|r| (r.0, r.1));
        (roots, tree)
    }

    /// The nodes that stand directly in `site`.
    pub(super) fn nodes(&self, site: u32) -> impl ExactSizeIterator<Item = u32> + '_ {
        at(&self.nodes, inside(site)).iter().map(|n| n.2)
    }
}

const CONSTANT_CHILDREN: &str = "Choose SVG children with literal component arguments and constants.";
const ONE_IF: &str = "An `svg` can have one `if` that follows state, directly inside it and beside plain shapes only. Elsewhere keep the shape and hide it with a value: fill=(on ? colour : \"none\"), or r=(on ? 10 : 0).";

/// The author's name for the first value that the condition reads.
fn read_name(plan: &Plan, code: exact_plan::Code) -> Option<&str> {
    use exact_plan::{bytecode::instructions_of, Operand};
    let name = instructions_of(plan.read_code_at(code).0).find_map(|instruction| {
        let exact_plan::bytecode::Instruction { op, args, .. } = instruction.unwrap();
        op.operands().iter().zip(args).find_map(|(field, arg)| match field {
            Operand::Idx("slots") => Some(plan.slot(exact_plan::SlotsId(arg as u32)).name),
            Operand::Idx("derives") => Some(plan.derive(exact_plan::DerivesId(arg as u32)).name),
            Operand::Idx("resources") => Some(plan.resource(exact_plan::ResourcesId(arg as u32)).name),
            _ => None,
        })
    })?;
    // Expansion adds a suffix to the name of a component's own value.
    plan.str(name).split(['#', '@']).next().filter(|name| !name.is_empty())
}

impl<const META: bool> Lowering<'_, META> {
    // Inside a group or an item, each arm supplies templates just like a loop body.
    // Only the mounted arm contributes scene nodes to the host's ordered copies.
    fn draws_region(&self, site: u32, region: &RegionsRow) -> bool {
        region.kind == RegionKind::Each
            || (region.kind == RegionKind::When
                && matches!(self.catalogue, Catalogue::Uikit | Catalogue::Appkit)
                && (self.scratch.in_loop || self.plan.node(NodesId(site)).node_type == NodeType::SvgGroup as u8)
                && !matches!(value(self.plan, region.key), Value::Str(_)))
    }

    /// Refuses the regions of a place, which is in `site`. Only a definition refuses loops.
    pub(super) fn refuse_regions(&mut self, site: u32, place: Place, loops: bool) {
        let (plan, tree) = (self.plan, self.tree);
        let regions = at(&tree.regions, place);
        for &(_, _, r) in regions {
            let each = r.kind == RegionKind::Each;
            if loops && self.draws_region(site, r) {
                continue;
            }
            if let (false, Value::Str(diagnostic)) = (each, value(plan, r.key)) {
                self.refuse(site, diagnostic, CONSTANT_CHILDREN);
                continue;
            }
            let what = match read_name(plan, r.subject) {
                _ if each => "a `for` loop inside an SVG".to_owned(),
                Some(name) => format!("an `if` on `{name}` inside an SVG"),
                None => "an `if` inside an SVG, on a value that the build does not know".to_owned(),
            };
            let ty = plan.node(NodesId(site)).node_type;
            let body = (Some(ArmsId(r.arms.start)), None);
            let drawn = ty == NodeType::Svg as u8 || ty == NodeType::SvgGroup as u8;
            let fix = if drawn { ONE_IF } else { CONSTANT_CHILDREN };
            // The first shape inside shows which `if` or `for` it is.
            let first = at(&tree.nodes, body).first().map_or(site, |n| n.2);
            self.refuse(first, what, fix);
        }
    }

    /// Draws what stands in a place of `site` into the group `parent` of the record.
    pub(super) fn draw(&mut self, site: u32, place: Place, parent: Option<u16>, inherited: &Inherited) {
        let tree = self.tree;
        let mut loops = at(&tree.regions, place).iter().peekable();
        for &(_, order, node) in at(&tree.nodes, place) {
            while let Some(r) = loops.next_if(|r| r.1 < order) {
                self.repeat(site, r.2, parent, inherited);
            }
            self.node(node, parent, inherited, None);
        }
        for r in loops {
            self.repeat(site, r.2, parent, inherited);
        }
    }

    /// A group holds the items of a loop, so they keep their place among its siblings. The scene
    /// orders a loop inside an item with that item's other parts.
    fn repeat(&mut self, site: u32, region: &RegionsRow, parent: Option<u16>, inherited: &Inherited) {
        if !self.draws_region(site, region) {
            return;
        }
        let outermost = !self.scratch.in_loop;
        let mut group = parent;
        if outermost {
            group = self.next_node(site, 0);
            if group.is_none() {
                return;
            }
            self.scratch.record.nodes.push(Node { parent, transform: None, opacity: 1.0, shape: None });
            if META {
                self.scratch.node_ids.push(None);
            }
            self.scratch.in_loop = true;
        }
        for arm in region.arms.iter() {
            let place = (Some(arm), None);
            self.refuse_regions(site, place, true);
            self.draw(site, place, group, inherited);
        }
        self.scratch.in_loop = !outermost;
    }

    /// The nodes from `node` on draw `site`.
    pub(super) fn part(&mut self, site: u32, node: u16) {
        if self.scratch.in_loop {
            let nodes = (self.scratch.record.nodes.len() - usize::from(node)) as u8;
            self.scratch.parts.push(Part { site, node, nodes });
        }
    }
}

//! A list whose rows are plain leaves can keep its nodes while its keys stand
//! (LLP 1190 C9.2). Only the fields bound to code are evaluated again.
use super::super::store::LITERAL_BODY;
use super::*;
use crate::Region;
use exact_core::scene_delta::Field;
use exact_core_eval::{equivalent, op::record_field, Pixels, PIXELS_BYTES};
use exact_plan::BindingsId;
use exact_schema::StyleId;

/// A field of a row that code computes.
struct Bound {
    /// Its place among the row's stored fields.
    at: usize,
    field: Field,
    binding: BindingsId,
    body: super::super::ExecBody,
    /// The field before it reads the same expression, which is evaluated once.
    again: bool,
    /// The expression writes two pixel lengths of a `translate`, which can stay numbers.
    pixels: Option<Pixels>,
}

/// `None` when a row binds anything but styles.
fn bound(forest: &Forest, p: &Plan, region: u32) -> Result<Option<Vec<Bound>>, Trap> {
    let arm = p.regions[region as usize].arms.start;
    let Some(id) = single_node(forest, Group::Arm(arm)) else {
        return Ok(None);
    };
    let entry = forest.ensure_node(p, id)?;
    let (nodes, bodies) = (forest.nodes.borrow(), forest.bodies.borrow());
    let (mut at, mut last, mut fields) = (0, None, Vec::new());
    for row in nodes.fields(entry) {
        if row.field.unsets_on_refusal() {
            if row.body == LITERAL_BODY {
                continue;
            }
            return Ok(None);
        }
        let expr = p.binding(row.binding).expr;
        let again = last.replace(expr) == Some(expr);
        if row.body != LITERAL_BODY {
            if !row.field.styles() && !matches!(row.field, Field::HostStyle(_)) {
                return Ok(None);
            }
            let Some(body) = bodies.entry(row.body) else {
                return Ok(None);
            };
            fields.push(Bound {
                at,
                field: row.field,
                binding: row.binding,
                body: body.clone(),
                again,
                pixels: None,
            });
        }
        at += 1;
    }
    for shared in fields.chunk_by_mut(|_, next| next.again) {
        let moves = shared.iter().all(|f| translate(f.field).is_some());
        if let (true, super::super::ExecBody::Steps(steps)) = (moves, &shared[0].body) {
            let code = p.code_at(p.binding(shared[0].binding).expr);
            shared[0].pixels = Pixels::new(p, &code, steps);
        }
    }
    Ok((!fields.is_empty()).then_some(fields))
}

/// Whether the field holds the pixels of a `translate`, or another part of one.
fn translate(field: Field) -> Option<bool> {
    let is = |style: StyleId| field == Field::HostStyle(style as u16);
    let part = is(StyleId::TranslatePercent) || is(StyleId::TranslateZ);
    (part || is(StyleId::Translate)).then_some(!part)
}

impl<G: Gate> Walk<'_, G> {
    /// Start the part at `position`, which a list can fill.
    pub(super) fn enter(&mut self, scope: &mut dyn Scope, position: usize) {
        if REFRESHES {
            let prior = scope.siblings().and_then(|(p, _)| p.leaves(position));
            self.list = Some(List { prior, next: None });
        }
    }

    /// Whether a refresh can update the rows of one of the root's lists in place. The hook
    /// that keeps rows would render each again.
    pub(super) fn refreshes(&self, region: u32, run: &Run<'_, '_>) -> bool {
        self.leaves(region, run) && matches!(bound(self.forest, self.p, region), Ok(Some(_)))
    }

    /// Whether a list of plain leaves fills the part being rendered.
    pub(super) fn leaves(&self, region: u32, run: &Run<'_, '_>) -> bool {
        REFRESHES
            && self.list.is_some()
            && (run.hook.is_none() || self.least.is_some())
            && self.gate.reuse_fields()
            && self.forest.plain_leaves(&self.p.regions[region as usize])
    }

    /// Evaluate the rows' bound fields if `items` keep the keys of the last render. A
    /// `false` leaves the ordinary render to report a refusal or an exceeded budget. A
    /// `translate` of two pixel lengths stays a record of them, and charges the most bytes
    /// its text could take.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn refresh(
        &mut self,
        region: u32,
        exec: &Region,
        path: &str,
        list: &Value,
        scope: &mut dyn Scope,
        context: &Context<Value>,
        run: &mut Run<'_, '_>,
    ) -> Result<bool, Trap> {
        let Some(state) = &mut self.list else {
            return Ok(false);
        };
        let Some(prior) = state.prior.take().filter(|l| &*l.path == path) else {
            return Ok(false);
        };
        let (Value::List(old), Value::List(items)) = (&prior.items, list) else {
            return Ok(false);
        };
        let Some(field) = exec.key.as_ref().and_then(|k| k.direct_item0()) else {
            return Ok(false);
        };
        let key_stands = |old: &Value, new: &Value| match field {
            Some(at) => match (record_field(old, at, 3), record_field(new, at, 3)) {
                (Ok(old), Ok(new)) => equivalent(&old, &new),
                _ => false,
            },
            None => equivalent(old, new),
        };
        if old.len() != items.len() || !old.iter().zip(items.iter()).all(|(a, b)| key_stands(a, b))
        {
            return Ok(false);
        }
        let Some(fields) = bound(self.forest, self.p, region)? else {
            return Ok(false);
        };
        let remaining = exact_plan::strings::MAX_STRING - run.budget.0;
        let mut bytes = prior.fixed;
        let mut values: Vec<Value> = Vec::with_capacity(items.len() * fields.len());
        let mut frame = Item::row(scope, Some(region), &Value::Unit, 0);
        frame.context = context.clone();
        for (index, item) in items.iter().enumerate() {
            (frame.index, frame.value) = (Some(index), Some(item));
            let mut moved = None;
            for f in &fields {
                if !f.again {
                    let pixels = f.pixels.as_ref();
                    moved = pixels
                        .and_then(|t| t.run(&mut run.scratch, self.p, &mut frame))
                        .map(|offset| Value::Record(offset.map(Value::Number).into()));
                    bytes += moved.as_ref().map_or(0, |_| PIXELS_BYTES);
                }
                if let Some(offset) = &moved {
                    let own = translate(f.field) == Some(true);
                    values.push(if own {
                        offset.clone()
                    } else {
                        Value::Number(0.)
                    });
                    continue;
                }
                if f.again {
                    values.extend(values.last().cloned());
                    continue;
                }
                let result = f.body.run_with(&mut run.scratch, self.p, &mut frame);
                let value = result.map_err(|e| e.at(ReadSite::Binding(f.binding)))?;
                let value = exact_core_eval::one_nan(value);
                bytes = bytes.saturating_add(value.text_len());
                values.push(value);
            }
            if bytes > remaining {
                return Ok(false);
            }
        }
        run.budget.0 += bytes;
        let leaves = Leaves {
            path: path.into(),
            items: list.clone(),
            fixed: prior.fixed,
        };
        let fields = fields.iter().map(|f| (f.at, f.field)).collect();
        state.next = Some((leaves, Some(Refreshed::new(fields, values))));
        Ok(true)
    }

    /// Keep a list that was rendered whole, so that the next turn can refresh it.
    pub(super) fn hold(
        &mut self,
        region: u32,
        path: &str,
        list: Value,
        spent: usize,
        rows: &[Node<Value>],
    ) {
        let Value::List(items) = &list else { return };
        let Ok(Some(fields)) = bound(self.forest, self.p, region) else {
            return;
        };
        let (Some(state), true) = (&mut self.list, items.len() == rows.len()) else {
            return;
        };
        let charged = |row: &Node<Value>| -> usize {
            let own = fields.iter().filter(|f| !f.again);
            own.filter_map(|f| Some(row.fields.get(f.at)?.1.as_ref()?.text_len()))
                .sum()
        };
        let leaves = Leaves {
            path: path.into(),
            fixed: spent - rows.iter().map(charged).sum::<usize>(),
            items: list,
        };
        state.next = Some((leaves, None));
    }
}

//! `scroll.visibleKeys` of `exactGeometry("words", threshold=0.5)` (LLP 1172.002).
use super::*;
use core::cell::Cell;
use exact_plan::Opcode;

pub(super) const FIELD: &str = "visibleKeys";

/// A resource that reads the rows that show in one list.
pub(super) struct Watch {
    pub(super) threshold: f64,
    /// The offsets of the list between which the last answer stands.
    pub(super) quiet: Cell<Option<(f64, f64)>>,
}

impl Watch {
    pub(super) fn new(plan: &Plan, row: &ResourcesRow) -> Option<Self> {
        Some(Self {
            threshold: threshold(plan, row)?,
            quiet: Cell::new(None),
        })
    }
}

pub(crate) fn reads(plan: &Plan, row: &ResourcesRow) -> bool {
    wants(plan, row, "scroll", FIELD)
}

/// The share of a row that has to show, zero for any part of it. There is none for a resource that
/// does not read the rows.
pub(super) fn threshold(plan: &Plan, row: &ResourcesRow) -> Option<f64> {
    if !reads(plan, row) {
        return None;
    }
    match row.args.len {
        1 => Some(0.),
        2 => {
            let code = plan.code_at(plan.arg(row.args.iter().nth(1)?).expr);
            let (&op, rest) = code.split_first()?;
            let (&end, number) = rest.split_last()?;
            let share = f64::from_le_bytes(number.try_into().ok()?);
            (op == Opcode::Number as u8
                && end == Opcode::Return as u8
                && (0. ..=1.).contains(&share))
            .then_some(share)
        }
        _ => None,
    }
}

/// The list whose visible rows `row` reads, its threshold and the declared type of a key.
pub fn visible_rows<'a>(
    plan: &'a Plan,
    row: &ResourcesRow,
) -> Option<(&'a str, f64, &'static str)> {
    let kind = named_fields(plan, row.ty)
        .find(|&(family, _)| family == "scroll")
        .and_then(|(_, ty)| {
            let port = plan.type_(ty).elem?;
            if plan.type_(port).fields.len != 1 {
                return None;
            }
            let at = plan.field_index(port, FIELD)?;
            let keys = plan.field(plan.type_(port).fields.iter().nth(at)?).ty;
            key_kind(plan, keys)
        })?;
    let kind = match kind {
        TypeKind::String => "string",
        _ => "number",
    };
    Some((target(plan, row)?, threshold(plan, row)?, kind))
}

fn key_kind(plan: &Plan, keys: TypesId) -> Option<TypeKind> {
    let list = plan.type_(keys);
    let key = list.elem.filter(|_| list.kind == TypeKind::List)?;
    Some(plan.type_(key).kind).filter(|kind| matches!(kind, TypeKind::String | TypeKind::Number))
}

/// The compiler refuses a list whose keys do not have the declared type. It cannot see that for a
/// list with a computed id, so a development host says it once the list has that id.
pub fn visible_keys_mismatch(list: &str, kind: &str) -> String {
    format!("`visibleKeys` is declared `{kind}[]`, and the rows of the list {list:?} have keys of another type, which it leaves out. Declare it with the type of the `for` key, and key every list that takes this id by that type")
}

pub(super) fn keys(plan: &Plan, ty: TypesId, keys: Option<&[Value]>) -> Option<Value> {
    let kind = key_kind(plan, ty)?;
    let of_kind = |key: &&Value| match kind {
        TypeKind::String => key.as_str().is_some(),
        _ => key.as_number().is_some(),
    };
    let keys = keys.unwrap_or_default().iter().filter(of_kind);
    Some(Value::list(keys.cloned().collect()))
}

fn watches(samples: Option<&Samples>) -> impl Iterator<Item = (SlotId, &Watch)> {
    samples
        .into_iter()
        .flat_map(|samples| &samples.entries)
        .filter_map(|(_, entry)| Some((entry.target?, entry.rows.as_ref()?)))
}

fn holds(core: &exact_core::CoreSession, ancestor: SlotId, list: SlotId) -> bool {
    let up = |&id: &SlotId| core.geometry_box(id)?.1;
    core::iter::successors(up(&list), up).any(|id| id == ancestor)
}

impl crate::paint::Reader<'_> {
    /// A predicted offset would count rows the user has yet to see.
    pub fn needs_actual_offset(&self, id: SlotId) -> bool {
        watches(self.geometry).any(|(list, _)| list == id || holds(self.core, id, list))
    }
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    fn watches(&self) -> impl Iterator<Item = (SlotId, &Watch)> {
        watches(self.geometry_samples().filter(|_| DATA))
    }

    /// Whether the plan reads the rows that show in a list.
    pub fn reads_visible_rows(&self) -> bool {
        SELECT & crate::WINDOWS != 0 && self.watches().next().is_some()
    }

    /// What a development log says of the lists whose keys do not have the declared type.
    pub fn visible_keys_mismatches(&self) -> impl Iterator<Item = String> + '_ {
        let entries = self.geometry_samples().filter(|_| DATA);
        let entries = entries.into_iter().flat_map(|samples| &samples.entries);
        entries.filter_map(|(index, entry)| {
            // An unchanged answer leaves the old reading in place, so this asks the mounted rows.
            let list = self.list(entry.rows.as_ref().and(entry.target)?)?;
            let (id, _, kind) = visible_rows(&self.plan, &self.plan.resources[*index])?;
            let fits = list.mounted_keys().all(|key| match kind {
                "string" => key.as_str().is_some(),
                _ => key.as_number().is_some(),
            });
            (!fits).then(|| visible_keys_mismatch(id, kind))
        })
    }

    /// Whether the scroll of `id` moves a list inside it whose visible rows are read.
    pub fn moves_visible_rows(&self, id: SlotId) -> bool {
        SELECT & crate::WINDOWS != 0 && self.watches().any(|(list, _)| holds(&self.core, id, list))
    }

    /// The list moved. Every report counts until the rows that show are read again, which can wait
    /// for the host to draw a scene.
    pub fn forget_quiet_rows(&self, id: SlotId) {
        for (_, watch) in self.watches().filter(|(list, _)| *list == id) {
            watch.quiet.set(None);
        }
    }

    /// Narrow a list's quiet interval to the offsets that keep every answer about its rows.
    pub(in crate::state) fn visible_quiet(
        &self,
        id: SlotId,
        interval: (f64, f64),
    ) -> Option<(f64, f64)> {
        self.watches()
            .filter(|(list, _)| *list == id)
            .try_fold(interval, |(lo, hi), (_, watch)| {
                let (from, to) = watch.quiet.get()?;
                Some((lo.max(from), hi.min(to))).filter(|(lo, hi)| lo < hi)
            })
    }
}

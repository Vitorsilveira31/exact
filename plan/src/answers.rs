//! Resources of one component that ask the same function (LLP 1161.001).

use crate::{
    sources::host_owned_source, unsettled::is_own_literal, Plan, ResourcesId, ResourcesRow,
};

impl Plan {
    /// Whether one resource can start from the answer of another.
    pub fn shares_answers(&self) -> bool {
        (0..self.resources.len()).any(|index| self.answer_peers(index).next().is_some())
    }

    /// The other resources in the component of resource `index` that call its function, can have
    /// equal arguments and answer the same type.
    pub fn answer_peers(&self, index: usize) -> impl Iterator<Item = usize> + '_ {
        let row = &self.resources[index];
        let shares = self.answers_calls(index);
        self.resources
            .iter()
            .enumerate()
            .filter(move |&(i, other)| {
                shares
                    && i != index
                    && other.source == row.source
                    && self.instance(other) == self.instance(row)
                    && self.answer_type(other) == self.answer_type(row)
                    && self.answers_calls(i)
                    && self.arguments_meet(row, other)
            })
            .map(|(i, _)| i)
    }

    /// Whether the resource asks a function once for each list of arguments. Samples, streams
    /// and page chains do not.
    fn answers_calls(&self, index: usize) -> bool {
        let row = &self.resources[index];
        let source = self.str(row.source);
        row.args.len > 0
            && !host_owned_source(source)
            && !self.module_named(source).is_some_and(|m| m.live)
            && self.pagination(ResourcesId(index as u32)).is_none()
    }

    /// Two arguments written as different literals never have one value.
    fn arguments_meet(&self, a: &ResourcesRow, b: &ResourcesRow) -> bool {
        a.args.len == b.args.len
            && a.args.iter().zip(b.args.iter()).all(|(a, b)| {
                let [a, b] = [a, b].map(|arg| self.code_at(self.arg(arg).expr));
                a[..] == b[..] || !is_own_literal(&a) || !is_own_literal(&b)
            })
    }

    fn answer_type(&self, row: &ResourcesRow) -> Option<crate::TypesId> {
        if row.each.is_empty() {
            Some(row.ty)
        } else {
            self.type_(row.ty).elem
        }
    }

    /// A child component's resource is named `resource#instance`, and a root's has no instance.
    fn instance(&self, row: &ResourcesRow) -> Option<&str> {
        Some(self.str(row.name).split_once('#')?.1)
    }
}

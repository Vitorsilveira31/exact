//! Omit compatible direct reads before control admission and plan bindings.
use super::*;

// Candidate binding visits each resolved declaration once. A literal read
// makes at most D dial-name comparisons for D inherited dials.
// without_inherited makes at most 2 × A × D dial-name comparisons across A
// input attributes. With zero dials it skips its own attribute walk. Class
// filtering, binding and omission capture still visit their attributes.
pub(super) fn dials(entries: &[ThemeEntry]) -> Vec<(String, forma::Kind)> {
    entries
        .iter()
        .filter(|entry| {
            #[cfg(test)]
            tests::record(|work| work.binding_visits += 1);
            entry.inherited
        })
        .map(|entry| (entry.name.clone(), entry.kind))
        .collect()
}

fn dial_kind(name: &str, dials: &[(String, forma::Kind)]) -> Option<forma::Kind> {
    for (candidate, kind) in dials {
        #[cfg(test)]
        tests::record(|work| work.comparisons += 1);
        if candidate == name {
            return Some(*kind);
        }
    }
    None
}

pub(super) fn unsaid(
    dials: &[(String, forma::Kind)],
    attr: &Attr,
    #[cfg(test)] entries: &[ThemeEntry],
) -> bool {
    #[cfg(test)]
    if tests::seeded(tests::Seed::Unsaid) {
        return tests::legacy(entries, attr);
    }
    let Expr::Str(name, _) = &attr.value else {
        return false;
    };
    let kind = dial_kind(name, dials);
    #[cfg(test)]
    tests::record(|work| {
        if kind.is_some() {
            work.hits += 1;
        } else {
            work.misses += 1;
        }
    });
    kind.is_some_and(|kind| unsaid_kind(kind, attr))
}

pub(crate) fn unsaid_kind(kind: forma::Kind, attr: &Attr) -> bool {
    let Some(kind) = kernel_kind(kind) else {
        return false;
    };
    let rows = crate::tags::rows(attr);
    !rows.is_empty()
        && rows
            .iter()
            .all(|row| exact_kernel_style::style::theme::admits(kind, *row))
}

impl Lowerer<'_> {
    pub(crate) fn inherited_attr(&self, attr: &Attr) -> bool {
        #[cfg(test)]
        {
            if tests::seeded(tests::Seed::InheritedAttr) {
                return tests::legacy(&self.theme, attr);
            }
            if tests::seeded(tests::Seed::Rebuild) {
                return unsaid(&dials(&self.theme), attr, &self.theme);
            }
        }
        unsaid(
            &self.inherited_dials,
            attr,
            #[cfg(test)]
            &self.theme,
        )
    }
    pub(crate) fn without_inherited(&self, attrs: &[Attr]) -> Option<Vec<Attr>> {
        #[cfg(test)]
        if tests::seeded(tests::Seed::WithoutInherited) {
            let inherited = |a: &Attr| tests::legacy(&self.theme, a);
            return attrs
                .iter()
                .any(inherited)
                .then(|| attrs.iter().filter(|a| !inherited(a)).cloned().collect());
        }
        (!self.inherited_dials.is_empty() && attrs.iter().any(|a| self.inherited_attr(a))).then(
            || {
                attrs
                    .iter()
                    .filter(|a| !self.inherited_attr(a))
                    .cloned()
                    .collect()
            },
        )
    }
    pub(crate) fn partition_inherited(
        &self,
        attrs: &[Attr],
        keep_omitted: bool,
    ) -> (Vec<Attr>, Vec<Attr>) {
        if self.inherited_dials.is_empty() {
            return (attrs.to_vec(), Vec::new());
        }
        let mut kept = Vec::with_capacity(attrs.len());
        let mut omitted = Vec::new();
        for a in attrs {
            if self.inherited_attr(a) {
                if keep_omitted {
                    omitted.push(a.clone());
                }
            } else {
                kept.push(a.clone());
            }
        }
        (kept, omitted)
    }
}

#[cfg(test)]
#[path = "inherit_tests.rs"]
mod tests;

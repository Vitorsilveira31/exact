//! A session retains its system choice so an empty preference can restore it.
//! The committed root slots are the only authority for the current table.
use super::*;
use exact_core_data::host_facts::HostFacts;
use exact_plan::strings::format_tag;

pub(super) struct Device {
    pub(super) system: StrId,
    regional: String,
    /// The table of the language that the person chose.
    #[cfg(exact_locale_choice)]
    pub(super) chosen: Option<StrId>,
}

/// The language an action chose. It takes effect with its turn. The tag is kept as written, so
/// that a table added in a later release applies.
#[cfg(exact_locale_choice)]
pub(super) struct Choice {
    pub(super) table: Option<StrId>,
    pub(super) tag: Value,
}

impl Device {
    pub(super) fn sample(
        plan: &Plan,
        facts: Option<&HostFacts>,
        old: Option<&Self>,
    ) -> Option<Box<Self>> {
        plan.locale?;
        let languages = facts.map_or(&[][..], |f| {
            if f.preferred_languages.is_empty() {
                core::slice::from_ref(&f.locale)
            } else {
                f.preferred_languages.as_slice()
            }
        });
        let system = plan.resolve_languages(languages)?;
        let regional = facts.map_or("", regional);
        if old.is_some_and(|d| d.system == system && d.regional == regional) {
            return None;
        }
        Some(Box::new(Self {
            system,
            regional: regional.to_owned(),
            #[cfg(exact_locale_choice)]
            chosen: old.and_then(|d| d.chosen),
        }))
    }

    pub(super) fn table(&self) -> StrId {
        #[cfg(exact_locale_choice)]
        if let Some(table) = self.chosen {
            return table;
        }
        self.system
    }

    /// Take the language that a person chose in an earlier session. An update can drop the picker,
    /// and then the choice too.
    #[cfg(all(exact_locale_choice, not(exact_core_no_std)))]
    pub(super) fn restore(&mut self, plan: &Plan, store: Option<&dyn hooks::RootSettings>) {
        let Some((store, slot)) = store.zip(plan.locale) else {
            return;
        };
        let kept = store.load(plan, slot);
        self.chosen = kept
            .as_ref()
            .and_then(Value::as_str)
            .filter(|tag| !tag.is_empty() && exact_plan::strings::valid_preference(tag))
            .filter(|_| plan.chooses_locale())
            .and_then(|tag| plan.resolve_languages(&[tag]));
    }

    pub(super) fn format(&self, plan: &Plan, table: &str) -> Option<(SlotsId, Value)> {
        Some((plan.format?, Value::str(&format_tag(table, &self.regional))))
    }

    #[cfg(exact_locale_choice)]
    pub(super) fn command(
        &self,
        plan: &Plan,
        args: &[Value],
        pc: usize,
        writes: &mut Vec<(SlotsId, Value)>,
    ) -> Result<Choice, Trap> {
        let [arg] = args else {
            return Err(Trap::Malformed { pc });
        };
        let preference = arg
            .as_str()
            .filter(|tag| exact_plan::strings::valid_preference(tag))
            .ok_or(Trap::TypeMismatch {
                pc,
                op: Opcode::Command,
            })?;
        let table = if preference.is_empty() {
            None
        } else {
            let table = plan.resolve_languages(&[preference]);
            Some(table.ok_or(Trap::Malformed { pc })?)
        };
        let shown = plan.str(table.unwrap_or(self.system));
        writes.push((
            plan.locale.ok_or(Trap::Malformed { pc })?,
            Value::str(shown),
        ));
        writes.extend(self.format(plan, shown));
        let tag = arg.clone();
        Ok(Choice { table, tag })
    }
}

fn regional(facts: &HostFacts) -> &str {
    if facts.format_locale.is_empty() {
        &facts.locale
    } else {
        &facts.format_locale
    }
}

/// Refresh only the exactTime readers of the resolved table. The caller restores
/// the previous projection if any later part of this turn refuses.
pub(super) fn project(
    plan: &Plan,
    state: &mut State,
    writes: &[(SlotsId, Value)],
    demands: &mut BTreeMap<usize, Demand>,
) -> Option<String> {
    let id = plan.locale?;
    let tag = writes
        .iter()
        .rev()
        .find(|(slot, _)| *slot == id)?
        .1
        .as_str()?;
    let data = state.data.as_mut()?;
    if data.host_facts()?.resolved_locale == tag {
        return None;
    }
    for &i in data.host_fact_rows() {
        let row = &plan.resources[i];
        if plan.str(row.source) == "exactTime"
            && plan.field_index(row.ty, "resolvedLocale").is_some()
        {
            demands.insert(i, Demand::Refresh);
        }
    }
    data.replace_resolved_locale(tag.to_owned())
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// The resolved table and its baked script direction.
    pub fn locale(&self) -> Option<(&str, crate::Direction)> {
        let name = self.slot(self.plan.locale?)?.as_str()?;
        let row = self
            .plan
            .locales
            .iter()
            .find(|row| self.plan.str(row.name) == name)?;
        Some((
            name,
            if row.rtl {
                crate::Direction::Rtl
            } else {
                crate::Direction::Ltr
            },
        ))
    }
}

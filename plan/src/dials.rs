//! The dials of the design that change while the app runs (LLP 1172.020 E3).

use crate::Plan;

impl Plan {
    /// Whether the design has a dial that changes while the app runs.
    pub fn has_dials(&self) -> bool {
        #[cfg(exact_dials)]
        return !self.dials.is_empty();
        #[cfg(not(exact_dials))]
        false
    }

    /// The default of dial `name`.
    pub fn dial_default(&self, name: &str) -> Option<f64> {
        #[cfg(exact_dials)]
        return self
            .dials
            .iter()
            .find(|d| self.str(d.name) == name)
            .map(|d| d.initial);
        #[cfg(not(exact_dials))]
        {
            let _ = name;
            None
        }
    }

    #[cfg(exact_dials)]
    pub(crate) fn validate_dials(&self) -> Result<(), crate::PlanError> {
        for (row, dial) in self.dials.iter().enumerate() {
            let bad = |field| crate::PlanError::BadReference {
                table: "dials",
                row: row as u32,
                field,
            };
            let derive = &self.derives[dial.value.0 as usize];
            if derive.owner.is_some() || self.type_(derive.ty).kind != crate::TypeKind::Number {
                return Err(bad("value"));
            }
            let earlier = &self.dials[..row];
            if self.str(dial.name).is_empty() || earlier.iter().any(|d| d.name == dial.name) {
                return Err(bad("name"));
            }
            if !dial.initial.is_finite() {
                return Err(bad("initial"));
            }
        }
        Ok(())
    }
}

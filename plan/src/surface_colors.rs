//! The arguments of a surface that `color(…)` gives (LLP 1009 D3).

use crate::{Plan, SurfaceArgsId};

impl Plan {
    /// Whether a canvas passes a colour to its surface.
    pub fn has_surface_colors(&self) -> bool {
        #[cfg(exact_surface_colors)]
        return !self.surface_colors.is_empty();
        #[cfg(not(exact_surface_colors))]
        false
    }

    /// Whether `arg` is a colour, whose expression is its constant text.
    pub fn is_surface_color(&self, arg: SurfaceArgsId) -> bool {
        #[cfg(exact_surface_colors)]
        return self.surface_colors.iter().any(|row| row.arg == arg);
        #[cfg(not(exact_surface_colors))]
        {
            let _ = arg;
            false
        }
    }

    #[cfg(exact_surface_colors)]
    pub(crate) fn validate_surface_colors(&self) -> Result<(), crate::PlanError> {
        let args = self.surface_colors.iter().map(|row| row.arg.0);
        let repeated = args.clone().zip(args.skip(1)).position(|(a, b)| a >= b);
        repeated.map_or(Ok(()), |row| {
            Err(crate::PlanError::BadReference {
                table: "surface_colors",
                row: row as u32 + 1,
                field: "arg",
            })
        })
    }
}

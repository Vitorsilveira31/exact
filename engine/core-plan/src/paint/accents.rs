//! Colour roles that follow `accent-color`, for a host whose scene carries pairs (LLP 1172.023.000).
use super::PaintUnit;
use exact_plan::Plan;

/// What an `accent-color` around a colour role gives it on Apple's platforms.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AccentUse {
    /// `AccentColor`: the accent itself.
    Accent,
    /// AppKit resolves the system accent where no scope supplies a pair.
    SystemAccent,
    /// Another role that the platform draws in its tint, and the alpha of 255 it takes from it.
    Share(u8),
    /// The ink on the accent, black or white, whichever has the better contrast.
    Ink,
}

/// One plus a colour role's index gives its pair outside every `accent-color` and how it follows
/// one. `None` is a role that no `accent-color` changes.
pub type AccentPairs = fn(&Plan, u8) -> Option<([u32; 2], AccentUse)>;

impl PaintUnit {
    /// Links that keep the roles that follow `accent-color` for the engine to resolve.
    pub const fn with_accent_roles(self, pairs: AccentPairs) -> Self {
        #[cfg(exact_accent_roles)]
        return Self {
            accents: Some(pairs),
            ..self
        };
        #[cfg(not(exact_accent_roles))]
        {
            let _ = pairs;
            self
        }
    }

    pub const fn keeps_accent_roles(&self) -> bool {
        #[cfg(exact_accent_roles)]
        return self.accents.is_some();
        #[cfg(not(exact_accent_roles))]
        false
    }
}

#[cfg(exact_accent_roles)]
impl crate::Links {
    /// Present exactly when the links keep such roles.
    pub fn accent_pairs(&self) -> Option<AccentPairs> {
        self.styles?.paint?.accents
    }
}

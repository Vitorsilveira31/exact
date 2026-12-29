use crate::{Plan, PlanError, RoutePresentation};

impl crate::RouteSheetOptionsRow {
    /// Whether a scroll toward the top should expand the sheet first.
    pub fn scroll_expands(&self) -> Option<bool> {
        Self::preference(self.scroll_expands)
    }

    /// Whether an edge-attached sheet follows the controller’s preferred width.
    pub fn width_follows(&self) -> Option<bool> {
        Self::preference(self.width_follows)
    }

    fn preference(value: u8) -> Option<bool> {
        (value != 0).then_some(value == 2)
    }
}

impl Plan {
    /// A compiler-owned viewport record. Its sole field names a zero-based split row.
    pub const SPLIT_READ: &str = "@splitCollapsed";

    /// A compiler-owned Boolean slot, true while the person has the pane of a split hidden. The
    /// rest of its name is the zero-based split row.
    pub const PANE_HIDDEN: &str = "@paneHidden:";

    /// The row and the slot of every split, in an app that names a pane in one of the three calls.
    pub fn pane_slots(&self) -> impl Iterator<Item = (usize, crate::SlotsId)> + '_ {
        self.slots.iter().enumerate().filter_map(|(at, slot)| {
            let split = self.str(slot.name).strip_prefix(Self::PANE_HIDDEN)?;
            Some((split.parse().ok()?, crate::SlotsId(at as u32)))
        })
    }

    /// A compiler-owned slot that lists the visits not on screen.
    pub const COVERED_VISITS: &str = "@coveredVisits";

    /// The slot that lists the visits not on screen, in an app that calls `visitVisible()`.
    pub fn covered_slot(&self) -> Option<crate::SlotsId> {
        let named = |slot: &crate::SlotsRow| self.str(slot.name) == Self::COVERED_VISITS;
        let at = self.slots.iter().position(named)?;
        Some(crate::SlotsId(at as u32))
    }

    /// Whether what `visitVisible()` says depends on which panes of a split are open.
    pub fn visits_follow_split(&self) -> bool {
        self.covered_slot().is_some() && !self.route_splits.is_empty()
    }

    /// Guidance for `visitVisible()` on a host that does not lay out splits.
    pub const VISIT_SPLIT_REMEDY: &str = "This host shows one screen of a split at a time, so `visitVisible()` cannot follow the panes. Remove `split` from the route in this entry, or move the task or request to the root component and compare `top(nav).name` in its `when`.";

    /// Whether the app reads the collapse decision of any declared split.
    pub fn reads_split(&self) -> bool {
        self.resources
            .iter()
            .any(|r| self.str(self.type_(r.ty).name) == Self::SPLIT_READ)
    }

    /// A split query cannot grant a presenter access to other viewport fields.
    pub fn split_source(&self, source: crate::StrId) -> bool {
        if self.str(source) != "exactViewport" {
            return false;
        }
        let mut found = false;
        for r in self.resources.iter().filter(|r| r.source == source) {
            if self.str(self.type_(r.ty).name) != Self::SPLIT_READ {
                return false;
            }
            found = true;
        }
        found
    }

    /// Guidance for targets without a split reader.
    pub const SPLIT_REMEDY: &str = "This host cannot read splitCollapsed. Use empty= for the initial detail or a host bridge for the split state.";

    /// The authored order is stable even when the host sorts the stops by height.
    pub fn sheet_stops(&self, route: &crate::RoutesRow) -> impl Iterator<Item = &str> {
        self.str(route.detents)
            .split(|c: char| c == ',' || c.is_ascii_whitespace())
            .filter(|s| !s.is_empty())
    }

    /// Only an unambiguous request can select a stop.
    pub fn sheet_stop(&self, route: &crate::RoutesRow, word: &str) -> Option<usize> {
        let mut stops = self.sheet_stops(route);
        let declared = stops.position(|s| s == word)?;
        (!stops.any(|s| s == word)).then_some(declared)
    }

    /// The stops of `route` that `words` names, a bit for each in declaration order. Zero stands
    /// for every stop, also when the route has none of the words.
    pub fn sheet_stop_set(&self, route: &crate::RoutesRow, words: &str) -> u32 {
        let named = words
            .split_ascii_whitespace()
            .filter_map(|word| self.sheet_stop(route, word))
            .fold(0, |set, i| set | 1u32.checked_shl(i as u32).unwrap_or(0));
        let every = named.count_ones() as usize == self.sheet_stops(route).count();
        if every {
            0
        } else {
            named
        }
    }

    /// Presentations and their optional widths in route order.
    pub fn sheet_sizes(&self) -> impl Iterator<Item = (crate::RoutesId, bool, Option<f64>)> + '_ {
        let mut widths = self.route_form_widths.iter().peekable();
        self.route_sheet_sizes.iter().map(move |size| {
            let width = widths.next_if(|w| w.route == size.route).map(|w| w.width);
            (size.route, size.form, width)
        })
    }

    /// The preferred logical position of a route by zero-based index.
    pub fn sheet_placement(&self, route: usize) -> Option<&str> {
        let i = self
            .route_sheet_placements
            .binary_search_by_key(&route, |r| r.route.0 as usize)
            .ok()?;
        Some(self.str(self.route_sheet_placements[i].placement))
    }

    pub(super) fn validate_sheet_routes(&self) -> Result<(), PlanError> {
        for (i, request) in self.route_inspectors.iter().enumerate() {
            let slot = request.route.0;
            if !self
                .routes
                .get(slot as usize)
                .is_some_and(|r| r.parent.is_some() && r.presentation == RoutePresentation::Sheet)
                || (i > 0 && self.route_inspectors[i - 1].route.0 >= slot)
            {
                return Err(PlanError::BadReference {
                    table: "route_inspectors",
                    row: i as u32,
                    field: "route",
                });
            }
        }
        let mut inspectors = self.route_inspectors.iter().map(|i| i.route.0).peekable();
        for (i, size) in self.route_sheet_sizes.iter().enumerate() {
            let slot = size.route.0;
            while inspectors.next_if(|id| *id < slot).is_some() {}
            if !self.routes.get(slot as usize).is_some_and(|r| {
                matches!(
                    r.presentation,
                    RoutePresentation::Sheet | RoutePresentation::ModalOnCompact
                )
            }) || (i > 0 && self.route_sheet_sizes[i - 1].route.0 >= slot)
                || inspectors.peek() == Some(&slot)
            {
                return Err(PlanError::BadReference {
                    table: "route_sheet_sizes",
                    row: i as u32,
                    field: "route",
                });
            }
        }
        for (i, row) in self.route_sheet_placements.iter().enumerate() {
            if !matches!(
                self.str(row.placement),
                "automatic" | "leading" | "center" | "trailing"
            ) || !self.routes.get(row.route.0 as usize).is_some_and(|r| {
                matches!(
                    r.presentation,
                    RoutePresentation::Sheet | RoutePresentation::ModalOnCompact
                )
            }) || i > 0 && self.route_sheet_placements[i - 1].route >= row.route
                || self
                    .route_inspectors
                    .binary_search_by_key(&row.route, |r| r.route)
                    .is_ok()
            {
                return Err(PlanError::BadReference {
                    table: "route_sheet_placements",
                    row: i as u32,
                    field: "placement",
                });
            }
        }
        let mut forms = self.route_sheet_sizes.iter().filter(|s| s.form).peekable();
        for (i, row) in self.route_form_widths.iter().enumerate() {
            while forms.next_if(|s| s.route.0 < row.route.0).is_some() {}
            if row.width <= 0. || forms.next_if(|s| s.route == row.route).is_none() {
                return Err(PlanError::BadReference {
                    table: "route_form_widths",
                    row: i as u32,
                    field: "width",
                });
            }
        }
        for (i, options) in self.route_sheet_options.iter().enumerate() {
            let slot = options.route.0;
            let limit = self.str(options.undimmed);
            let valid = self.routes.get(slot as usize).is_some_and(|r| {
                matches!(
                    r.presentation,
                    RoutePresentation::Sheet | RoutePresentation::ModalOnCompact
                ) && options.scroll_expands <= 2
                    && options.width_follows <= 2
                    && if limit.is_empty() {
                        options.edge_attached
                            || options.scroll_expands != 0
                            || options.width_follows != 0
                    } else {
                        self.sheet_stop(r, limit).is_some()
                    }
            });
            if !valid
                || (i > 0 && self.route_sheet_options[i - 1].route.0 >= slot)
                || self
                    .route_inspectors
                    .binary_search_by_key(&slot, |i| i.route.0)
                    .is_ok()
            {
                return Err(PlanError::BadReference {
                    table: "route_sheet_options",
                    row: i as u32,
                    field: "route",
                });
            }
        }
        Ok(())
    }
}

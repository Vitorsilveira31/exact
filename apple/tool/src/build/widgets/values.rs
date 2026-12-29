//! The saving of the values that `refresh` names, linked into the app (LLP 1126.000 D8).
use super::{BuildAction, Own, Selected};
use crate::build::widgets::{choices, declared};
use crate::{Failure, Result};
use contract::snapshot::{row_lists, timelines};
use std::path::{Path, PathBuf};

impl Selected {
    /// An app that carries its own bundle id has a watch app, and saves the values of its widgets.
    pub(in crate::build) fn select_companions(
        &mut self,
        action: &BuildAction<'_>,
        manifest: &contract::Manifest,
    ) -> Result<()> {
        self.select_watch(action, manifest)?;
        let bundled = matches!(
            action,
            BuildAction::LinkPath { .. } | BuildAction::LinkSimulatorApp
        );
        return_if!(!bundled || manifest.json.pointer("/widgets/0").is_none() => Ok(()));
        self.own.get_or_insert(Own::Core);
        self.config.uikit.widget_values = true;
        Ok(())
    }

    /// App Intents and companion updates require the window session.
    pub(in crate::build) fn has_companions(&self) -> bool {
        self.tools.is_some()
            || self.watch_state.is_some()
            || self.config.uikit.widget_values
            || self.config.uikit.activities
    }

    /// Link what the app sends its watch app and its widgets.
    pub(in crate::build) fn link_companions(
        &mut self,
        app_dir: &Path,
        manifest: &contract::Manifest,
        plan: &exact_plan::Plan,
        registry: &mut String,
        sources: &mut Vec<PathBuf>,
    ) -> Result<()> {
        if !self.config.uikit.widget_values {
            if let Some(kind) = self.tools.as_ref().and_then(|tools| tools.entities.first()) {
                return Err(Failure::check(format!("App Intent entity `{kind}` needs a bundle that saves widget rows. Run `exact build ios --sdk simulator` or `exact build ios --sdk device --unsigned`.")));
            }
        }
        self.link_watch_state(registry, sources);
        let needs = (!self.config.uikit.widget_values
            || self.own.is_none()
            || crate::selection::app_drawers_requested(plan, app_dir, false))
        .then_some(contract::PLACED_ON_IOS);
        let placed = contract::placed_widgets(manifest, plan, needs)
            .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))?;
        return_if!(!self.config.uikit.widget_values => Ok(()));
        let entries = declared::entries(app_dir, manifest)?;
        let rows = timelines(&entries, plan)
            .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))?;
        let offered = row_lists(manifest, plan)
            .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))?;
        let widgets = manifest.widgets()?;
        // The files in the App Group, with the widgets that read them and the names of the values.
        *registry += "let widgetValues: [(file: String, kinds: [String], names: String)] = [\n";
        for row in rows {
            let names = [vec![row.value], row.resources].concat().join("\0");
            let kind = row.kind;
            *registry += &format!("  (\"{kind}.values\", [{kind:?}], {names:?}),\n");
        }
        for row in offered {
            let names = [vec![row.value], row.resources].concat().join("\0");
            let kinds = widgets.iter().filter(|widget| widget.offers(&row.kind));
            let kinds: Vec<_> = kinds.map(|widget| &widget.kind).collect();
            *registry += &format!("  (\"{}.rows\", {kinds:?}, {names:?}),\n", row.kind);
        }
        *registry += "]\n";
        sources.push(crate::root().join("apple/widgets/Values.swift"));
        let kinds = manifest.entity_kinds(&widgets)?;
        let read: Vec<_> = widgets
            .iter()
            .filter(|w| placed.contains(&w.kind))
            .collect();
        let mut needs_rows = false;
        for kind in &kinds {
            if read.iter().any(|widget| widget.offers(&kind.kind)) {
                needs_rows = true;
            } else if let Some(tools) = &mut self.tools {
                needs_rows |= tools.link_entity(kind);
            }
        }
        if needs_rows {
            sources.push(crate::root().join("apple/widget/WidgetRows.swift"));
        }
        if !placed.is_empty() {
            self.placed_widgets = Some(choices::placed(&read, &kinds));
            sources.push(crate::root().join("apple/widgets/Placed.swift"));
        }
        Ok(())
    }
}

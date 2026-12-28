//! Link the scene's visibility and focus where a plan reads them (LLP 1212.003 D3).

use super::core_product::Selected;
use std::fmt::Write;

impl Selected {
    pub(super) fn emit_page(
        &self,
        selected: bool,
        worker: bool,
        account: bool,
        header: &mut String,
        registry: &mut String,
    ) {
        return_if!(!selected && !self.config.uikit.page && !self.is_dynamic_core());
        if account {
            registry.push_str(include_str!("../../../page/AccountPage.swift"));
        }
        let owner = if account {
            "account_view"
        } else if worker {
            "worker"
        } else {
            "session"
        };
        let entry = format!("exact_{owner}_window_visibility");
        writeln!(header, "int32_t {entry}(void *, bool, bool);").unwrap();
        writeln!(registry, "let setSessionPage = {entry}").unwrap();
        registry.push_str(include_str!("../../../page/PageVisibility.swift"));
    }
}

#[cfg(test)]
mod tests {
    use super::super::core_product::{registered_product, Own};
    use super::super::session_archive::SessionArchive;

    /// P9: only a plan that reads the scene links its observer.
    #[test]
    fn a_page_reader_or_a_live_source_links_the_scene() {
        let page = |field: &str, ty: &str| {
            format!("type Page = {{ {field}: {ty} }}\ncomponent App:\n  resource page = exactPage() as shape Page\n  view:\n    text `${{page.{field}}}`\n")
        };
        let live = "source title() -> string:\n  url \"https://rooms.example/title\"\n  live\ncomponent App:\n  resource room = title()\n  view:\n    text room\n";
        for (source, selected) in [
            (page("visibilityState", "string"), true),
            (page("hasFocus", "bool"), true),
            (live.into(), true),
            (page("platform", "string"), false),
            (
                "component App:\n  view:\n    text \"Hello\"\n".into(),
                false,
            ),
        ] {
            let plan = contract::compile(&source).unwrap();
            let archive = SessionArchive::for_plan(&plan, false, None);
            assert_eq!(archive.is_some_and(|a| a.page), selected, "{source}");
            assert!(!archive.is_some_and(|a| a.wall_clock), "{source}");
            let own = registered_product(&plan, Own::Core, false, false);
            for (worker, account, entry) in [
                (false, true, "exact_account_view_window_visibility"),
                (false, false, "exact_session_window_visibility"),
                (true, false, "exact_worker_window_visibility"),
            ] {
                let (mut header, mut registry) = (String::new(), String::new());
                own.emit_page(false, worker, account, &mut header, &mut registry);
                assert_eq!(header.contains(entry), selected, "{source}");
                assert_eq!(registry.contains("func followPage("), selected);
                assert_eq!(
                    registry.contains("exact_account_scene_state"),
                    selected && account
                );
                assert_eq!(header.is_empty() && registry.is_empty(), !selected);
            }
        }
    }
}

//! The windows that a turn projects, resets and opens, and the messages it sends to them.
use super::*;

/// Clock batches project each turn immediately but issue window intents together.
#[derive(Default)]
pub(crate) struct WindowCommit {
    routed: bool,
    reset: bool,
    asked: Vec<Asked>,
}

/// What an action asked of its windows, in the order of its calls.
pub(super) enum Asked {
    Open(
        String,
        Option<String>,
        bool,
        exact_engine_api::WindowPlacement,
    ),
    /// Closes the window that the action ran in.
    Close,
}

impl WindowCommit {
    pub(crate) fn append(&mut self, next: Self) {
        self.routed |= next.routed;
        self.reset |= next.reset;
        self.asked.extend(next.asked);
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(crate) fn project_changes(&mut self, slots: &[SlotsId], offset_only: bool) -> WindowCommit {
        self.project_window(self.router_changed(slots), offset_only)
    }

    pub(crate) fn router_changed(&self, slots: &[SlotsId]) -> bool {
        ROUTES
            && (self.plan.router.is_some_and(|id| slots.contains(&id))
                || exact_route::PANES && self.plan.pane_slots().any(|(_, id)| slots.contains(&id)))
    }

    /// Publish a turn's scene, and its columns and entries where a mounted page asks for others.
    pub(crate) fn publish_turn(&mut self, routed: bool) {
        let routed = routed || self.requests_changed();
        if routed {
            self.reproject(self.window.split_geometry());
        }
        self.view.status.changed(routed);
    }

    pub(crate) fn project_window(&mut self, routed: bool, offset_only: bool) -> WindowCommit {
        let routed = routed || self.requests_changed();
        if routed {
            self.reproject(self.window.split_geometry());
        }
        let session = self.session.as_mut().expect("committed session");
        #[cfg(feature = "display-list-seek")]
        let display = self.window.display_list_seek;
        #[cfg(not(feature = "display-list-seek"))]
        let display = false;
        if const { SELECT & WINDOWS != 0 && !Self::HOST_REVEALS }
            && !display
            && !session.hostless_lists()
        {
            for (_, args) in
                session.drain_command_overloads(|name, n| name == "scrollIntoView" && n == 7)
            {
                if let [id, key, _, _, _, _, _] = args.as_slice() {
                    let Some(list_id) = id.as_str() else { continue };
                    self.view.forget_frames();
                    let _ = session.seek_window_by_id(list_id, key);
                }
            }
        }
        let closes = ROUTES && self.admitted.links().closes_by_intent();
        let commands = session.drain_command_overloads(|name, n| {
            name == "openWindow" || closes && name == "close" && n == 0
        });
        let mut asked = Vec::new();
        for (_, args) in commands {
            if args.is_empty() {
                asked.push(Asked::Close);
            } else if let Some(url) = args[0].as_str() {
                let reuse_override = args.get(1).and_then(Value::as_bool);
                let (target_id, reuse) =
                    Self::window_target(session, &self.window, url, reuse_override)
                        .unwrap_or((None, reuse_override.unwrap_or(false)));
                asked.push(Asked::Open(
                    url.to_owned(),
                    target_id,
                    reuse,
                    Default::default(),
                ));
            }
        }
        if offset_only {
            self.view.status.scrolled(session.core());
        } else {
            self.view.status.changed(routed);
        }
        WindowCommit {
            routed,
            reset: session.take_did_reset() && self.record_reset(),
            asked,
        }
    }

    /// Keep two-argument canvas posts before a display drains the commands of a companion action.
    pub fn collect_surface_messages(&mut self) {
        let Some(session) = self
            .session
            .as_mut()
            .filter(|session| !session.commands().is_empty())
        else {
            return;
        };
        for (_, args) in
            session.drain_command_overloads(|name, arity| name == "postMessage" && arity == 2)
        {
            if let (Some(text), Some(target)) = (args[0].as_str(), args[1].as_str()) {
                self.window.surface_messages.push(crate::SurfaceMessage {
                    target: target.to_owned(),
                    text: text.to_owned(),
                });
            }
        }
    }

    pub(crate) fn apply_changes(&mut self, windows: WindowCommit) {
        self.collect_surface_messages();
        if windows.routed {
            self.sync_window_target();
        }
        if windows.reset {
            self.broadcast_auth_fence_if_attached();
        }
        for asked in windows.asked {
            self.push_window_intent(asked);
        }
        #[cfg(all(exact_native, not(exact_core_no_std)))]
        self.collect_dialog_commands();
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// The standalone app binds the indices from the same immutable plan.
    pub fn local_tool(
        &mut self,
        action: u32,
        result: Option<u32>,
        fails: Option<u32>,
        arguments: impl FnOnce(&Self) -> Option<Vec<Value>>,
    ) -> Option<(f64, bool)> {
        self.drain();
        let args = arguments(self)?;
        let session = self.session.as_mut()?;
        let result = result.map(exact_plan::DerivesId);
        let fails = fails.map(exact_plan::DerivesId);
        if result.is_some_and(|id| !matches!(session.derive(id), Some(Value::Number(_))))
            || fails.is_some_and(|id| !matches!(session.derive(id), Some(Value::Bool(_))))
        {
            return None;
        }
        // A pending press still owns its view commands (LLP 1111 D4a).
        let prior = session.drain_commands();
        let called = session.action(exact_plan::ActionsId(action), &args);
        session.drain_matching_commands(|name| exact_plan::TOOL_SKIPS.contains(&name));
        session.restore_commands(prior);
        called.ok()?;
        let value = match result {
            None => 0.,
            Some(id) => session.derive(id)?.as_number()?,
        };
        let failed = match fails {
            None => false,
            Some(id) => match session.derive(id) {
                Some(Value::Bool(failed)) => *failed,
                _ => return None,
            },
        };
        let windows = self.project_window(false, false);
        self.apply_changes(windows);
        Some((value, failed))
    }
}

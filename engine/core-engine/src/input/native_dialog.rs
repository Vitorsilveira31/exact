use super::*;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    #[cfg(exact_native)]
    pub(super) fn dispatch_native_dialog(
        &mut self,
        target: Target,
        event: EventKind,
        request: u64,
        value: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(id) = self.live_native_slot(target, event == EventKind::Press) else {
            return Verdict::Dropped;
        };
        #[cfg(exact_reader_selection)]
        if let Some(raw) = value
            .strip_prefix("selection ")
            .filter(|_| event == EventKind::Press)
        {
            let Some(sample) =
                exact_scene::selection_payload::SelectionPayload::document(raw, |rect| {
                    exact_core_plan::geometry_record(Some(rect))
                })
            else {
                return Verdict::AppRefused;
            };
            let [start, end] = sample.offsets.map(|n| Value::Number(n.into()));
            let record = Value::record(vec![
                Value::str(sample.text),
                start,
                end,
                Value::list(sample.fragments),
            ]);
            return self.deliver_action(id, event, Some(record), writes);
        }
        // A swipe can close during layout without a scroll completion.
        #[cfg(any(not(exact_core_product), exact_swipe_toggles))]
        if event == EventKind::Toggle
            && value == "open,closed"
            && self
                .session
                .as_ref()
                .and_then(|session| session.node_site(id))
                .is_some_and(|site| {
                    exact_core_plan::swipes::has_swipe(&self.plan, &self.plan.node(site))
                })
        {
            return self.set_swipe_open(id, target.generation, false, writes);
        }
        #[cfg(all(exact_canvas_pans, exact_dialogs, not(exact_core_no_std)))]
        if let Some((_, popover)) = self
            .view
            .dialogs
            .live_request
            .filter(|&(live, _)| event == EventKind::Cancel && live == request)
        {
            if !self.begin_pan_request(false) {
                return Verdict::Dropped;
            }
            self.view.dialogs.live_request = None;
            if !self.takes_live_request(target.node, popover) {
                return Verdict::Dropped;
            }
        }
        #[cfg(not(exact_core_no_std))]
        if event == EventKind::Close && self.retires_close(target.node) {
            return Verdict::Dropped;
        }
        #[cfg(not(exact_core_no_std))]
        self.collect_before_cancel(event);
        #[cfg(not(exact_core_no_std))]
        let unheard = event == EventKind::Cancel && self.is_open_popover(target.node);
        #[cfg(exact_core_no_std)]
        let unheard = false;
        let session = self.session.as_mut().expect("displayed document");
        let has = !unheard && session.handler(id, event).is_some();
        // The host cannot see which record a selection action takes, so the range follows the mouse.
        #[cfg(any(not(exact_core_product), exact_text_ranges))]
        let (value, range) = match value.split_once(' ').filter(|_| event == EventKind::Press) {
            Some(_) if !has => {
                return self.dispatch(&mut Event::Press { node: target.node }, writes)
            }
            Some((mouse, range)) => {
                let range = range_commits::parse(range);
                (mouse, range.filter(|_| self.takes_text_range(id, event)))
            }
            None => (value, None),
        };
        let session = self.session.as_mut().expect("displayed document");
        let (payload, prior_commands, dialog_cmds_before) = match event {
            #[cfg(any(not(exact_core_product), exact_text_ranges))]
            EventKind::Press if range.is_some() => (range, None, 0),
            EventKind::Press
                if cfg!(any(exact_host_appkit, exact_press_detail)) && !value.is_empty() =>
            {
                let edge = self.view.scene.snapshot().padding_edge(target.node);
                let Some((record, _flags, _offset)) = gesture_commit::mouse(value, edge) else {
                    return Verdict::AppRefused;
                };
                // The host applies a published invocation. Links and other defaults still need Press.
                if cfg!(exact_press_detail) && !has {
                    let scene = self.view.scene.snapshot();
                    if scene.row::<exact_scene::Invocation>(target.node).is_none() {
                        return self.dispatch(&mut Event::Press { node: target.node }, writes);
                    }
                }
                #[cfg(not(exact_core_no_std))]
                let record =
                    Self::press_facts(&self.view, session, target.node, _flags, _offset, record);
                (Some(record), None, 0)
            }
            EventKind::Press | EventKind::Close => (None, None, 0),
            EventKind::Toggle => {
                let Some((a @ ("open" | "closed"), b @ ("open" | "closed"))) =
                    value.split_once(',')
                else {
                    return Verdict::AppRefused;
                };
                let record = Value::record(vec![Value::str(a), Value::str(b)]);
                (Some(record), None, 0)
            }
            EventKind::Cancel => {
                let prior = session.drain_commands();
                #[cfg(not(exact_core_no_std))]
                let before = self.pending_dialog_command_count();
                #[cfg(exact_core_no_std)]
                let before = 0;
                (None, Some(prior), before)
            }
            _ => return Verdict::Dropped,
        };
        #[cfg(exact_mac_text_export)]
        if event == EventKind::Press && request != 0 {
            // An ordinary button without a handler may invoke a dialog or follow a link.
            if !has {
                return if payload.is_none() {
                    self.dispatch(&mut Event::Press { node: target.node }, writes)
                } else {
                    Verdict::Accepted
                };
            }
            // Only this commit can spend the foreground press. Discard older, unactivated saves.
            self.collect_host_commands(None);
            self.window.export_activation = request as u32;
            let verdict = self.deliver_action(id, event, payload, writes);
            self.window.export_activation = 0;
            return verdict;
        }
        let verdict = if has {
            self.deliver_action(id, event, payload, writes)
        } else {
            Verdict::Accepted
        };
        if event == EventKind::Toggle {
            return verdict;
        }
        let allowed = prior_commands.is_some_and(|mut prior| {
            #[cfg(not(exact_core_no_std))]
            let mut allowed = self.pending_dialog_command_count() == dialog_cmds_before;
            #[cfg(exact_core_no_std)]
            let mut allowed = true;
            let session = self.session.as_mut().expect("displayed document");
            for c in session.drain_commands() {
                match c.0.as_str() {
                    "haptic" => prior.push(c),
                    _ => allowed = false,
                }
            }
            if !prior.is_empty() {
                session.restore_commands(prior);
            }
            allowed
        });
        if verdict == Verdict::Accepted {
            let (node, generation) = (target.node, target.generation);
            self.view.native_decision =
                NativeDecision::new(request, node, generation, u32::from(allowed));
        }
        verdict
    }
}

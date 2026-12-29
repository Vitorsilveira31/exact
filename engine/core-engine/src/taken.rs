//! What a host takes from the engine after a turn: a revision, the calls and the next deadline.
use super::*;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(crate) fn take_revision_observing_edits(
        &mut self,
        observe: impl FnOnce(&Self),
    ) -> Result<Option<Revision>, String> {
        // A timer or a data reply can request a distant row without changing
        // any visible state. Mount it before testing whether a scene is due.
        #[cfg(not(exact_core_no_std))]
        if Self::HOST_REVEALS && !self.view.status.in_flight() {
            self.prepare_host_commands();
        }
        #[cfg(all(exact_native, not(exact_core_no_std)))]
        let dialog_ready = self.has_pending_dialog_commands() && !self.view.status.in_flight();
        #[cfg(not(all(exact_native, not(exact_core_no_std))))]
        let dialog_ready = false;
        let Some(session) = &mut self.session else {
            return Ok(None);
        };
        Self::settle_geometry(
            session,
            &mut self.view,
            &self.window,
            #[cfg(exact_engine_development)]
            self.inspect.dev.as_deref(),
        )?;
        #[cfg(all(exact_native, exact_host_appkit, not(exact_core_no_std)))]
        let offer_end = self.window.reveals_element();
        #[cfg(all(exact_native, any(not(exact_host_appkit), exact_core_no_std)))]
        let offer_end = false;
        // An answer or reveal can retire placement without changing the core.
        // Leave the withdrawal pending until the next frame can carry it.
        #[cfg(exact_native)]
        let placing = self.view.places_lists.is_some()
            && !self.view.status.in_flight()
            && session.placements_moved(offer_end);
        #[cfg(not(exact_native))]
        let placing = false;
        if !self.view.status.ready(session.core()) && !dialog_ready && !placing {
            #[cfg(test)]
            if self.tests.seed == Seed::BlockedWalk {
                let _ = self.view.project::<EDITS>(&session.style_reader());
            }
            #[cfg(any(exact_orientationlock, feature = "development"))]
            self.refresh_orientation();
            #[cfg(exact_apple_motion)]
            if !self.view.status.in_flight() {
                self.take_transition_policy();
            }
            // A turn can change the wake result and nothing the scene shows.
            #[cfg(any(exact_wakelock, feature = "development"))]
            {
                let wake = self.request_change(&self.wake);
                self.refresh_wake(wake);
            }
            #[cfg(any(exact_window_requests, feature = "development"))]
            {
                let window = self.window_change();
                self.refresh_window(window);
            }
            #[cfg(exact_later_rows)]
            return self.later_rows();
            #[cfg(not(exact_later_rows))]
            return Ok(None);
        }
        if ROUTES {
            self.expire_placements();
        }
        #[cfg(exact_native)]
        let moved = self.place_and_read_lists(offer_end)?;
        #[cfg(any(exact_orientationlock, feature = "development"))]
        self.refresh_orientation();
        // Include rows prepared by list placement before the walk consumes them.
        observe(self);
        #[cfg(any(exact_wakelock, feature = "development"))]
        let wake = self.request_change(&self.wake);
        #[cfg(any(exact_window_requests, feature = "development"))]
        let window = self.window_change();
        #[cfg(exact_native)]
        let next = self.walk_native(!moved)?;
        #[cfg(exact_later_rows)]
        let next = next.map(|revision| self.without_later_rows(revision));
        #[cfg(not(exact_native))]
        let next = {
            let next = self.delta(true)?;
            #[cfg(exact_apple_motion)]
            let next = self.with_transition_policy(next);
            self.freeze_revision(next.as_ref())?;
            next
        };
        #[cfg(any(exact_wakelock, feature = "development"))]
        self.refresh_wake(wake);
        #[cfg(any(exact_window_requests, feature = "development"))]
        self.refresh_window(window);
        #[cfg(any(exact_orientationlock, feature = "development"))]
        if next.is_some() {
            self.orientation.seen.clear();
        }
        Ok(next)
    }

    fn settle_geometry(
        session: &mut Session<DATA, SELECT>,
        view: &mut PublicationState<SELECT>,
        window: &WindowState,
        #[cfg(exact_engine_development)] dev: Option<&development::DevState>,
    ) -> Result<(), String> {
        let numbers = &view.numbers;
        session.prepare_geometry(
            &mut view.status,
            || window.geometry(),
            |session, id| Self::travel(session, numbers, id),
            |_session, _id| {
                #[cfg(exact_engine_development)]
                return dev?.page_regions(_session, _id);
                #[cfg(not(exact_engine_development))]
                None
            },
        )
    }

    /// Place the lists. The rows that show are known once the placed rows are measured, and an
    /// answer about them can change the rows again.
    #[cfg(exact_native)]
    fn place_and_read_lists(&mut self, offer_end: bool) -> Result<bool, String> {
        let mut moved = false;
        for _ in 0..3 {
            moved |= self
                .place_lists(offer_end)
                .map_err(|v| format!("list viewport measurement refused: {v:?}"))?;
            let Some(session) = self.session.as_mut().filter(|s| s.reads_visible_rows()) else {
                break;
            };
            let before = session.reader().epoch();
            Self::settle_geometry(
                session,
                &mut self.view,
                &self.window,
                #[cfg(exact_engine_development)]
                self.inspect.dev.as_deref(),
            )?;
            if session.reader().epoch() == before {
                break;
            }
        }
        Ok(moved)
    }

    /// `project` gets each call with its `forced` and its `refresh`.
    pub(crate) fn map_calls<T>(
        &mut self,
        project: impl Fn(&Self, Call<Capability>, bool, bool) -> T,
    ) -> Vec<T> {
        if !DATA {
            return Vec::new();
        }
        #[cfg(all(
            not(exact_core_no_std),
            any(not(exact_core_product), exact_text_ranges)
        ))]
        self.collect_range_commits();
        #[cfg(all(
            not(exact_core_no_std),
            any(not(exact_core_product), exact_share_results)
        ))]
        self.collect_share_sends(None);
        #[cfg(exact_activities)]
        {
            let sends = self.issued_activity_sends();
            self.window.activity_sends.extend(sends);
        }
        let calls = self
            .session
            .as_mut()
            .map_or_else(Vec::new, Session::take_calls);
        let projected = calls
            .into_iter()
            .map(|issued| {
                let call = Call {
                    capability: self.capability(issued.capability),
                    target: issued.call.target,
                    source: issued.call.source,
                    args: issued.call.args,
                };
                project(self, call, issued.call.forced, issued.call.refresh)
            })
            .collect();
        #[cfg(all(feature = "app-modules", not(exact_core_no_std)))]
        self.calls.activated.clear();
        projected
    }
}

impl<const EDITS: bool, const ROUTES: bool, const SELECT: u32> Calls
    for CoreEngine<true, EDITS, ROUTES, SELECT>
{
    fn take_calls(&mut self) -> Vec<Call<Self::Capability>> {
        self.map_calls(|_, call, _, _| call)
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32> Deadlines
    for CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    fn live_clock(&mut self, clock: Box<dyn FnMut() -> f64>) -> Verdict {
        if self.retired {
            return Verdict::Ended;
        }
        #[cfg(not(exact_core_no_std))]
        {
            return self.lend_clock(clock);
        }
        #[cfg(exact_core_no_std)]
        {
            self.timing.clock = Some(clock);
            Verdict::Accepted
        }
    }

    fn present_frames(&mut self, interval_ms: f64) -> Verdict {
        #[cfg(not(exact_core_no_std))]
        if interval_ms.is_finite() && interval_ms >= 0. {
            if interval_ms != self.log.frame_ms() {
                self.log.frames.get_or_insert_default().interval_ms = interval_ms;
            }
            return Verdict::Accepted;
        }
        let _ = interval_ms;
        Verdict::AppRefused
    }

    fn deadline(&self) -> Option<Deadline> {
        self.issued_deadline()
    }

    fn armed_deadline(&mut self) -> Option<ArmedDeadline> {
        #[cfg(not(exact_core_no_std))]
        {
            return self.capture_arm();
        }
        #[cfg(exact_core_no_std)]
        None
    }

    /// Mutation deadlines resume through a posted clock interval or armed deadline wake.
    fn post_deadline(&mut self, arm: ArmedDeadline, now_ms: f64) -> Verdict {
        #[cfg(not(exact_core_no_std))]
        {
            return self.queue_deadline(arm, now_ms);
        }
        #[cfg(exact_core_no_std)]
        {
            let _ = (arm, now_ms);
            Verdict::AppRefused
        }
    }
}

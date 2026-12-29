use super::*;

impl Session {
    pub(crate) fn pump_loader(&mut self, now_ms: u64) {
        #[cfg(all(exact_native, exact_geometry_observers))]
        {
            self.sizes.now_ms = self.sizes.now_ms.max(now_ms);
        }
        #[cfg(all(exact_native, exact_dialogs))]
        {
            self.dialogs.last_now_ms = self.dialogs.last_now_ms.max(now_ms);
        }
        #[cfg(exact_local_calls)]
        self.pump_with_local_calls(now_ms);
        #[cfg(all(feature = "ibex-carrier", not(exact_local_calls)))]
        core_engine::pump_loader_with_ibex(
            &mut self.engine,
            &mut self.loader,
            &mut self.transport,
            &mut self.ibex,
            now_ms,
        );
        #[cfg(not(any(feature = "ibex-carrier", exact_local_calls)))]
        let _ = self
            .loader
            .pump(core(&mut self.engine), &mut self.transport, now_ms);
        #[cfg(any(exact_collection, not(any(target_os = "android", exact_core_product))))]
        self.engine.settle();
        let end = self.engine.next_turn_index();
        #[cfg(exact_android_diagnostics)]
        for index in std::mem::replace(&mut self.next_report, end)..end {
            log_warning(turn_warning(&self.engine, index));
            log_warning(self.engine.next_limit());
        }
        self.engine.forget_turns(end);
        #[cfg(exact_rust_sources)]
        self.dispatch_sources(now_ms);
    }

    /// Take newly issued HTTP requests queued by the loader since the previous call.
    pub fn take_http_requests(&mut self) -> Vec<PendingHttp> {
        let mut started = std::mem::take(&mut self.transport.started);
        for request in &mut started {
            let exchange = self.transport.exchanges.get(&request.id);
            let asker = exchange.and_then(|x| self.loader.asker(x));
            request.picture = asker.is_some_and(|cap| cap.picture.is_some());
            let limit = asker.and_then(|cap| self.engine.request_limit(cap));
            request.limit = limit.unwrap_or(0);
        }
        started
    }

    /// Take IDs of already-dispatched HTTP requests cancelled by the loader (`LLP 1240.001` D4),
    /// and of those whose picture the host can free.
    pub fn take_aborted_http(&mut self) -> Vec<u64> {
        #[cfg(any(exact_source_pictures, not(target_os = "android")))]
        self.transport
            .aborted
            .append(&mut self.transport.released.lock().unwrap());
        std::mem::take(&mut self.transport.aborted)
    }

    /// Take the updated `EXKP` kept-answers image when a committed turn changed a `keep` resource
    /// (`LLP 1240.002` D4); returns `None` on unrelated turns.
    pub fn take_kept(&mut self) -> Option<Vec<u8>> {
        self.engine.take_kept()
    }

    /// Deliver an HTTP response for a previously issued request.
    pub fn complete_http(
        &mut self,
        id: u64,
        status: u16,
        headers: Vec<(String, String)>,
        body: Vec<u8>,
        now_ms: u64,
    ) -> bool {
        let Some(exchange) = self.transport.exchanges.remove(&id) else {
            return false;
        };
        #[cfg(any(exact_source_pictures, not(target_os = "android")))]
        if (200..300).contains(&status) {
            let asker = self.loader.asker(&exchange);
            if let Some(picture) = asker.and_then(|cap| cap.picture.as_ref()) {
                let released = self.transport.released.clone();
                picture.on_release(move || released.lock().unwrap().push(id));
            }
        }
        let verdict = self.loader.complete(
            &exchange,
            Reply::Response {
                status,
                headers,
                body,
            },
            now_ms,
        );
        self.pump_loader(now_ms);
        matches!(verdict, Verdict::Queued | Verdict::Accepted)
    }

    /// Deliver an HTTP transport failure for a previously issued request.
    pub fn fail_http(&mut self, id: u64, now_ms: u64) -> bool {
        self.fail_http_with(id, FailureKind::Network, "network error".into(), now_ms)
    }

    /// Deliver a typed HTTP transport failure (`Network`, `Refused`, or `Timeout`) with detail
    /// (`LLP 1240.001` D4).
    pub fn fail_http_with(
        &mut self,
        id: u64,
        kind: FailureKind,
        message: String,
        now_ms: u64,
    ) -> bool {
        let Some(exchange) = self.transport.exchanges.remove(&id) else {
            return false;
        };
        let verdict = self
            .loader
            .complete(&exchange, Reply::Failed { kind, message }, now_ms);
        self.pump_loader(now_ms);
        matches!(verdict, Verdict::Queued | Verdict::Accepted)
    }
}

//! The commands of an action to an `iframe`.
use super::{editor_node, Host};
use crate::{Calls, Http};
use exact_core_engine::CoreEngine;
use exact_plan::EventKind;
use exact_scene::Target;

/// What an action asks of an `iframe`.
#[derive(Clone, Debug, PartialEq)]
pub enum Ask {
    /// Give its document a text.
    Post(String),
    /// Load it again. `whole` leaves out what the browser has kept.
    Reload { whole: bool },
    /// Go to this address.
    Navigate(String),
    /// Go so many pages forward in its history, or back.
    Traverse(i32),
    /// Stop the page that is on its way.
    Stop,
    /// Go to an address that no web page has.
    Refused,
}

/// What a page of the web did, for the action of the `event`.
#[derive(Clone, Debug, PartialEq)]
pub struct Told {
    pub event: EventKind,
    pub url: String,
    pub title: String,
    pub back: bool,
    pub forward: bool,
    pub loading: bool,
    /// The link that the person follows.
    pub destination: String,
    /// The name of the error, and what a person can read of it.
    pub error: &'static str,
    pub message: String,
}

impl Told {
    /// Give it to the action of the `iframe`, if that still shows this source.
    pub(crate) fn report<
        const DATA: bool,
        const EDITS: bool,
        const ROUTES: bool,
        const SELECT: u32,
    >(
        &self,
        engine: &mut CoreEngine<DATA, EDITS, ROUTES, SELECT>,
        page: (u64, Target, u32, &str),
    ) -> Result<(), String> {
        let state = [self.back, self.forward, self.loading];
        let texts = [
            &self.url,
            &self.destination,
            &self.title,
            self.error,
            &self.message,
        ];
        engine.webview_told(page, self.event, state, texts)
    }
}

impl<
        C: Calls,
        H: Http,
        const DATA: bool,
        const EDITS: bool,
        const ROUTES: bool,
        const SELECT: u32,
    > Host<C, H, DATA, EDITS, ROUTES, SELECT>
{
    /// What actions asked since the last call, in order, each with the one `iframe` that has
    /// the `id`. The others have nowhere to go.
    pub fn take_asks(&mut self) -> Vec<(u32, Ask)> {
        let asks = std::mem::take(&mut self.asks).into_iter();
        let companion = &self.companion;
        let sent = asks.filter_map(|(id, ask)| Some((editor_node(companion, &id)?, ask)));
        sent.collect()
    }
}

//! The documents of each `iframe`, for a window that shows them in web views (LLP 1271.009).
use super::{editor_node, Host};
use crate::{Calls, Http};
use base64::{engine::general_purpose::STANDARD, Engine as _};
use exact_core_plan::{node_bindings, vocab::PropId, BindingKey};
use exact_plan::NodesId;
use exact_scene::{Kind, Target};
use std::{collections::HashMap, sync::Arc};

/// What an action asks of an `iframe`.
#[derive(Clone, Debug, PartialEq)]
pub enum Ask {
    /// Give its document a text.
    Post(String),
    /// Load it again. `whole` leaves out what the browser has kept.
    Reload { whole: bool },
}

/// What one `iframe` shows in the applied revision.
#[derive(Clone, Debug, PartialEq)]
pub struct Page {
    pub session: u64,
    pub target: Target,
    /// The number of its declaration. A bundled document is known by it.
    pub declaration: u32,
    pub source: Arc<str>,
    /// Its `sandbox` allows scripts. The check then asks a document of the app for a `message`
    /// handler.
    pub scripts: bool,
}

impl Page {
    /// Whether both show one document in one place. Another element can advance the revision.
    pub fn same(&self, other: &Self) -> bool {
        let place = |p: &Self| (p.session, p.target.node, p.target.generation, p.declaration);
        place(self) == place(other) && self.source == other.source
    }

    /// The document with the policy of its `sandbox`: it uses only what it contains, and
    /// without scripts it runs nothing. `first` comes before it.
    pub fn html(&self, bundled: &HashMap<u32, Arc<str>>, first: &str) -> Option<String> {
        const POLICY: &str = "default-src 'none'; style-src 'unsafe-inline'; img-src data:; font-src data:; form-action 'none'; base-uri 'none'";
        let scripts = match self.scripts {
            true => "; script-src 'unsafe-inline'",
            false => "",
        };
        let given;
        let body = match bundled.get(&self.declaration) {
            Some(body) => &**body,
            None => {
                given = inline(&self.source)?;
                &given
            }
        };
        // Standards mode keeps the body's height independent of the viewport.
        (!body.contains('\0')).then(|| {
            format!(
                r#"<!doctype html><meta http-equiv="Content-Security-Policy" content="{POLICY}{scripts}">{first}{body}"#
            )
        })
    }
}

/// The document in a `data:text/html` address.
fn inline(url: &str) -> Option<String> {
    let (header, payload) = url.split_once(',')?;
    let header = header.to_ascii_lowercase();
    let mime = header.strip_suffix(";base64").unwrap_or(&header);
    if !matches!(mime, "data:text/html" | "data:text/html;charset=utf-8") {
        return None;
    }
    let mut parts = payload.split('%');
    let mut bytes = parts.next()?.as_bytes().to_vec();
    for part in parts {
        let (code, rest) = part.split_at_checked(2)?;
        let digits = code.bytes().all(|b| b.is_ascii_hexdigit());
        bytes.push(u8::from_str_radix(code, 16).ok().filter(|_| digits)?);
        bytes.extend_from_slice(rest.as_bytes());
    }
    if header != mime {
        bytes = STANDARD.decode(bytes).ok()?;
    }
    String::from_utf8(bytes).ok()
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
    /// Another value after every turn that can have changed an `iframe`. A new source
    /// alone publishes no revision of the scene.
    pub fn pages_turn(&self) -> (u64, u64, u64) {
        let header = &self.snapshot.header;
        (
            header.session,
            header.revision,
            exact_engine_api::Engine::next_turn_index(&self.engine),
        )
    }

    /// Every mounted `iframe` in reading order. One without a page waits for the
    /// engine's next revision.
    pub fn mounted_pages(&self) -> Vec<(u32, Option<Page>)> {
        let session = self.snapshot.header.session;
        let mut nodes = self.snapshot.all_reading_order();
        nodes.retain(|&id| {
            let item = self.snapshot.item(id);
            item.is_some_and(|i| Kind::of(i.node.kind) == Some(Kind::WebView))
        });
        let plan = self.engine.plan();
        let page = |node| {
            let (target, declaration, source) = self.engine.webview_grant(node)?;
            let node = plan.node(NodesId(declaration - 1));
            let sandbox = node_bindings(plan, &node).find(|b| b.is_prop(PropId::Sandbox));
            Some(Page {
                scripts: sandbox.and_then(|b| b.direct_text(plan)) == Some("allow-scripts"),
                session,
                target,
                declaration,
                source,
            })
        };
        nodes.into_iter().map(|node| (node, page(node))).collect()
    }

    /// Whether the page is one of the web and not a document of the app.
    pub fn web_page(&self, page: &Page) -> bool {
        let plan = self.engine.plan();
        exact_core_link::reader::web_page(plan, &plan.node(NodesId(page.declaration - 1)))
    }

    /// What actions asked since the last call, in order, each with the one `iframe` that has
    /// the `id`. The others have nowhere to go.
    pub fn take_asks(&mut self) -> Vec<(u32, Ask)> {
        let asks = std::mem::take(&mut self.asks).into_iter();
        let companion = &self.companion;
        let sent = asks.filter_map(|(id, ask)| Some((editor_node(companion, &id)?, ask)));
        sent.collect()
    }

    /// A web page has loaded. Its box keeps the size that the app gave it.
    pub fn page_loaded(&mut self, page: &Page) -> Result<(), String> {
        let (session, target, declaration) = (page.session, page.target, page.declaration);
        let engine = &mut self.engine;
        engine.webview_loaded(session, target, declaration, &page.source)?;
        self.settle()
    }

    /// A shown document sent the app a text, or none when it has ended its messages.
    pub fn page_said(&mut self, page: &Page, text: Option<&str>) -> Result<(), String> {
        let (session, target, declaration) = (page.session, page.target, page.declaration);
        let (engine, source) = (&mut self.engine, &*page.source);
        match text {
            Some(text) => engine.webview_message(session, target, declaration, source, text)?,
            None => engine.webview_closed(session, target, declaration, source)?,
        }
        self.settle()
    }

    /// Give the engine the height of a shown document at the width of its frame. The
    /// first height of a document also runs `load=`. Returns whether the size still applies.
    pub fn measure_page(
        &mut self,
        page: &Page,
        (width, height): (f32, f32),
        first: bool,
    ) -> Result<bool, String> {
        let (session, target, declaration) = (page.session, page.target, page.declaration);
        let source = &*page.source;
        let engine = &mut self.engine;
        let applies =
            engine.webview_size_for_source(session, target, declaration, source, width, height);
        if applies {
            if first {
                engine.webview_loaded(session, target, declaration, source)?;
            }
            self.settle()?;
        }
        Ok(applies)
    }
}

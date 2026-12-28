//! A first-party page and its explicitly selected siblings (LLP 1231.000 D30).
use super::*;
use exact_linux_api::page::Page as Assets;
use std::path::Path;

pub(super) struct Bundle(pub(super) Assets);

impl Documents {
    pub fn bundled(plan: &exact_plan::Plan, root: &Path, names: &[&str]) -> Result<Self, String> {
        Self::admitted(Assets::read(plan, root, names)?)
    }

    pub(in crate::desktop) fn admitted(
        (sites, page): (Vec<usize>, Assets),
    ) -> Result<Self, String> {
        let page = Page::Bundle(Arc::new(Bundle(page)));
        let sites = sites.into_iter();
        Ok(Self(
            sites.map(|site| (site as u32, page.clone())).collect(),
        ))
    }
}

const POLICY: &str = "default-src 'none'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; connect-src 'self'; frame-src 'none'; base-uri 'none'; form-action 'none'; object-src 'none'; worker-src 'none'";
const SCHEME: &str = "exactpage";

impl Bundle {
    pub(super) async fn open(
        self: Arc<Self>,
        webkit: Rc<WebKit>,
        owner: &Weak<Load>,
    ) -> Option<()> {
        let mut random = [0u8; 16];
        getrandom::fill(&mut random).ok()?;
        let host = u128::from_be_bytes(random);
        let origin = format!("{SCHEME}://v{host:032x}");
        let url = format!("{origin}{}", self.0.entry);
        let prefix = origin.clone();
        let context = webkit.context(SCHEME, move |request| self.serve(&prefix, request));
        let rules = format!(
            r#"[{{"trigger":{{"url-filter":".*"}},"action":{{"type":"block"}}}},{{"trigger":{{"url-filter":"^{origin}/"}},"action":{{"type":"ignore-previous-rules"}}}}]"#
        );
        let rules = glib::Bytes::from_owned(rules.into_bytes());
        let content = webkit.content();
        webkit.restrict(&content, rules).await?;
        listen(&webkit, &content, owner, &origin, true)?;
        let network = webkit.network(None);
        let guest = Guest {
            scripts: true,
            context: Some(&context),
            ..Guest::new(&network, &content, POLICY)
        };
        let view = prepare(&webkit, owner, guest)?;
        navigation(&webkit, &view, owner, url.clone());
        let current = owner.clone();
        view.connect_local("close", false, move |_| {
            refuse(&current);
            None
        });
        webkit.load(&view, &url);
        Some(())
    }

    fn serve(&self, origin: &str, request: &webkit::Request) {
        let address = request.address();
        let path = address.as_deref().and_then(|url| url.strip_prefix(origin));
        let Some((body, mime)) = path.and_then(|path| self.0.get(path)) else {
            return request.refuse();
        };
        let policy = format!("sandbox allow-scripts allow-same-origin; {POLICY}");
        // Strict stylesheet loading checks the HTTP header as well as the response type.
        let mut headers = vec![
            ("Content-Type", mime),
            ("Cache-Control", "no-store"),
            ("X-Content-Type-Options", "nosniff"),
        ];
        if mime == "text/html" {
            headers.push(("Content-Security-Policy", &policy));
        }
        request.finish(body, mime, &headers);
    }
}

#[cfg(test)]
#[path = "bundle_tests.rs"]
mod tests;

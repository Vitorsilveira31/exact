use std::time::Duration;
#[cfg(feature = "http-tls")]
use ureq::tls::{RootCerts, TlsConfig};

const CONNECT: Duration = Duration::from_secs(5);
const TOTAL: Duration = Duration::from_secs(15);

/// Give a request at least the milliseconds that its source's `timeout` allows.
#[cfg(any(
    feature = "loopback",
    feature = "web-reads",
    all(target_os = "linux", feature = "reads")
))]
pub(crate) fn allow<B>(
    request: ureq::RequestBuilder<B>,
    limit: Option<u32>,
) -> ureq::RequestBuilder<B> {
    let Some(limit) = limit else { return request };
    let limit = Duration::from_millis(limit.into());
    let config = request.config().timeout_connect(Some(limit.max(CONNECT)));
    config.timeout_global(Some(limit.max(TOTAL))).build()
}

type Builder = ureq::config::ConfigBuilder<ureq::typestate::AgentScope>;

fn config() -> Builder {
    let config = ureq::Agent::config_builder()
        .http_status_as_error(false)
        .max_redirects(0)
        .max_redirects_will_error(false)
        .proxy(None);
    #[cfg(feature = "http-tls")]
    let config = config.tls_config(
        TlsConfig::builder()
            .root_certs(RootCerts::PlatformVerifier)
            .build(),
    );
    config
}

pub(crate) fn agent() -> ureq::Agent {
    let config = config()
        .timeout_connect(Some(CONNECT))
        .timeout_global(Some(TOTAL));
    config.build().into()
}

/// An agent for one response without an end, which fails after `idle` without a byte.
#[cfg(feature = "event-streams")]
pub(crate) fn streaming(idle: Duration) -> ureq::Agent {
    let config = config()
        .timeout_resolve(Some(idle))
        .timeout_connect(Some(idle))
        .timeout_per_write(Some(idle))
        .timeout_per_read(Some(idle));
    config.build().into()
}

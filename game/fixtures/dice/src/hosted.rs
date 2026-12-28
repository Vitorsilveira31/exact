use crate::{producers, Args, Dice, IDENTITY, SEED};
use exact_game_hosted::{exact_game_host::Refusal, HostedWorld};
use exact_game_session::{core::data, Origin, Renderer, Session};

/// The world an app's canvas starts. It takes no arguments.
pub fn hosted_world(_: &str, bundle: Option<&[u8]>) -> Result<HostedWorld, Refusal> {
    hosted_world_for(bundle, exact_gpu_device::Capabilities::default(), false)
}

/// `eager_pipelines` makes every pipeline at once, for the shader bake.
pub fn hosted_world_for(
    bundle: Option<&[u8]>,
    capabilities: exact_gpu_device::Capabilities,
    eager_pipelines: bool,
) -> Result<HostedWorld, Refusal> {
    let mut session = Session::new(0, 0);
    if bundle.is_some() {
        session.record_shader_selections().map_err(Refusal)?;
    }
    let args = data::encode(&Args::default());
    session
        .make_with(
            || Ok(Origin::of::<Dice>(IDENTITY, args, SEED, producers)),
            move |generation, lifetime| {
                let mut renderer = Renderer::new(capabilities, generation, lifetime);
                if eager_pipelines {
                    renderer.materialize_pipelines();
                }
                renderer
            },
        )
        .map_err(|why| Refusal(why.to_string()))?;
    session
        .devices(exact_game_input::Bindings::new())
        .map_err(|why| Refusal(why.to_string()))?;
    HostedWorld::new(session, bundle.map(<[u8]>::to_vec))
}

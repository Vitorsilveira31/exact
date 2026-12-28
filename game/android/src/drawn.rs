//! The shell's product over an app's own `Surface` types (LLP 1009). It mounts one by the name
//! that `app.json` gives it, with the shaders that the build put into the library.
use crate::host::{AndroidFrameHost, PlatformClocks};
use crate::pump::{Lease, Pump};
use crate::vulkan::{Owner, VulkanSurface, CAPABILITIES};
use exact_android_shell::android::{Boot, NativeWindow, Product};
use exact_android_shell::Drawn as Canvas;
use exact_android_shell::FrameHandle;
use exact_game_host::{Made, Refusal, WallTime};
use exact_game_hosted::DeviceEvent;
use exact_game_mount::{channel, FrameExecutor, Launch, Mount};
use exact_gpu_device::NoticeWake;
use exact_gpu_surface::Surface;
use exact_gpu_vulkan::{AndroidWindow, VulkanFrameExecutor};
use std::marker::PhantomData;

/// One row of the table that the build writes from `surfaces` in `app.json`.
pub struct Drawn {
    pub name: &'static str,
    /// [`make`] for the row's type and the shaders baked for it.
    pub make: fn(&'static str, NoticeWake, Canvas) -> Result<Made<DeviceEvent>, Refusal>,
}

/// Makes a row's surface with the shaders that the build baked for it.
pub fn make<S: Surface + 'static>(
    name: &'static str,
    shaders: &'static [u8],
    wake: NoticeWake,
    canvas: Canvas,
) -> Result<Made<DeviceEvent>, Refusal> {
    exact_game_surface::make::<S, _>(name, Some(shaders), wake, canvas.link.clone(), move || {
        canvas.glyphs()
    })
}

/// What a library registers: its surfaces and its native calls, as [`Library`](crate::Library)
/// has for games.
pub trait Surfaces {
    const SURFACES: &'static [Drawn];
    fn window(owner: &Owner) -> AndroidWindow;
    fn api_level() -> u32;
}

/// The shell's product over a library's surfaces.
pub struct DrawnProduct<L>(PhantomData<L>);

impl<L: Surfaces> Product for DrawnProduct<L> {
    fn run(boot: Boot, frame: &mut FrameHandle<NativeWindow>) -> Result<(), String> {
        run::<L>(boot, frame).map_err(|Refusal(why)| why)
    }

    fn claims_key(code: i32) -> bool {
        crate::android_keycode_to_physical(code).is_some()
    }
}

fn run<L: Surfaces>(boot: Boot, frame: &mut FrameHandle<NativeWindow>) -> Result<(), Refusal> {
    let name = boot.game.as_deref().unwrap_or_default();
    let row = L::SURFACES.iter().find(|row| row.name == name);
    let (row, drawn) = row.zip(boot.drawn.as_ref()).ok_or_else(|| {
        Refusal(format!(
            "surface {name:?} has no drawer. Name its Rust type under \"surfaces\" in app.json."
        ))
    })?;
    let mut executor = VulkanFrameExecutor::android(CAPABILITIES, false);
    let device = executor.recover(None, 1).map_err(Refusal)?;
    let (mut handle, notices) = channel::<DeviceEvent, Lease<Owner>>();
    let mut pump = Pump::new(L::api_level());
    let wake = pump.shell_wake(notices.wake());
    frame.register_wake(wake.clone());
    boot.posts.set_wake(wake);
    let draw = notices.wake();
    drawn.draws_with(move || draw.request_draw());
    let Some((window, facts, at)) = pump.await_window(frame)? else {
        return Ok(());
    };
    let host = AndroidFrameHost::unsaved(
        executor,
        VulkanSurface::new(L::window),
        PlatformClocks,
        boot.clock,
    );
    let make = {
        let (wake, canvas) = (notices.wake(), drawn.clone());
        move |_: &str, _: Option<&[u8]>, _: WallTime| (row.make)(row.name, wake, canvas)
    };
    let launch = Launch {
        make,
        args: "{}",
        at,
        kept: None,
        window,
        facts,
    };
    let Some(mut mount) = Mount::open(host, device, notices, launch)? else {
        return Ok(());
    };
    let report = boot.report.clone();
    pump.drive_with_surface(
        &mut mount,
        frame,
        &mut handle,
        |_| report(Ok(())),
        &boot.posts,
        boot.record.as_deref(),
    )
}

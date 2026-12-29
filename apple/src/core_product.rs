//! Engine selected by a product whose plan the incremental core admits whole (LLP 1190
//! C8): the core, with the links the tool generated for that plan, in place of the current
//! engine. The tool states the choice when it builds the product's archive.
#[cfg(exact_core_no_std)]
use alloc::{
    boxed::Box,
    string::{String, ToString},
};
use exact_core_engine::HostInputs;
use exact_core_plan::{Admitted, PlanInput, StyleColumn as Column};
use exact_engine_api::{Metrics, Platform, Viewport};
use exact_scene::text::{AxisOffer, Measurement, StyledPlatform};

#[cfg(all(not(exact_core_no_std), any(exact_host_appkit, test)))]
#[path = "mac_text.rs"]
mod mac_text;

/// The catalogue shares this record across literal plans. The text stays in the plan.
#[cfg(exact_text_root)]
const LINKS: exact_core_plan::Links = {
    use exact_core_plan::{Bodies, Decoder, Links, Product, TEXT_ROOT};
    // A literal is read directly from the plan. No evaluator body is admissible.
    Links {
        product: Some(&Product {
            flex: false,
            grid: false,
            buttons: false,
            bound_edges: &[],
        }),
        property_mask: TEXT_ROOT,
        decoder: Decoder::new(TEXT_ROOT, false),
        body: Bodies {
            admits: Some(|_| false),
            lower: |_| Err("a literal text root cannot run a body".into()),
        },
        opcodes: |_| true,
        layout: Some(exact_core_layout::driver_text_root),
        clipboard: None,
        style_column: None,
        uikit_row_inset: None,
        run: None,
        styles: None,
        routes: None,
        regions: None,
        clips: None,
        data: None,
        fetches: None,
        theme: None,
        columns: None,
        native: None,
    }
};
#[cfg(all(
    exact_core_product,
    not(any(exact_apple_world, exact_core_dynamic, exact_text_root))
))]
const LINKS: exact_core_plan::Links = include!(env!("EXACT_CORE_LINKS"));
#[cfg(all(exact_core_product, not(exact_apple_world), exact_core_dynamic))]
const LINKS: exact_core_plan::Links = {
    let mac = cfg!(exact_host_appkit);
    let mut links = exact_core_link::apple_window(mac, cfg!(exact_canvas_images))
        .with_clipboard_writer(cfg!(feature = "clipboard-writer"))
        .with_wakelock(cfg!(exact_wakelock));
    if mac {
        links.columns = Some(exact_core_link::STATUS_COLUMNS);
    }
    // The full text engine attaches its shaper to a driver of its own.
    #[cfg(feature = "tier2-text")]
    let links = exact_core_plan::Links {
        layout: Some(exact_core_layout::driver_all_tier2),
        ..links
    };
    links
};
#[cfg(any(not(exact_core_product), exact_apple_world))]
pub(super) const LINKS: exact_core_plan::Links = {
    let mut links = exact_core_link::dynamic_window(COLUMN, true)
        .with_clipboard_writer(cfg!(feature = "clipboard-writer"))
        .with_wakelock(cfg!(any(exact_wakelock, test)))
        .with_orientationlock(cfg!(test));
    // Hostless tests take the sound operations without a player.
    if cfg!(not(exact_core_product)) {
        links.native = Some(&exact_core_plan::native_tables::NativeTables::COMMAND_OBSERVER);
    }
    links
};

/// The session's engine: the core, with what this plan's links select and nothing else.
#[cfg(all(exact_core_product, not(exact_apple_world)))]
pub(super) type Interim = exact_core_engine::CoreEngine<
    { LINKS.data.is_some() },
    { exact_core_engine::edits(&LINKS) },
    { exact_core_engine::routes(&LINKS) },
    { LINKS.selection() },
>;
#[cfg(any(not(exact_core_product), exact_apple_world))]
pub(super) type Interim = exact_core_engine::CoreEngine;

/// Keep per-app and stamped products on the same style metrics.
pub(super) const COLUMN: Column = if cfg!(any(
    target_os = "ios",
    all(
        not(exact_core_product),
        any(exact_button_metrics, exact_key_routes)
    )
)) {
    // The portable worker harness requests the same UIKit admission as a device.
    Column::Ios
} else {
    Column::Web
};

#[cfg(all(exact_core_product, not(exact_apple_world)))]
type Admission = Admitted<{ LINKS.data.is_some() }, { LINKS.selection() }>;
#[cfg(any(not(exact_core_product), exact_apple_world))]
type Admission = Admitted<true, { u32::MAX }>;

type AdmissionResult = Result<Admission, String>;

#[cfg(all(exact_core_product, not(exact_core_no_std)))]
pub(super) struct WindowProduct {
    pub(super) app: std::sync::Arc<exact_core_engine::ExactApp>,
    admission: std::sync::Mutex<Option<(Option<i32>, AdmissionResult)>>,
}

#[cfg(all(exact_core_product, not(exact_core_no_std)))]
impl WindowProduct {
    pub(super) fn new(input: PlanInput) -> Self {
        Self {
            app: exact_core_engine::ExactApp::new(input),
            admission: Default::default(),
        }
    }

    // AppKit workers can open sibling windows concurrently. The archive fixes
    // the product, presenter and style column. Only UIKit's inset can vary.
    fn admitted(
        &self,
        inset: Option<i32>,
        inspect: impl FnOnce() -> AdmissionResult,
    ) -> AdmissionResult {
        let mut cached = self
            .admission
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        match &*cached {
            Some((first, result)) if *first == inset => result.clone(),
            Some(_) => {
                drop(cached);
                inspect()
            }
            None => {
                let result = inspect();
                *cached = Some((inset, result.clone()));
                result
            }
        }
    }

    pub(super) fn window(
        &self,
        id: u64,
        measure: impl Measurer,
        viewport: Viewport,
    ) -> Result<Interim, String> {
        product(
            self.app.plan_input(),
            id,
            measure,
            viewport,
            |input, links| self.admitted(links.uikit_row_inset, || Admission::new(input, links)),
        )
    }
}

#[cfg(all(test, exact_core_product, not(exact_core_no_std)))]
#[path = "window_admission_tests.rs"]
mod window_admission_tests;

fn product(
    plan: PlanInput,
    id: u64,
    measure: impl Measurer,
    viewport: Viewport,
    admit: impl FnOnce(PlanInput, exact_core_plan::Links) -> AdmissionResult,
) -> Result<Interim, String> {
    let links = LINKS.in_column(COLUMN);
    let host = HostInputs {
        viewport,
        platform: measure.for_plan(plan.plan()),
        column: COLUMN,
    };
    #[cfg(all(exact_grouped_rows, target_os = "ios"))]
    let (links, card_floor) = {
        let mut links = links;
        let mut card_floor = None;
        if cfg!(all(exact_core_product, not(exact_core_dynamic)))
            || exact_core_plan::presentation::has_grouped_rows(plan.plan())
        {
            unsafe extern "C" {
                fn exact_uikit_grouped_insets(row: *mut f32, floor: *mut f32) -> bool;
            }
            // The host resolves both immutable metrics before starting a layout worker.
            let (mut inset, mut floor) = (0., 0.);
            if unsafe { exact_uikit_grouped_insets(&mut inset, &mut floor) } {
                card_floor = Some(floor);
            }
            links.uikit_row_inset = Some(
                exact_core::layout_seam::point_units(inset)
                    .map_err(|_| "invalid UIKit grouped row inset")?,
            );
        }
        (links, card_floor)
    };
    #[cfg(exact_switch_control)]
    let switches = cfg!(all(exact_core_product, not(exact_core_dynamic)))
        || exact_core_plan::needs_switch(plan.plan());
    #[cfg(all(target_vendor = "apple", any(exact_root_settings, exact_core_dynamic)))]
    let settings = !cfg!(exact_core_dynamic) || plan.plan().root_settings_required();
    #[cfg(all(exact_core_product, not(exact_apple_world), exact_core_dynamic))]
    let row_pairs = crate::plan_has_list(plan.plan());
    #[cfg(all(exact_core_product, not(exact_apple_world), not(exact_core_dynamic)))]
    let row_pairs = const { LINKS.selection() & exact_core_plan::WINDOWS != 0 };
    #[cfg(all(feature = "tier2-text", exact_tier2_text))]
    let shared = plan.plan().clone();
    #[cfg(all(
        target_vendor = "apple",
        not(exact_core_no_std),
        any(test, exact_core_dynamic, exact_bundle_version)
    ))]
    let reads_version = exact_core_plan::host_facts::reads_bundle_version(plan.plan());
    let mut engine = Interim::product_with(plan, id, host, links, admit)?;
    #[cfg(all(
        target_vendor = "apple",
        not(exact_core_no_std),
        any(test, exact_core_dynamic, exact_bundle_version)
    ))]
    if reads_version {
        engine.set_delivery(bundle_delivery());
    }
    prepare_apple(&mut engine);
    #[cfg(all(exact_grouped_rows, target_os = "ios"))]
    if let Some(points) = card_floor {
        engine.set_grouped_card_floor(points)?;
    }
    #[cfg(exact_switch_control)]
    if switches {
        unsafe extern "C" {
            fn exact_uikit_switch_metrics(out: &mut Metrics);
        }
        let mut frame = Metrics::default();
        // Switch products construct sessions on the main actor. Only the size enters layout.
        unsafe { exact_uikit_switch_metrics(&mut frame) };
        engine.set_switch_size(frame.width, frame.height)?;
    }
    #[cfg(all(target_vendor = "apple", any(exact_root_settings, exact_core_dynamic)))]
    if settings {
        crate::settings::install(&mut engine);
    }
    #[cfg(all(exact_core_product, not(exact_apple_world)))]
    if row_pairs {
        engine.set_row_pairs(Some(crate::default_row_pairs()));
    }
    #[cfg(all(feature = "tier2-text", exact_tier2_text))]
    crate::tier2_text::install(&mut engine, &shared);
    Ok(engine)
}

/// The platform's plain measurer answering the core's styled request as the current
/// engine's plain constructors have it answered: the runs' text at the first run's size.
struct Plain(Box<dyn Platform>);
impl StyledPlatform for Plain {
    fn measure(&self, request: &Measurement<'_>) -> Metrics {
        let width = match request.width {
            AxisOffer::Definite(width) => width,
            AxisOffer::MinContent => 0.,
            AxisOffer::MaxContent => f32::INFINITY,
        };
        let size = request.runs[0].style.font_size;
        if let [run] = request.runs {
            return self.0.measure(&run.text, size, width);
        }
        let text: String = request
            .runs
            .iter()
            .map(|run| AsRef::<str>::as_ref(&run.text))
            .collect();
        self.0.measure(&text, size, width)
    }
}

pub(super) fn decode<const TABLES: u128>(
    bytes: &[u8],
    check_seek: bool,
) -> Result<exact_core_plan::PlanInput, String> {
    use exact_core_plan::PlanInput;
    let input = match crate::bundled_plan(bytes) {
        Some(bundle) => PlanInput::decode_mapped::<TABLES>(bundle),
        None => PlanInput::decode_product::<TABLES, { LINKS.paged_code() }>(bytes),
    }
    .map_err(|e| e.to_string())?;
    #[cfg(not(exact_core_no_std))]
    if check_seek && exact_core_plan::list_seek_required(input.plan()) {
        return Err("missing links: seek; supply these capability links".into());
    }
    #[cfg(exact_core_no_std)]
    let _ = check_seek;
    Ok(input)
}

/// A worker constructs its engine asynchronously. Canvas construction also starts a drawer.
/// Inspect the staged plan with the engine's links before either can start.
///
/// # Safety
/// The two inputs are readable for their given lengths and the output can hold `capacity` bytes.
#[cfg(exact_delivery_check)]
#[no_mangle]
pub unsafe extern "C" fn exact_apple_check_update(
    bytes: *const u8,
    len: usize,
    kinds: *const u8,
    count: usize,
    output: *mut u8,
    capacity: usize,
) -> usize {
    let inspect = || -> Result<(), String> {
        if len == 0 {
            return Err("empty update plan".into());
        }
        let bytes = core::slice::from_raw_parts(bytes, len);
        let input = decode::<INSPECTION_TABLES>(bytes, false)?;
        let admitted = Admission::new(input, LINKS.in_column(COLUMN))?;
        // A canvas uses the same archive for every plan. Its Swift host selects the views.
        if count != 0 {
            let own = core::slice::from_raw_parts(kinds, count);
            for kind in exact_core_plan::kinds(admitted.plan(), admitted.used()) {
                if !own
                    .split(|&b| b == b' ')
                    .any(|name| name == kind.as_bytes())
                {
                    return Err(alloc::format!(
                        "missing {kind}. Rebuild the app with this control."
                    ));
                }
            }
        }
        Ok(())
    };
    let Err(reason) = inspect() else { return 0 };
    let len = reason.len().min(capacity);
    core::ptr::copy_nonoverlapping(reason.as_ptr(), output, len);
    len
}

/// Check the reader installed with this binary before accepting a staged plan.
/// The workspace test ID and column IDs cannot contain NUL.
///
/// # Safety
/// Both buffers must remain readable for the duration of the call.
#[cfg(any(test, exact_mac_table))]
#[no_mangle]
pub unsafe extern "C" fn exact_mac_table_matches(
    bytes: *const u8,
    len: usize,
    identifiers: *const u8,
    count: usize,
    activation: bool,
    type_select: bool,
) -> bool {
    use exact_core_plan::{native_tables::workspace_table, node_bindings, BindingKey};
    let bytes = core::slice::from_raw_parts(bytes, len);
    crate::let_or_return!(Ok(input) = decode::<INSPECTION_TABLES>(bytes, false) => false);
    let plan = input.plan();
    let mut ids = core::slice::from_raw_parts(identifiers, count).split(|&b| b == 0);
    let name = ids.next().unwrap();
    let mut tables = plan.nodes.iter().enumerate().filter(|(_, node)| {
        node_bindings(plan, node)
            .find(|b| b.is_prop(exact_schema::PropId::TestId))
            .and_then(|b| b.direct_text(plan))
            .is_some_and(|s| s.as_bytes() == name)
    });
    crate::let_or_return!(Some((i, _)) = tables.next() => false);
    tables.next().is_none()
        && workspace_table(plan, exact_plan::NodesId(i as u32)).is_ok_and(|table| {
            table.unsupported_double_click(plan, activation).is_none()
                && table.unsupported_type_select(plan, type_select).is_none()
                && table.columns.iter().map(|s| s.as_bytes()).eq(ids)
        })
}

pub(super) const INSPECTION_TABLES: u128 = LINKS.inspection_tables::<{ LINKS.selection() }>();

// Styled sessions inspect run tables even in a fixed product. Only styled
// AppKit list windows cache CoreText answers for the loaded plan.
pub(super) trait Measurer {
    fn load(bytes: &[u8], check_seek: bool) -> Result<exact_core_plan::PlanInput, String> {
        decode::<INSPECTION_TABLES>(bytes, check_seek)
    }
    fn for_plan(self, plan: &exact_plan::Plan) -> Box<dyn StyledPlatform>;
}

impl Measurer for Box<dyn Platform> {
    #[cfg(not(exact_core_dynamic))]
    fn load(bytes: &[u8], check_seek: bool) -> Result<exact_core_plan::PlanInput, String> {
        decode::<{ LINKS.admitted_tables_mask() }>(bytes, check_seek)
    }

    fn for_plan(self, _: &exact_plan::Plan) -> Box<dyn StyledPlatform> {
        Box::new(Plain(self))
    }
}

#[cfg(not(exact_core_no_std))]
impl Measurer for Box<dyn StyledPlatform> {
    fn for_plan(self, _plan: &exact_plan::Plan) -> Box<dyn StyledPlatform> {
        #[cfg(exact_host_appkit)]
        return mac_text::for_plan(self, _plan);
        #[cfg(not(exact_host_appkit))]
        self
    }
}

pub(super) fn engine<M: Measurer>(
    bytes: &[u8],
    id: u64,
    measure: M,
    viewport: Viewport,
    check_seek: bool,
) -> Result<Interim, String> {
    product(
        M::load(bytes, check_seek)?,
        id,
        measure,
        viewport,
        Admission::new,
    )
}

pub const ROUTES_LINKED: bool = exact_core_engine::routes(&LINKS);

/// Fixed products share the session's plan validator with preload.
pub const LAUNCH_TABLES: u128 = launch_tables(&LINKS);

const fn launch_tables(links: &exact_core_plan::Links) -> u128 {
    if links.product.is_some() {
        links.admitted_tables_mask()
    } else {
        exact_plan::table_id::ALL_MASK
    }
}

#[cfg(all(test, not(exact_core_product)))]
#[test]
fn launch_tables_follow_the_product() {
    use exact_core_plan::{Decoder, Links, Product, TEXT_ROOT};
    use exact_plan::table_id::ALL_MASK;

    let fixed = Links {
        product: Some(&Product {
            flex: false,
            grid: false,
            buttons: false,
            bound_edges: &[],
        }),
        property_mask: TEXT_ROOT,
        decoder: Decoder::new(TEXT_ROOT, false),
        ..LINKS
    };
    assert_ne!(fixed.admitted_tables_mask(), ALL_MASK);
    assert_eq!(launch_tables(&fixed), fixed.admitted_tables_mask());
    assert_eq!(LAUNCH_TABLES, ALL_MASK);
}

#[cfg(exact_host_appkit)]
pub const PAGE_LINKED: bool = match LINKS.data {
    Some(data) => data.reads_page(),
    None => false,
};

#[cfg(any(exact_wall_clock, all(test, unix)))]
#[path = "utc_offset.rs"]
mod local;

#[cfg(any(exact_wall_clock, all(test, unix)))]
pub fn wall_clock(
    facts: &mut exact_core_plan::host_facts::HostFacts,
) -> Result<(f64, f64), &'static str> {
    let mut now = core::mem::MaybeUninit::<libc::timespec>::uninit();
    // SAFETY: clock_gettime initializes the local record on success.
    let now = unsafe {
        if libc::clock_gettime(libc::CLOCK_REALTIME, now.as_mut_ptr()) != 0 {
            return Err("the system date is unavailable");
        }
        now.assume_init()
    };
    let seconds =
        u64::try_from(now.tv_sec).map_err(|_| "the system date precedes the Unix epoch")?;
    let epoch = seconds as f64 * 1_000. + now.tv_nsec as f64 / 1_000_000.;
    let offset = local::utc_offset(seconds)?;
    #[cfg(target_vendor = "apple")]
    {
        let (zone, locale) = clock_place::device();
        clock_place::apply(facts, (&zone, &locale, clock_place::first_weekday()));
        if facts.seed == 0. {
            // SAFETY: arc4random has no preconditions.
            facts.seed = unsafe { libc::arc4random() }.into();
        }
    }
    #[cfg(not(target_vendor = "apple"))]
    let _ = facts;
    Ok((epoch, offset))
}

#[cfg(any(
    all(exact_wall_clock, target_vendor = "apple"),
    all(target_vendor = "apple", not(exact_core_product)),
    all(test, unix)
))]
#[path = "clock_place.rs"]
pub(super) mod clock_place;

#[cfg(all(
    target_vendor = "apple",
    not(exact_core_no_std),
    any(test, exact_core_dynamic, exact_bundle_version)
))]
pub fn bundle_delivery() -> exact_core_plan::host_facts::DeliveryFacts {
    let mut delivery = Default::default();
    let info = core_foundation::bundle::CFBundle::main_bundle().info_dictionary();
    set_bundle_version(&mut delivery, &info);
    delivery
}

#[cfg(all(
    target_vendor = "apple",
    not(exact_core_no_std),
    any(test, exact_core_dynamic, exact_bundle_version)
))]
fn set_bundle_version(
    delivery: &mut exact_core_plan::host_facts::DeliveryFacts,
    info: &core_foundation::dictionary::CFDictionary<
        core_foundation::string::CFString,
        core_foundation::base::CFType,
    >,
) {
    use core_foundation::string::CFString;
    let read = |key: &str| {
        info.find(CFString::new(key))
            .and_then(|value| value.downcast::<CFString>())
            .map(|text| text.to_string())
            .unwrap_or_default()
    };
    delivery.version = read("CFBundleShortVersionString");
    delivery.build_number = read("CFBundleVersion");
}

/// Both the session and collection hosts install button metrics before the first layout.
pub fn prepare_buttons(engine: &mut Interim) {
    engine.set_native_button_sizing(true);
    #[cfg(all(target_os = "ios", exact_button_subtitles))]
    {
        unsafe extern "C" {
            fn exact_uikit_scales_small_subtitles() -> bool;
        }
        // Only the runtime's choice of text style crosses to the layout worker.
        engine.set_small_subtitle_scaling(unsafe { exact_uikit_scales_small_subtitles() });
    }
}

fn prepare_apple(engine: &mut Interim) {
    #[cfg(any(exact_wall_clock, all(test, unix)))]
    engine.set_wall_clock(wall_clock);
    prepare_buttons(engine);
    #[cfg(all(target_os = "ios", not(exact_no_system_spacing)))]
    engine.set_display_scale(crate::display::scale());
    // A newly constructed window is not key yet. Seed before the first open, including
    // secondary windows that run their launch actions inside the constructor.
    #[cfg(exact_host_appkit)]
    if PAGE_LINKED {
        engine.set_window_focus(false);
    }
}

/// # Safety
/// The caller exclusively owns this live standalone session for the turn.
#[cfg(any(exact_wall_clock, all(test, unix)))]
#[no_mangle]
pub unsafe extern "C" fn exact_session_refresh_wall_clock(raw: *mut core::ffi::c_void) -> bool {
    let session = &mut *raw.cast::<crate::Session>();
    let settle = session.settler();
    let result = session.engine().and_then(|loaded| {
        loaded.engine.refresh_wall_clock()?;
        settle(loaded);
        Ok(())
    });
    session.record(result)
}

#[cfg(all(test, target_vendor = "apple", not(exact_core_no_std)))]
#[path = "bundle_version_tests.rs"]
mod bundle_version_tests;

#[cfg(all(any(exact_app_intents, test), not(exact_apple_canvas)))]
#[path = "tool_arguments.rs"]
mod tool_arguments;

#[cfg(all(any(exact_app_intents, test), not(exact_apple_canvas)))]
#[derive(Debug, PartialEq)]
#[repr(u8)]
pub enum ToolStatus {
    Invalid = 0,
    Accepted = 1,
    MissingEntity = 2,
}

/// # Safety
/// The session owner lends the session exclusively, a readable argument buffer and writable result and failure outputs.
#[cfg(all(any(exact_app_intents, test), not(exact_apple_canvas)))]
#[no_mangle]
pub unsafe extern "C" fn exact_session_tool(
    raw: *mut crate::Session,
    action: u32,
    result: u32,
    fails: u32,
    bytes: *const u8,
    len: usize,
    answer: *mut f64,
    failed: *mut bool,
) -> ToolStatus {
    let mut missing = false;
    let session = &mut *raw;
    let mut call = || {
        if bytes.is_null() || len == 0 {
            return Err(String::from("App Intent arguments are missing"));
        }
        let input = core::slice::from_raw_parts(bytes, len);
        let settle = session.settler();
        let loaded = session.engine()?;
        let value = loaded.engine.local_tool(
            action,
            (result != u32::MAX).then_some(result),
            (fails != u32::MAX).then_some(fails),
            |engine| tool_arguments::read(engine, input, &mut missing),
        );
        settle(loaded);
        (*answer, *failed) =
            value.ok_or_else(|| String::from("App Intent could not read the tool outcome"))?;
        Ok(())
    };
    let result = call();
    if session.record(result) {
        ToolStatus::Accepted
    } else if missing {
        ToolStatus::MissingEntity
    } else {
        ToolStatus::Invalid
    }
}

//! Link the compiled app with its archives, sign it for the simulator and finish its bundle.
use super::*;

pub(super) fn dsym_path(executable: &Path) -> PathBuf {
    let mut path = executable.as_os_str().to_os_string();
    path.push(".dSYM");
    PathBuf::from(path)
}

/// A development build of any app keeps the empty `syncListSelection`.
pub(super) const SELECTION_GESTURE: &str = "SelectionPan";

pub(super) fn check_image_roots(
    hooks: &swift_hooks::SwiftHooks,
    index: &selection::SymbolIndex<'_>,
) -> Result<()> {
    if hooks.images || hooks.vectors {
        return Ok(());
    }
    let mut image_roots = index.image_roots();
    if hooks.source_pictures {
        image_roots.retain(|root| *root != "ImagePixels");
    }
    reject_if!(!image_roots.is_empty() =>
        "an app without images reaches {image_roots:?}; select the image catalogue and Swift sources by use");
    Ok(())
}

pub(super) fn link_and_finalize(
    ctx: &SwiftLinkInputs<'_>,
    package_build: &native_views::local::Build<'_>,
    names: &publication::ProductNames,
    mut args: Vec<String>,
    action: BuildAction<'_>,
    incremental: Option<std::ops::Range<usize>>,
    exported_hooks: &[String],
) -> Result<Option<Product>> {
    let Options {
        simulator,
        development,
        reference,
    } = ctx.options;
    let mut delivery_links = None;
    if let Some(canvas) = ctx.canvas_product {
        args.push(canvas.archive.display().to_string());
    } else if ctx.resident.is_some() {
        let BuildAction::RecordSwift {
            archive: Some(archive),
            ..
        } = &action
        else {
            return Err(
                "resident link needs its private archive; prepare the resident host".into(),
            );
        };
        args.push(archive.display().to_string());
    } else if !reference {
        let target = catalogue::target(simulator);
        let (catalogue, piece) = (ctx.catalogue, ctx.piece);
        let archive = if let Some(session) = ctx.session_archive {
            session.build(target, catalogue, piece)?
        } else if let Some(origin) = ctx.origin {
            reject_if!(!ctx.app_worlds.is_empty() =>
                "worlds cannot combine with an origin archive");
            let archive = origin_product::product_archive(
                ctx.out,
                target,
                catalogue,
                piece,
                (ctx.probe.is_some(), origin, &ctx.hooks),
                ctx.delivery_json.is_some(),
                development,
            )?;
            origin_product::link(&mut args, ctx.bundle, origin)?;
            archive
        } else {
            delivery_links = ctx.own.delivery.as_ref();
            ctx.own.archive(
                ctx.out,
                ctx.options,
                ctx.archive_root,
                (catalogue, target, piece),
                ctx.own.config.clipboard_writer
                    || ctx.hooks.test_identifiers
                    || ctx.hooks.text_styles
                    || ctx.hooks.window_host,
            )?
        };
        if let BuildAction::ModuleHost(dir, _) = action {
            module_pack::export(ctx.out, &archive, dir)?;
            return Ok(None);
        }
        reject_if!(!archive.is_file() =>
            Failure::environment(format!("missing archive for {target}; run exact-apple-tool prebuild {}", ctx.platform)));
        args.push(archive.display().to_string());
        if ctx.unused {
            args.extend(
                [
                    transport::archive(ctx.out, ctx.sdk, ctx.triple, development)?,
                    archive.with_file_name("libexact_apple_transport.a"),
                ]
                .iter()
                .map(|p| p.display().to_string()),
            );
        }
    }
    // The deferred registry entry is private to standalone app construction.
    let exports_restricted =
        !development && restrict_ios_exports(&ctx.own.packages, !ctx.app_worlds.is_empty());
    if !reference && ctx.resident.is_none() && !exports_restricted {
        args.extend(swift_args(
            "-Xlinker",
            ["-unexported_symbol", "_exact_links_create_deferred"],
        ));
    }
    args.extend(frameworks(
        ctx.hooks.video || ctx.own.config.playback.audio,
        ctx.hooks.custom_fonts && !ctx.own.is_tier2(),
    ));
    ctx.own
        .link_frameworks(ctx.canvas_product.is_some(), !reference, &mut args);
    delivery::link(&mut args, ctx.delivery_json.is_some(), simulator)?;
    account_origin::link(&mut args, ctx.auth.is_some(), ctx.origin, simulator)?;
    let entitlements = ctx.own.packages.ios_entitlements(
        ctx.manifest,
        ctx.identifier,
        if simulator {
            exact_apple_stamp::SdkTarget::Simulator
        } else {
            exact_apple_stamp::SdkTarget::Device
        },
        development,
        // Kept secrets live in the app's private Keychain group, as account records do.
        ctx.origin.is_some_and(|origin| origin.account.is_some())
            || ctx.own.config.app_secrets
            || (ctx.own.config.queries.as_deref()).is_some_and(queries::Selection::keeps_secrets),
    );
    let sections = entitle_simulator(&mut args, ctx.bundle, simulator, &entitlements)?;
    if let Some(archive) = &ctx.world_archive {
        world::link(archive, &mut args);
    }
    if let Some(object) = &ctx.uniform {
        args.push(object.display().to_string());
        let frameworks = ["Metal", "MetalPerformanceShaders", "Accelerate"];
        args.extend(swift_args("-framework", frameworks));
    }
    sdui::link_if_selected(&root(), ctx.hooks.sdui, simulator, ctx.out, &mut args)?;
    args.push("-liconv".into());
    // LLP 1177.013: re-read on a new OS/device; withdraw below 15 ms paired saving,
    // above 5% unexplained first-commit image growth, or on changed byte/memory cost.
    // Other Apple platforms get no argument: the reading is an iPhone's.
    // Simulator dyld_sim lacks the hardware shared-cache layout LLP 1177.013 measured and
    // spends ~1.3-1.9s walking SafariServices' transitive closure on every launch (P9).
    if !simulator && ctx.launch_link {
        args.extend(swift_args(
            "-Xlinker",
            ["-needed_framework", "SafariServices"],
        ));
    }
    if simulator && ctx.hooks.window_host && ctx.hooks.field && ctx.resident.is_none() {
        // The simulator field observer needs a generic stub for its optional delegate call.
        // Small selector stubs share that stub's binding.
        args.extend(strings(&["-Xlinker", "-objc_stubs_small"]));
    }
    let symbols_out = device_symbols(&mut args, ctx.options);
    // The linker's default UUID hashes the output, so it keeps the bytes reproducible;
    // dyld refuses to launch an executable without LC_UUID, on a phone and in the simulator.
    let staged_order_file =
        crate::order_file::append_link_tail(ctx.out, ctx.executable, &mut args)?;
    #[cfg(test)]
    if let BuildAction::OriginLinkSeed { edit, .. } = &action {
        edit(&mut args)?;
    }
    if let Some(sources) = incremental {
        let dir = ctx.jobs.map_or(ctx.out, |jobs| jobs.remap(&mut args));
        incremental_jobs(dir, ctx.out, sources, &mut args)?;
    }
    world::link_swift_product(
        &mut args,
        ctx.swift_cache_root,
        ctx.executable,
        !ctx.app_worlds.is_empty(),
    )
    .map_err(|error| match ctx.jobs {
        Some(jobs) => diagnostic(jobs, error),
        None => error,
    })?;
    sections.remove()?;
    if let Some(path) = symbols_out {
        save_dsym(ctx.executable, &path)?;
    }
    if let Some(staged) = staged_order_file {
        staged.verify_link_map(&ctx.out.join("link.map"))?;
    }
    if let BuildAction::RecordSwift { selection, .. } = action {
        *selection = prebuilt::swift_flag_selection(&args);
    }
    let symbols = run(
        "xcrun",
        &["nm".into(), ctx.executable.display().to_string()],
    )?;
    fs::write(ctx.out.join("symbols.txt"), &symbols)?;
    let binary = fs::read(ctx.executable)?;
    let index = selection::SymbolIndex::parse(&symbols)?;
    check_image_roots(&ctx.hooks, &index)?;
    let hooks = &ctx.hooks;
    macro_rules! check_hosts {
        ($($selected:expr, $feature:literal, $source:literal => [$($root:expr),+];)+) => {
            $(
                if !$selected {
                    let roots = index.matching(&[$($root),+]);
                    reject_if!(!roots.is_empty() =>
                        "an app without {} reaches {roots:?}; select {} only by use", $feature, $source);
                }
            )+
        };
    }
    // Use only Exact's own symbols here. App modules may use any system class or function.
    check_hosts! {
        ctx.own.tools.is_some(), "intents.tools", "Tool.swift" => ["ExactTool_", "exact_session_tool"];
        ctx.own.activity_presses, "`press` in live_activities", "Press.swift and ActivityPress.swift" => ["ExactActivityPress", "pressActivity"];
        ctx.own.placed_widgets.is_some(), "placedWidgets", "Placed.swift" => ["PlacedWidgets"];
        ctx.own.config.geometry_observers, "resize, intersect or truncationchange", "GeometryObservers.swift" => ["GeometryObservers"];
        ctx.manifest.json.get("controls").is_some(), "controls", "RecordingIntent.swift" => ["RecordAudio", "RecordingAttributes"];
        ctx.manifest.json.get("share_target").is_some(), "share_target", "the sources in apple/share" => ["ShareInbox", "receiveSharedText", "AccountShare"];
        hooks.shortcuts && hooks.pad_buttons, "a controller button in `aria-keyshortcuts`", "PadKeys.swift" => ["PadKeys"];
        ctx.own.packages.push_notifications(), "`subscribePush`", "PushPresentation.swift" => ["PushLocation", "quietPush"];
        ctx.manifest.json.get("notification_actions").is_some(), "notification_actions", "PushAnswer.swift and apple/share/Send.swift" => ["PushAnswer", "SealedRequest"];
        ctx.own.packages.reminder_paths, "`tapUrl` or `subscribePush`", "ReminderTap.swift" => ["ReminderTap"];
        hooks.icon_rows, "a row in the menu of the app's icon", "IconMenu.swift" => ["IconMenu"];
        ctx.manifest.frame_health_core(), "frame_health", "FrameHealth.swift" => ["FrameHealthTap"];
        hooks.select_control, "<select>", "Select.swift" => ["SceneSelect"];
        hooks.select_wheel, "a wheel select", "WheelSelect.swift" => ["WheelSelect"];
        hooks.select_push, "a `select` with a pushed list", "NavigationPicker.swift" => ["NavigationPicker"];
        hooks.slider, "a range control", "Slider.swift" => ["SceneSlider"];
        hooks.stepper, "a stepper", "Stepper.swift" => ["SceneStepper"];
        hooks.color_well, "color inputs", "ColorWell.swift" => ["SceneColorWell"];
        hooks.field_decorations, "field decorations", "DecoratedTextArea.swift, DecoratedField.swift and FieldSpans.swift" => ["DecoratedTextArea", "fieldSpans", "applyDecorations", "FieldPaintCompletion", "ExactSceneFieldSpan", "ExactSceneFieldDecorations"];
        !ctx.own.config.event_streams.is_empty(), "event_streams", "EventStreams.swift" => ["EventStreams"];
        super::super::streams::sockets(&ctx.own.config.event_streams), "a WebSocket source", "SocketStream.swift" => ["SocketStream"];
        ctx.own.config.inline_atoms, "atom faces", "AtomText.swift and AtomCopy.swift" => ["AtomPill"];
        hooks.switch_control, "a switch", "Switch.swift and SwitchSurround.swift" => ["SceneSwitch", "SwitchSurround", "SwitchHolder"];
        hooks.file_drops, "file drop targets", "FileDrop.swift" => ["FileDrop"];
        hooks.file_picker, "file inputs", "FilePicker.swift" => ["SceneFilePicker"];
        hooks.paste, "`paste` handlers", "PasteReport.swift" => ["FieldPastes", "PasteOrder"];
        hooks.date_picker.day, "date inputs", "DatePicker.swift" => ["SceneDatePicker"];
        hooks.date_picker.multiple, "multiple dates", "MultipleDates.swift" => ["SceneMultipleDates"];
        hooks.date_suggestions, "date suggestions", "DateSuggestions.swift" => ["DateSuggestions"];
        hooks.date_picker.wall_time(), "time inputs", "TimePicker.swift" => ["SceneTimePicker"];
        hooks.date_picker.date_time, "date and time inputs", "DateTimePicker.swift" => ["SceneDateTimePicker"];
        hooks.video, "video", "VideoView.swift" => ["SceneVideoView"];
        hooks.images || hooks.video || ctx.own.config.playback.audio || ctx.own.packages.picked_files || hooks.app_upload || hooks.app_download || hooks.drag_files, "images, video, audio, app files in requests or temporary file grants", "ExactAppFiles.swift" => ["ExactAppFiles"];
        hooks.app_http && !hooks.background_tasks.is_empty(), "background_tasks and `exact:http`", "WakeHTTP.swift" => ["WakeHTTP", "exact_wake_http_install", "exact_wake_http_cancel", "exact_wake_http_free"];
        hooks.app_upload, "an uploaded app file", "HttpUpload.swift" => ["HttpUpload"];
        hooks.app_download, "a reply saved to an app file", "HttpDownload.swift" => ["exact_http_download_install"];
        hooks.app_socket, "a WebSocket in `dataActor`", "ActorSocket.swift" => ["ActorSocket", "exact_actor_socket_install"];
        hooks.reader.is_some(), "an iframe", "ExactWebView.swift and ReaderHost.swift" => ["ExactWebViewReader", "syncReaderFace"];
        hooks.native_views, "native views", "NativeViewHost.swift" => ["NativeViewHost", "SceneNativeViewContainer"];
        hooks.material, "glass/materials", "GlassHost.swift" => ["GlassHost"];
        hooks.progressive_blur, "a progressive blur", "ProgressiveBlur.swift" => ["ProgressiveBlur"];
        hooks.box_shadow, "shadows", "BoxShadowHost.swift" => ["BoxShadowHost"];
        hooks.alpha_shadow, "alpha shadows", "AlphaShadows.swift" => ["alphaShadow", "AlphaShadow.update"];
        hooks.transform, "box transforms", "TransformHost.swift" => ["TransformHost"];
        hooks.scroll_edge, "scroll-edge effects", "ScrollEdgeHost.swift" => ["ScrollEdgeHost"];
        ctx.own.config.list_selection, "list selection", "ListSelection.swift" => [SELECTION_GESTURE];
        hooks.refresh, "pull-to-refresh", "RefreshHost.swift" => ["RefreshHost"];
        hooks.motion, "press feedback or keyframe animations", "MotionHost.swift, MotionKeyframes.swift, and MotionWire.swift" => ["MotionHost", "MotionPose", "MotionWire"];
        hooks.native_tab_bar, "native tab bar", "TabBarHost.swift" => ["TabBarHost"];
        hooks.custom_fonts, "custom fonts", "FontsHost.swift" => ["CustomFontsHost"];
        ctx.keyboard_host, "keyboard resize", "KeyboardHost.swift" => ["KeyboardHost"];
        ctx.hooks.image_events.any(), "<image load=...>", "ImageLoad.swift" => ["ImageLoadHost"];
    }
    reject_if!(symbols.contains("SceneAudioView") != ctx.own.config.playback.audio =>
        "SceneAudioView must link exactly when the plan declares audio");
    let sites_symbol = sites_symbol(ctx.origin, ctx.selected_inputs, ctx.hooks.worker_engine);
    publication::verify_executable_markers(
        &index,
        &binary,
        publication::MarkerExpectations {
            flavor: ctx.flavor,
            platform: ctx.platform,
            development,
            reference,
            resident: ctx.resident.is_some(),
            launch_marks: ctx.launch_marks,
            notes_checks: ctx.hooks.notes_acceptance,
            observed: ctx.observed,
            own_observed: ctx.own.observed,
            admits_canvas: !reference
                && (ctx.canvas_product.is_some() || !ctx.app_worlds.is_empty()),
            sites_symbol: sites_symbol.as_str(),
        },
    )?;
    let mut opts = publication::plist_options(
        ctx.identifier,
        &names.product,
        !ctx.app_worlds.is_empty() || ctx.hooks.frame_timers,
        ctx.multiple_scenes,
        ctx.hooks.app_fonts.clone(),
        ctx.manifest,
    )?
    .with_handoff(ctx.manifest, ctx.hooks.handoff)
    .map_err(|error| Failure::check(error.message))?
    .with_languages(ctx.app_dir, ctx.manifest)
    .map_err(|error| Failure::check(error.message))?;
    names.apply(&mut opts);
    opts.app_accent = ctx.hooks.app_accent;
    opts.accent_follows_dial = ctx.hooks.accent_follows_dial;
    if let Some((version, build)) = &ctx.versions {
        opts.short_version.clone_from(version);
        opts.build_version.clone_from(build);
    }
    opts.minimum_os = ctx.minimum_os.to_owned();
    ctx.own.apply_plist(&mut opts);
    widgets::package(ctx, &mut opts, &entitlements)?;
    widgets::shortcuts(
        &ctx.own.packages,
        package_build,
        ctx.minimum_os,
        ctx.executable,
    )?;
    // The store archive compiles its own --icon before copying the linked files.
    let archive_icon =
        !simulator && std::env::var("EXACT_DEVICE_ICON_OWNER").as_deref() == Ok("xcode");
    if !ctx.shared_host {
        module_pack::compile_icon(
            ctx.manifest,
            ctx.app_dir,
            package_build.sdk_name,
            package_build.resources,
            &mut opts,
            archive_icon,
        )?;
    }
    let plist = ctx
        .own
        .named(exact_apple_stamp::plist::render_info_plist(&opts));
    if ctx.manifest.json.get("share_target").is_some() {
        share_target::package(ctx, &opts, &entitlements)?;
    }
    watch::package(ctx, &opts)?;
    let product = publication::finalize_bundle(
        ctx.out,
        ctx.bundle.to_path_buf(),
        ctx.executable.to_path_buf(),
        ctx.identifier.to_owned(),
        &plist,
        (!simulator).then(|| {
            let reads = ctx
                .share_code
                .is_some_and(share_target::ShareCode::reads_secrets);
            (entitlements, ctx.manifest, reads)
        }),
        exported_hooks,
    )?;
    delivery::record_links(&product, ctx.delivery_json, delivery_links)?;
    Ok(Some(product))
}

const KEYCHAIN_ENTITLEMENT_FILES: [&str; 2] =
    ["Keychain.entitlements", "Keychain.entitlements.der"];

/// Temporary Simulator entitlement files written beside a bundle during linking.
#[must_use]
pub(in crate::build) struct SimulatorEntitlements {
    dir: Option<PathBuf>,
}

impl SimulatorEntitlements {
    /// Remove the temporary entitlement files after linking succeeds.
    pub(in crate::build) fn remove(mut self) -> Result<()> {
        if let Some(dir) = self.dir.take() {
            for file in KEYCHAIN_ENTITLEMENT_FILES {
                let path = dir.join(file);
                fs::remove_file(&path).map_err(|e| format!("{}: {e}", path.display()))?;
            }
        }
        Ok(())
    }
}

impl Drop for SimulatorEntitlements {
    fn drop(&mut self) {
        if let Some(dir) = self.dir.take() {
            for file in KEYCHAIN_ENTITLEMENT_FILES {
                let _ = fs::remove_file(dir.join(file));
            }
        }
    }
}

/// Link `args` as an app extension. Its process has to start in Foundation: without that
/// entry point iOS ends a widget extension before it names its widgets.
pub(in crate::build) fn link_extension(
    args: &mut Vec<String>,
    bundle: &Path,
    simulator: bool,
    entitlements: &exact_apple_stamp::plist::Entitlements,
) -> Result<SimulatorEntitlements> {
    args.extend(strings(&[
        "-application-extension",
        "-emit-executable",
        "-Xlinker",
        "-e",
        "-Xlinker",
        "_NSExtensionMain",
    ]));
    entitle_simulator(args, bundle, simulator, entitlements)
}

pub(in crate::build) fn entitle_simulator(
    args: &mut Vec<String>,
    bundle: &Path,
    simulator: bool,
    entitlements: &exact_apple_stamp::plist::Entitlements,
) -> Result<SimulatorEntitlements> {
    if simulator
        && (!entitlements.keychain_access_groups.is_empty()
            || !entitlements.associated_domains.is_empty()
            || entitlements.aps_environment.is_some()
            || !entitlements.application_groups.is_empty()
            || entitlements
                .devices
                .contains_key("com.apple.developer.healthkit")
            || entitlements.mail_client)
    {
        account_origin::entitle(args, bundle, entitlements)?;
        let dir = bundle
            .parent()
            .ok_or("the bundle has no product directory")?
            .to_path_buf();
        return Ok(SimulatorEntitlements { dir: Some(dir) });
    }
    Ok(SimulatorEntitlements { dir: None })
}

use super::{host_command_wire, HostCommand};

#[test]
fn fixed_width_commands_keep_each_argument_with_its_command() {
    use exact_core_engine::TicketTarget;
    let [x, y] = [23.5, -0.25].map(f32::to_bits);
    let commands = [
        #[cfg(exact_motion_results)]
        HostCommand::AwaitMotion(17, 24),
        HostCommand::Focus(9),
        HostCommand::ShowPicker {
            id: 23,
            opener: [12, 4],
            file_only: false,
        },
        HostCommand::ShareTicket(0x1_0000_0002),
        HostCommand::Share(None),
        HostCommand::Share(Some(Box::new(exact_core_engine::ShareRequest {
            origin: None,
            title: String::new(),
            text: "X".into(),
            url: None,
            pictures: Vec::new(),
            html: "é".into(),
            preview: Some(6),
        }))),
        HostCommand::RevealInsets(7, [1, 2, 3, 4]),
        HostCommand::FlashScrollIndicators(17),
        HostCommand::ScrollBy(u32::MAX, [x, y]),
        HostCommand::SetPageZoom(1.1_f64.to_bits()),
        HostCommand::SeekMedia(8, 1.1_f64.to_bits()),
        HostCommand::Fullscreen(true),
        HostCommand::Fullscreen(false),
        HostCommand::FloatVideo(Some(8)),
        HostCommand::FloatVideo(None),
        HostCommand::Blur,
        HostCommand::BlurBeforeModal(14),
        HostCommand::RevealTicket(5, TicketTarget::Shown),
        HostCommand::RevealTicket(6, TicketTarget::Missing),
    ];
    let wire: Vec<_> = commands.into_iter().flat_map(host_command_wire).collect();
    let expected = [
        #[cfg(exact_motion_results)]
        (112, 17),
        #[cfg(exact_motion_results)]
        (113, 24),
        (2, 9),
        (107, 23),
        (108, 12),
        (109, 4),
        (110, 2),
        (111, 1),
        (15, 0),
        (53, 0),
        (12, b'X' as u32),
        (83, 0xe9),
        (105, 6),
        (15, 1),
        (48, 7),
        (49, 1),
        (50, 2),
        (51, 3),
        (52, 4),
        (106, 17),
        (54, u32::MAX),
        (55, x),
        (56, y),
        (74, 0x9999_999a),
        (75, 0x3ff1_9999),
        (80, 8),
        (81, 0x9999_999a),
        (82, 0x3ff1_9999),
        (8, 1),
        (8, 0),
        (84, 8),
        (85, 0),
        (3, 0),
        (3, 14),
        (100, 5),
        (101, 6),
    ];
    assert_eq!(wire, expected);
    let mut uses = std::collections::BTreeMap::new();
    for kind in kinds_in_source() {
        *uses.entry(kind).or_insert(0) += 1;
    }
    for (kind, _) in wire {
        assert!(uses.contains_key(&kind), "{kind} was not read");
    }
    // The worker's two dialog words share 0, the two blurs 3 and the three ends of a share 15.
    // A Markdown command is a replacement, 61 to 65, without a range.
    uses.retain(|_, times| *times > 1);
    let shared = [(0, 2), (3, 2), (15, 3), (61, 2), (64, 2), (65, 2)];
    assert_eq!(uses, shared.into(), "a kind has two meanings");
}

/// Every use of a kind by either host. A build holds the commands of one host only, so they are
/// read where the source names them: `(84, node)`, or all three of `fixed(80..=82, node, …)`.
fn kinds_in_source() -> Vec<u32> {
    fn between<'a>(source: &'a str, start: &str, end: &str) -> &'a str {
        let (_, body) = source.split_once(start).expect(start);
        body.split_once(end).expect(end).0
    }
    let kinds = |arm: &str| -> Vec<u32> {
        let calls = arm.split('(').filter_map(|call| {
            let call = call.trim_start();
            let call = call.strip_prefix("&mut parts, ").unwrap_or(call);
            let call = call.strip_prefix("ctx, ").unwrap_or(call);
            let named = call.split_once(',')?.0;
            let (first, last) = named.split_once("..=").unwrap_or((named, named));
            Some(first.parse().ok()?..=last.parse().ok()?)
        });
        calls.flatten().collect()
    };
    let window = between(
        include_str!("../window.rs"),
        "let first = match command {",
        "core::iter::once(first)",
    );
    let worker = between(
        include_str!("../../inputs/worker_mac.rs"),
        "for update in updates {",
        "unsafe fn",
    );
    let mut found = kinds(include_str!("share.rs"));
    found.extend(kinds(between(
        include_str!("../window.rs"),
        "let encode_url =",
        "let first = match command {",
    )));
    for (source, arm) in [
        (window, "\n        HostCommand::"),
        (worker, "\n                WindowUpdate::"),
    ] {
        for arm in source.split(arm).skip(1) {
            let kinds = kinds(arm);
            // Delegated commands and revision policy have no wire tags of their own.
            let passes = arm.contains("share::encode")
                || arm.contains("encode_url(")
                || arm.starts_with("Host(")
                || arm.starts_with("StillTransitions");
            assert_ne!(passes, !kinds.is_empty(), "no kind was read in {arm}");
            found.extend(kinds);
        }
    }
    found
}

#[test]
fn an_opened_url_keeps_each_scalar_between_its_start_and_open_words() {
    let commands = [
        HostCommand::OpenUrl("a:é".into()),
        HostCommand::OpenUrl(String::new()),
        HostCommand::UrlResult {
            id: 3,
            url: "a".into(),
            query: true,
        },
        HostCommand::UrlResult {
            id: 4,
            url: "b".into(),
            query: false,
        },
        HostCommand::Blur,
    ];
    assert!(commands.into_iter().flat_map(host_command_wire).eq([
        (57, 0),
        (58, u32::from('a')),
        (58, u32::from(':')),
        (58, u32::from('é')),
        (59, 0),
        (57, 0),
        (59, 0),
        (57, 3),
        (58, u32::from('a')),
        (59, 1),
        (57, 4),
        (58, u32::from('b')),
        (59, 0),
        (3, 0),
    ]));
}

#[test]
fn replacements_keep_live_and_explicit_ranges_separate() {
    use exact_core_engine::{ReplacementSelection, TextReplacement};
    let commands = [
        HostCommand::ReplaceText(
            9,
            Box::new(TextReplacement {
                text: "🌊".into(),
                range: None,
                selection: ReplacementSelection::Preserve,
            }),
        ),
        HostCommand::ReplaceText(
            5,
            Box::new(TextReplacement {
                text: String::new(),
                range: Some([0, 2]),
                selection: ReplacementSelection::End,
            }),
        ),
        HostCommand::Blur,
    ];
    assert!(commands.into_iter().flat_map(host_command_wire).eq([
        (61, 9),
        (64, u32::from('🌊')),
        (65, 0),
        (61, 5),
        (62, 0),
        (63, 2),
        (65, 3),
        (3, 0),
    ]));
}

#[test]
fn a_range_commit_keeps_its_ticket_its_text_and_an_empty_replacement() {
    let commit = |replacement: Option<&str>| {
        HostCommand::CommitRange(Box::new(exact_core_engine::RangeCommit {
            ticket: 7 << 32 | 6,
            text: [9, u32::MAX, 3],
            offsets: [1, 2],
            replacement: replacement.map(Into::into),
        }))
    };
    let start = [
        (90, 9),
        (91, u32::MAX),
        (92, 3),
        (93, 1),
        (94, 2),
        (95, 6),
        (96, 7),
    ];
    for (replacement, end) in [
        (None, &[(98, 0)][..]),
        (Some(""), &[(98, 1)]),
        (Some("e\u{301}"), &[(97, 'e' as u32), (97, 0x301), (98, 1)]),
    ] {
        let wire: Vec<_> = host_command_wire(commit(replacement)).into_iter().collect();
        assert_eq!(wire, [&start[..], end].concat());
    }
}

#[test]
fn a_markdown_command_travels_as_the_text_of_a_replacement() {
    let words = ["link".to_owned(), "é".to_owned()];
    let command = HostCommand::Format(9, Box::new(words));
    assert!(host_command_wire(command).into_iter().eq([
        (61, 9),
        (64, 'l' as u32),
        (64, 'i' as u32),
        (64, 'n' as u32),
        (64, 'k' as u32),
        (64, '\n' as u32),
        (64, 'é' as u32),
        (65, 4),
    ]));
}

#[test]
fn selection_and_document_clear_leave_replacement_words_to_both_apple_hosts() {
    use exact_core_engine::{RangeMode, TextRange};
    let range = TextRange {
        offsets: [1, 3],
        mode: RangeMode::Backward,
        generation: 17,
        revision: (2_u64 << 32) | 4,
        ticket: 0,
    };
    let ticket = 6;
    let answered = TextRange {
        ticket,
        ..range.clone()
    };
    let commands = [
        HostCommand::TextRange(9, Box::new(range)),
        HostCommand::TextRange(9, Box::new(answered)),
        HostCommand::RemoveAllRanges,
    ];
    assert!(commands.into_iter().flat_map(host_command_wire).eq([
        (67, 9),
        (68, 17),
        (69, 4),
        (70, 2),
        (71, 1),
        (72, 3),
        (73, 2),
        (102, ticket),
        (67, 9),
        (68, 17),
        (69, 4),
        (70, 2),
        (71, 1),
        (72, 3),
        (73, 2),
        (66, 0),
    ]));
}

#[test]
fn restart_session_frames_a_local_route_in_scalars() {
    let wire = host_command_wire(HostCommand::RestartSession("/é".into()));
    assert!(wire.eq([(114, 2), (115, 47), (115, 233)]));
}

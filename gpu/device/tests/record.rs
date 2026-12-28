#![cfg(not(target_arch = "wasm32"))]
use exact_gpu_device::*;
use std::{
    collections::HashSet,
    sync::{Condvar, Mutex},
    time::Duration,
};

fn compute(pass: &u32, commands: &mut Vec<Command>) {
    commands.push(Command::BeginComputePass(ComputePassDesc {
        reads: vec![],
        writes: vec![],
        pass: *pass,
    }));
    commands.push(Command::EndComputePass);
}

#[test]
fn parallel_passes_preserve_serial_order_and_reject_cross_worker_state() {
    let input = [8, 2, 7, 1, 4];
    let serial = record_passes(&input, 1.try_into().unwrap(), compute).unwrap();
    let parallel = record_passes(&input, 3.try_into().unwrap(), compute).unwrap();
    assert_eq!(parallel, serial);
    validate(&parallel, &ResourceTable::new(1, Capabilities::default())).unwrap();
    for bad in [0, 1, 2] {
        let error = record_passes(&input, 2.try_into().unwrap(), |pass, commands| {
            compute(pass, commands);
            if *pass == 7 {
                match bad {
                    0 => commands.clear(),
                    1 => {
                        commands.pop();
                    }
                    _ => compute(pass, commands),
                }
            }
        })
        .unwrap_err();
        assert_eq!(error.command_index, 4);
    }
}

#[test]
fn three_workers_record_at_once_and_mixed_passes_keep_the_input_order() {
    let render = || {
        Command::BeginRenderPass(PassDesc {
            colors: vec![],
            depth: None,
            reads: vec![],
            pass: 7,
        })
    };
    let begin = |pass| {
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![],
            writes: vec![],
            pass,
        })
    };
    let recording = (Mutex::new(HashSet::new()), Condvar::new());
    let frame = record_passes(&[8, 7, 2], 3.try_into().unwrap(), |&pass, commands| {
        // Each callback waits for the other two, so passes recorded one by one never all arrive.
        let (threads, arrived) = &recording;
        let mut threads = threads.lock().unwrap();
        threads.insert(std::thread::current().id());
        arrived.notify_all();
        let (threads, _) = arrived
            .wait_timeout_while(threads, Duration::from_secs(10), |all| all.len() < 3)
            .unwrap();
        let workers = threads.len();
        drop(threads);
        assert_eq!(workers, 3, "the passes were not recorded at once");
        if pass == 7 {
            commands.extend([render(), Command::EndRenderPass]);
        } else {
            commands.extend([begin(pass), Command::EndComputePass]);
        }
    })
    .unwrap();
    assert_eq!(
        frame.commands,
        [
            begin(8),
            Command::EndComputePass,
            render(),
            Command::EndRenderPass,
            begin(2),
            Command::EndComputePass,
        ]
    );
}

#[test]
fn one_batch_records_on_the_caller() {
    let caller = std::thread::current().id();
    for (passes, workers) in [(&[1, 2][..], 1), (&[1][..], 4), (&[][..], 4)] {
        let frame = record_passes(passes, workers.try_into().unwrap(), |pass, commands| {
            assert_eq!(std::thread::current().id(), caller);
            compute(pass, commands);
        })
        .unwrap();
        assert_eq!(frame.commands.len(), 2 * passes.len());
    }
}

#[test]
fn binding_borrows_recorded_commands_and_owned_templates_return_their_storage() {
    let mut device = Recorder::new(1, Capabilities::default());
    let frame = record_passes(&[1], 1.try_into().unwrap(), compute).unwrap();
    let commands = frame.commands.as_ptr();
    for id in [1, 2] {
        let mut bound = CommandTemplate::checked(&mut device, &frame, move |device, id, work| {
            assert_eq!(work.commands.as_ptr(), commands);
            device.submit(id, work);
        })
        .unwrap();
        bound.replay(SubmissionId(id));
        assert_eq!(bound.poll()[0].body, ReplyBody::Committed);
    }
    let owned = CommandTemplate::checked(&mut device, frame, Recorder::submit).unwrap();
    let mut work = owned.into_frame();
    assert_eq!(work.commands.as_ptr(), commands);
    work.commands
        .push(Command::Destroy(Kind::Buffer, Handle::new(1, 1)));
    let refusal = CommandTemplate::checked(&mut device, &work, Recorder::submit)
        .err()
        .unwrap();
    assert_eq!(refusal.command_index, 2);
}

#[test]
fn replay_rechecks_once_per_change_and_never_accepts_foreign_state() {
    let mut state = ReplayState::default();
    let mut stamp = state.stamp(1);
    let skipped = || panic!("unchanged or foreign replay must not validate");
    stamp.check(&state, 1, skipped).unwrap();
    state.invalidate();
    for _ in 0..2 {
        let error = stamp
            .check(&state, 1, || {
                Err(Refusal {
                    command_index: 3,
                    reason: "invalidated".into(),
                })
            })
            .unwrap_err();
        assert_eq!(error.command_index, 3);
    }
    stamp.check(&state, 1, || Ok(())).unwrap();
    stamp.check(&state, 1, skipped).unwrap();
    assert!(stamp.check(&state, 2, skipped).is_err());
    drop(state);
    let mut other = ReplayState::default();
    other.invalidate();
    assert!(stamp.check(&other, 1, skipped).is_err());
}

#[test]
fn detached_recording_preserves_storage_across_interleaved_submissions() {
    let mut device = Recorder::new(1, Capabilities::default());
    let frame = record_passes(&[1], 1.try_into().unwrap(), compute).unwrap();
    let commands = frame.commands.as_ptr();
    let mut prepared = PreparedCommands::checked(frame, move |d: &mut Recorder, id, work| {
        assert_eq!(work.commands.as_ptr(), commands);
        d.submit(id, work);
    })
    .unwrap();
    prepared.replay(&mut device, SubmissionId(1));
    device.submit(
        SubmissionId(2),
        &Frame {
            commands: vec![],
            bytes: vec![],
        },
    );
    prepared.replay(&mut device, SubmissionId(3));
    let commits: Vec<_> = device
        .poll()
        .into_iter()
        .filter_map(|reply| (reply.body == ReplyBody::Committed).then_some(reply.submission.0))
        .collect();
    assert_eq!(commits, [1, 2, 3]);
    assert_eq!(prepared.into_frame().commands.as_ptr(), commands);
}

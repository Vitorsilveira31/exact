//! A caller-paced Grey Box on a recording device. No window or SDK is required.
use exact_game_greybox::{hosted, Args, Lit, Walker};
use exact_game_hosted::exact_game_host::{
    Event, Format, Frame, FrameClock, HostTime, Input, ViewFacts, WallTime, World,
};
use exact_game_hosted::{DeviceEvent, HostedWorld};
use exact_gpu_device::{
    Command, Device, PresentTarget, Recorder, ReplyBody, Submissions, SurfaceId,
};

const PERIOD: u64 = 16_666_667;

struct Host {
    world: HostedWorld,
    device: Recorder,
    ids: Submissions,
    target: Option<SurfaceId>,
    now: u64,
    record: String,
}

impl Host {
    fn new(surface: SurfaceId) -> Self {
        let mut world = hosted(Args::default()).unwrap();
        world
            .shaders(Format::Rgba8Unorm, 0, &mut |_| Ok(()))
            .unwrap();
        let mut host = Self {
            world,
            device: Recorder::new(0, Default::default()),
            ids: Submissions::default(),
            target: None,
            now: 0,
            record: String::new(),
        };
        host.attach(surface);
        host
    }

    fn attach(&mut self, surface: SurfaceId) {
        self.device.attach(surface);
        self.world
            .view(ViewFacts {
                points: [640., 360.],
                scale: 1.,
                safe: [0.; 4],
            })
            .unwrap();
        self.target = Some(surface);
    }

    fn state(&mut self, event: Event) {
        self.world.state(event, WallTime(self.now)).unwrap();
    }

    fn key(&mut self, code: &str, down: bool) {
        self.world
            .admit(Input::Device {
                at: HostTime(self.now),
                event: DeviceEvent::Key(code.into(), down),
            })
            .unwrap();
    }

    // The platform pumps callbacks and reads pause commands before asking for a picture.
    // A Resume queued for a simulation tick would never reach a stopped world.
    fn turn(&mut self, pump: impl FnOnce() -> Option<Event>) {
        if let Some(event) = pump() {
            self.state(event);
        }
        let clock = FrameClock {
            began: HostTime(self.now),
            target: HostTime(self.now + PERIOD),
            period: PERIOD,
        };
        self.now += PERIOD;
        let Some(surface) = self.target else { return };
        let mut frame = Frame {
            commands: vec![],
            bytes: vec![],
        };
        let answer = self.world.frame(clock, &mut frame).unwrap();
        if let Some(texture) = answer.picture {
            frame.commands.push(Command::Present {
                target: PresentTarget::Surface { surface, texture },
            });
        }
        if !frame.commands.is_empty() {
            self.ids.submit(&mut self.device, &frame);
            let replies = self.device.poll();
            assert!(
                matches!(replies[0].body, ReplyBody::Committed),
                "{replies:?}"
            );
            self.world.replies(&replies);
        }
        let update = self.world.record(&mut self.record).unwrap();
        assert!(update.refused.is_empty(), "{:?}", update.refused);
        if update.sequence.is_some() {
            println!("{}", self.record);
        }
    }

    fn advance(&mut self, turns: usize) {
        for _ in 0..turns {
            self.turn(|| None);
        }
    }

    fn last_surface(&self) -> SurfaceId {
        match self.device.frames().last().unwrap().picture() {
            Some(PresentTarget::Surface { surface, .. }) => *surface,
            other => panic!("expected a surface picture, got {other:?}"),
        }
    }

    fn speed_x(&self) -> f32 {
        let mut speed = None;
        self.world
            .session()
            .sim()
            .unwrap()
            .world()
            .query::<&Walker>()
            .for_each(|w| speed = Some(w.velocity.x));
        speed.unwrap()
    }
}

fn main() {
    let mut host = Host::new(SurfaceId(1));
    host.advance(2);
    host.key("KeyW", true);
    host.advance(90);
    host.key("KeyW", false);
    host.key("KeyE", true);
    host.advance(2);
    host.key("KeyE", false);
    assert_eq!(host.last_surface(), SurfaceId(1));
    host.turn(|| Some(Event::Interrupt));
    let tick = host.world.session().sim().unwrap().tick();
    let mut callbacks = 0;
    for _ in 0..60 {
        host.turn(|| {
            callbacks += 1;
            None
        });
    }
    assert_eq!(callbacks, 60);
    assert_eq!(host.world.session().sim().unwrap().tick(), tick);
    host.turn(|| Some(Event::Restore));
    host.advance(2);
    assert!(host.world.session().sim().unwrap().tick().0 > tick.0);
    assert_eq!(host.record, r#"{"beacons":{"beacons":1}}"#);
    host.key("KeyD", true);
    host.advance(24);
    assert!(host.speed_x() > 0.);

    // Detach ends the mount. Hide it while replacing just the platform surface.
    host.state(Event::Hide);
    host.target = None;
    host.advance(3);
    host.attach(SurfaceId(2));
    host.state(Event::Show);
    host.advance(45);
    assert_eq!(host.speed_x(), 0.);
    assert_eq!(host.record, r#"{"beacons":{"beacons":1}}"#);
    assert_eq!(
        host.world
            .session()
            .sim()
            .unwrap()
            .world()
            .resource::<Lit>()
            .beacons,
        1
    );
    assert_eq!(host.last_surface(), SurfaceId(2));
    println!("{callbacks} callbacks while paused, one beacon and no held movement on surface 2");
}

#[test]
fn pause_and_replace_while_walking() {
    main();
}

//! Development-only Wasm reload bridge (LLP 1183.009 O8–O12, O14 and LLP 1229 D4).
//! The page build refuses these exports in a release through `CHECK_ONLY.exports`.

use crate::{OriginFactory, Prepare, Session, WebGame};
use exact_game_core::{data, ForkBudget, Player};
use exact_game_session::{split_with_content, Origin};

const RELOAD_FORK_BUDGET: ForkBudget = ForkBudget {
    ticks: 4,
    bytes: 8 * 1024 * 1024,
};

fn escape_json(text: &str) -> String {
    let mut out = String::with_capacity(text.len() + 2);
    out.push('"');
    for ch in text.chars() {
        match ch {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            c if c < ' ' => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

impl Session {
    fn parse_adopt_payload(bytes: &[u8]) -> Option<(Vec<u8>, u64, &[u8])> {
        let (len, body) = bytes.split_first_chunk()?;
        let (args, tail) = body.split_at_checked(u32::from_le_bytes(*len) as usize)?;
        let (seed, save) = tail.split_first_chunk()?;
        Some((args.to_vec(), u64::from_le_bytes(*seed), save))
    }

    fn malformed(&mut self, message: &str) -> u32 {
        self.message = message.into();
        self.code = "E0198";
        1
    }

    #[doc(hidden)]
    pub fn adopt_staged_inner<G: WebGame>(
        &mut self,
        allow_restart: u32,
        make_origin: OriginFactory,
        prepare: Option<Prepare>,
    ) -> u32 {
        let renderer = self.renderer::<G>(prepare);
        self.queued.clear();
        self.pending_stamp = None;
        let Some((args, seed, blob)) = Self::parse_adopt_payload(&self.bytes) else {
            return self.malformed("adopt payload truncated");
        };
        let (bare_save, content) = match split_with_content(blob) {
            Ok(parts) => parts,
            Err(err) => return self.code(Err(err)),
        };
        let make = |generation, lifetime| {
            let origin = make_origin(G::identity(), args, seed, G::producers);
            Ok((origin, renderer(generation, lifetime)?))
        };
        let adopt =
            self.session
                .adopt_staged_using(make, bare_save, content.as_ref(), allow_restart != 0);
        let done = adopt.and_then(|outcome| {
            self.inspect = G::inspect;
            let tick = self.session.next_tick().map_or(0, |t| t.0);
            let hash = data::hex16(self.session.hash()?);
            let refusal = outcome.refusal().map_or_else(|| "null".into(), escape_json);
            let outcome = outcome.as_str();
            let json = format!(
                r#"{{"outcome":"{outcome}","tick":{tick},"hash":"{hash}","refusal":{refusal}}}"#
            );
            self.output = json.into_bytes();
            Ok(())
        });
        self.code(done)
    }

    /// Adopts a held save under `Policy::Staged` without running `setup` (`Origin::of`).
    pub fn adopt_staged<G: WebGame>(&mut self, allow_restart: u32) -> u32 {
        self.adopt_staged_inner::<G>(allow_restart, Origin::of::<G>, None)
    }

    /// Adopts a held save under `Policy::Staged` for a game supplying content (`Origin::supplied`).
    pub fn adopt_staged_supplied<G: WebGame>(&mut self, allow_restart: u32) -> u32 {
        self.adopt_staged_inner::<G>(allow_restart, Origin::supplied::<G>, None)
    }

    /// Runs a 1-tick CoW fork probe on the staged world and writes its JSON receipt to `output`.
    pub fn probe_fork(&mut self) -> u32 {
        let done = self.session.probe_fork(RELOAD_FORK_BUDGET).map(|probe| {
            let hash = data::hex16(probe.hash);
            let json = format!(
                r#"{{"paused":{},"ticks_run":{},"hash":"{hash}"}}"#,
                probe.paused, probe.ticks_run
            );
            self.output = json.into_bytes();
        });
        self.code(done)
    }

    /// Serializes the lazily retained probe fork save bytes (only when witness hashes differ).
    pub fn forked_save(&mut self) -> u32 {
        let save = self.session.take_fork_save();
        let done = save.map(|bytes| self.output = bytes);
        self.code(done)
    }

    /// Ends staging (`Policy::Staged` -> `Policy::Live`) and delivers held outbox items once.
    pub fn commit_staged(&mut self) -> u32 {
        let done = self.session.commit_staged();
        self.code(done)
    }

    /// Flushes queued timestamped input and writes `[save][content_table][u32_len]` to `output`.
    pub fn save_with_content(&mut self) -> u32 {
        let done = self
            .flush_queued()
            .and_then(|()| self.session.save())
            .map(|save| self.output = self.session.with_content(&save));
        self.code(done)
    }

    /// Reconciles held actions (`player\taction` lines in `bytes`) on the staged world.
    pub fn reconcile_actions(&mut self) -> u32 {
        let Ok(text) = std::str::from_utf8(&self.bytes) else {
            return self.malformed("reconcile_actions payload must be UTF-8");
        };
        let kept: Vec<_> = text
            .lines()
            .filter_map(|line| {
                let (player, action) = line.split_once('\t')?;
                Some((Player(player.parse().ok()?), action.to_owned()))
            })
            .collect();
        let done = self.session.reconcile_actions(&kept);
        self.code(done)
    }

    /// Writes currently held `(player, action)` pairs as `player\taction\n` lines into `output`.
    pub fn holding_actions(&mut self) -> u32 {
        let done = self.session.holding_actions().map(|held| {
            let mut out = String::new();
            for (player, action) in held {
                out.push_str(&format!("{}\t{}\n", player.0, action));
            }
            self.output = out.into_bytes();
        });
        self.code(done)
    }
}

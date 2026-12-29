//! What a report warns of (LLP 1183.001 A10): the mistakes the simulation diagnosed,
//! and each action or axis a step set that no tick asked for.
use super::*;

type Named = (Player, String);

/// Gathered from each simulation of a run, since a load replaces the simulation.
#[derive(Default)]
pub(super) struct Heard {
    warnings: Vec<String>,
    actions: Vec<Named>,
    axes: Vec<Named>,
}

fn add<T: PartialEq>(to: &mut Vec<T>, from: impl IntoIterator<Item = T>) {
    for item in from {
        if !to.contains(&item) {
            to.push(item);
        }
    }
}

impl Heard {
    pub(super) fn gather(&mut self, sim: &Sim) {
        add(
            &mut self.warnings,
            sim.warnings().into_iter().map(|warning| warning.text),
        );
        add(&mut self.actions, sim.actions_read());
        add(&mut self.axes, sim.axes_read());
    }

    /// The warnings of a run that passed the lines given.
    pub(super) fn report(self, passed: &[Line]) -> Vec<String> {
        let mut out = self.warnings;
        let mut named = Vec::new();
        for (index, line) in passed.iter().enumerate() {
            let Line::Step(step) = line else { continue };
            let (kind, read, player, name) = match (step, step.action()) {
                (Step::Axis { player, name, .. }, _) => ("axis", &self.axes, *player, &name[..]),
                (_, Some((player, name))) => ("action", &self.actions, player, name),
                _ => continue,
            };
            let asked = |n: &Named| n.0 == player && n.1 == name;
            if read.iter().any(asked) || named.contains(&(kind, player, name)) {
                continue;
            }
            named.push((kind, player, name));
            let reads = joined(read.iter().map(|(p, name)| format!("p{} `{name}`", p.0)));
            out.push(format!(
                "line {} sets p{} {kind} `{name}`, and no tick asked for it; what the ticks asked \
                 for: {reads}. Use one name in the step, the start's player and `Game::tick`",
                index + 1,
                player.0
            ));
        }
        out
    }
}

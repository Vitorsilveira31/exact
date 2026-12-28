//! Device replies can arrive before the commit or during a later submission.
use super::json_escape;
use exact_game_render_core::ProducerRange;
use exact_gpu_device::{Reply, ReplyBody, SampleCount, TimestampPool};
use std::borrow::Cow;
use std::fmt::Write;
use std::time::Duration;

/// Identity of the latest submission and all replies since the previous drain.
pub struct PassTimes<'a> {
    pub generation: u32,
    pub submission: u64,
    pub pool: Option<TimestampPool>,
    pub supported: bool,
    pub replies: std::vec::Drain<'a, Reply>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Measurement {
    Unsupported,
    Missing,
    Unavailable,
    Nanos(u64),
}

pub struct FrameTimes {
    pub generation: u32,
    pub submission: u64,
    pub pool: Option<TimestampPool>,
    /// Present only in profiling runs that allow the host to stall.
    pub slot_wait: Option<Duration>,
    /// Indexed by the original schedule, including passes split for diagnosis.
    pub passes: Vec<(Cow<'static, str>, Measurement)>,
    pub ranges: Vec<ProducerRange>,
    /// Extra device pass ids start immediately after the original schedule.
    samples: Vec<Measurement>,
}

impl FrameTimes {
    pub(super) fn shown(
        frames: &mut Vec<Self>,
        names: Vec<Cow<'static, str>>,
        ranges: Vec<ProducerRange>,
        batch: Option<PassTimes<'_>>,
        slot_wait: Option<Duration>,
    ) {
        let (generation, submission, initial) = match &batch {
            Some(b) if b.supported => (b.generation, b.submission, Measurement::Missing),
            Some(b) => (b.generation, b.submission, Measurement::Unsupported),
            None => (0, 0, Measurement::Unsupported),
        };
        let mut passes: Vec<_> = names.into_iter().map(|name| (name, initial)).collect();
        let mut samples = Vec::new();
        for range in &ranges {
            if let Some(id) = range.sample.filter(|&id| id != range.pass) {
                passes[range.pass as usize].1 = Measurement::Unavailable;
                samples.resize(id as usize + 1 - passes.len(), initial);
            }
        }
        frames.push(Self {
            generation,
            submission,
            pool: batch.as_ref().and_then(|b| b.pool),
            slot_wait,
            passes,
            ranges,
            samples,
        });
        let Some(batch) = batch else { return };
        // Only shown submissions are in the report. Uploads, retries and previous
        // captures leave gaps, and submission ids increase across recoveries.
        for reply in batch.replies {
            let ReplyBody::PassTime { pass, nanos } = reply.body else {
                continue;
            };
            let Ok(at) = frames.binary_search_by_key(&reply.submission.0, |f| f.submission) else {
                continue;
            };
            let frame = &mut frames[at];
            if frame.generation != reply.generation {
                continue;
            }
            let id = pass as usize;
            let value = if id < frame.passes.len() {
                Some(&mut frame.passes[id].1)
            } else {
                frame.samples.get_mut(id - frame.passes.len())
            };
            if let Some(value @ Measurement::Missing) = value {
                *value = nanos.map_or(Measurement::Unavailable, Measurement::Nanos);
            }
        }
    }

    pub(super) fn json(&self) -> String {
        let mut out = format!(
            r#","gpu_timings":{{"generation":{},"submission":{}"#,
            self.generation, self.submission
        );
        if let Some(wait) = self.slot_wait {
            write!(
                out,
                r#","cadence_valid":false,"slot_wait_nanos":{}"#,
                wait.as_nanos()
            )
            .unwrap();
        }
        if let Some(pool) = self.pool {
            write!(
                out,
                r#","busy_slots":{},"slot_capacity":{},"completed_submission":"#,
                pool.busy_slots, pool.slot_capacity
            )
            .unwrap();
            match pool.completed_submission {
                Some(id) => write!(out, "{id}").unwrap(),
                None => out.push_str("null"),
            }
        }
        out.push_str(r#","passes":["#);
        let mut remaining = self.ranges.as_slice();
        for (pass, (name, value)) in self.passes.iter().enumerate() {
            if pass != 0 {
                out.push(',');
            }
            let name = json_escape(name);
            write!(out, r#"{{"pass":{pass},"name":{name},"nanos":"#).unwrap();
            let count = remaining.partition_point(|r| r.pass == pass as u32);
            let (ranges, rest) = remaining.split_at(count);
            remaining = rest;
            if ranges
                .first()
                .is_some_and(|r| r.sample.is_some_and(|id| id != r.pass))
            {
                out.push_str(r#"null,"status":"unavailable","reason":"split_pass""#);
            } else {
                self.measurement(&mut out, *value);
            }
            if !ranges.is_empty() {
                out.push_str(r#","producer_ranges":["#);
                for (index, range) in ranges.iter().enumerate() {
                    if index != 0 {
                        out.push(',');
                    }
                    let (method, time) = match range.sample {
                        None => ("unsupported", Measurement::Unsupported),
                        Some(id) if id == range.pass => ("whole_pass", *value),
                        Some(id) => ("split_pass", self.samples[id as usize - self.passes.len()]),
                    };
                    let name = json_escape(range.name);
                    let ordinal = range.range;
                    write!(out, r#"{{"range":{ordinal},"method":"{method}","producer":{name},"producer_id":{},"nanos":"#, range.producer_id).unwrap();
                    self.measurement(&mut out, time);
                    if let Some(reason) = range.unsupported {
                        write!(out, r#","reason":"{reason}""#).unwrap();
                    }
                    let samples = match range.samples {
                        SampleCount::One => 1,
                        SampleCount::Two => 2,
                        SampleCount::Four => 4,
                    };
                    write!(out, r#","samples":{samples}"#).unwrap();
                    out.push('}');
                }
                out.push(']');
            }
            out.push('}');
        }
        out.push_str("]}");
        out
    }

    fn measurement(&self, out: &mut String, value: Measurement) {
        match value {
            Measurement::Nanos(ns) => write!(out, "{ns}").unwrap(),
            Measurement::Missing => out.push_str(r#"null,"status":"missing""#),
            Measurement::Unavailable => {
                let reason = match self.pool {
                    Some(pool) if pool.busy_slots == pool.slot_capacity => "slots_exhausted",
                    _ => "unusable_result",
                };
                write!(out, r#"null,"status":"unavailable","reason":"{reason}""#).unwrap();
            }
            Measurement::Unsupported => out.push_str(r#"null,"status":"unsupported""#),
        }
    }
}

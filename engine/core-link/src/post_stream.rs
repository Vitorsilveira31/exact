//! Packaged POST streams use the same admission during compilation and open.
use exact_core_plan::{stream::Profile, PlanRef};
use std::time::Duration;

#[derive(Clone)]
pub struct PostStream {
    pub profile: Profile,
    pub flag: String,
    pub idle: Duration,
}

impl PostStream {
    pub fn from_manifest(plan: &PlanRef, manifest: &str) -> Result<Option<Self>, String> {
        let json: serde_json::Value = serde_json::from_str(manifest).map_err(|e| e.to_string())?;
        let Some(posts) = json.get("ndjson_posts") else {
            return Ok(None);
        };
        let posts = posts
            .as_object()
            .filter(|p| p.len() == 1)
            .ok_or("ndjson_posts must name one source")?;
        let (source, row) = posts.iter().next().unwrap();
        let text = |name: &str| {
            row[name]
                .as_str()
                .filter(|s| !s.is_empty())
                .ok_or_else(|| format!("ndjson_posts.{source} needs {name}"))
        };
        let gate = text("gate")?;
        let flag = text("when_body")?;
        let profile = Profile::bind(
            plan,
            source,
            gate,
            flag,
            text("on_open")?,
            text("on_record")?,
        )?;
        let idle = row["idle_ms"]
            .as_u64()
            .filter(|ms| (100..=3600000).contains(ms))
            .ok_or("set idle_ms between 100 and 3600000")?;
        if row.as_object().is_none_or(|r| r.len() != 5) {
            return Err(format!("unknown ndjson_posts.{source} option"));
        }
        Ok(Some(Self {
            profile,
            flag: flag.into(),
            idle: Duration::from_millis(idle),
        }))
    }
}

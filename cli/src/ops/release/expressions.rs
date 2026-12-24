//! Delivery preflight for one archived iOS executable (LLP 1172.014 E2, E7).
use super::*;
use exact_apple_tool::build::delivery::{LinkedExpressions, EXPRESSION_RECORD};
use exact_delivery::encode_hex;
use exact_delivery::prepare::{open_input, PlanCheck};
use exact_trust::sha256_bytes;
use sha2::{Digest, Sha256};
use std::{cell::Cell, io::Read};

pub(super) struct Build {
    links: LinkedExpressions,
    digest: [u8; 32],
    missing: Cell<usize>,
}

impl Build {
    pub fn load(cwd: &Path, selection: &str) -> Result<Self, String> {
        let (pin, path) = selection.split_once(':').ok_or(
            "Use --ios-build RECORD_SHA256:EXECUTABLE with the digest from the trusted build receipt.")?;
        let executable = cwd.join(path);
        let bundle = executable
            .parent()
            .filter(|p| p.file_name().is_some())
            .ok_or("Supply the executable inside the archived .app.")?;
        let path = bundle.with_file_name(EXPRESSION_RECORD);
        let open = |p: &Path| {
            open_input(p)
                .map_err(|e| format!("Restore {} from the release build ({e}).", p.display()))
        };
        let mut raw = Vec::new();
        open(&path)?
            .read_to_end(&mut raw)
            .map_err(|e| e.to_string())?;
        let digest = sha256_bytes(&raw);
        if encode_hex(digest) != pin {
            return Err("Record digest mismatch. Restore the original record.".into());
        }
        let links: LinkedExpressions = serde_json::from_slice(&raw)
            .map_err(|e| format!("Invalid expression record ({e}). Restore the build record."))?;
        if links.version != 1 || links.target != "ios-arm64" || !links.bodies.is_sorted() {
            return Err("Use a version 1 iOS expression record from the release build.".into());
        }
        let mut hash = Sha256::new();
        std::io::copy(&mut open(&executable)?, &mut hash).map_err(|e| e.to_string())?;
        if links.executable_sha256 != encode_hex(hash.finalize().into()) {
            return Err("Executable digest mismatch. Restore the original app.".into());
        }
        Ok(Self {
            links,
            digest,
            missing: Cell::new(0),
        })
    }

    pub fn receipt(&self, mut out: Outcome) -> Outcome {
        if out.result.is_null() && self.missing.get() == 0 {
            return unchecked(out);
        }
        let exe = &self.links.executable_sha256;
        let status = if out.result.is_null() {
            out.result = json!({"plan_decoding":"pending"});
            "refused"
        } else {
            "checked"
        };
        let exclusions = [
            "styles (including CSS keyframes)",
            "native providers",
            "imported modules",
            "bytecode execution (app.ibc)",
            "origin collection writes",
            "other installed builds",
            "Android",
            "update safety",
        ];
        out.result["ios_expressions"] = json!({
            "status":status,"builds":1,"executable_sha256":exe,
            "bootstrap_sha256":self.links.bootstrap_sha256,
            "record_sha256":encode_hex(self.digest),"record_trust":"operator-supplied build digest",
            "scope":"hello.plan evaluator wire bytes", "missing_uses": self.missing.get(),
            "not_checked":exclusions
        });
        out.text.push_str(&format!(" iOS hello.plan expression coverage {status} for one build ({exe}) using the supplied build digest. The check excludes {}.", exclusions.join(", ")));
        out
    }
}

impl PlanCheck for Build {
    fn record_sha256(&self) -> [u8; 32] {
        self.digest
    }

    fn verify(&self, bootstrap_sha256: &str, bytes: &[u8]) -> Result<(), String> {
        if self.links.bootstrap_sha256.as_deref() != Some(bootstrap_sha256) {
            return Err(
                "iOS expressions not checked. Bootstrap digest mismatch. Use delivery.json from the selected build.".into(),
            );
        }
        let plan = exact_plan::Plan::decode(bytes)
            .map_err(|e| format!("Cannot read hello.plan ({e:?}). Rebuild the candidate."))?;
        let mut missing = 0;
        let mut offsets = Vec::new();
        self.links.each_missing(&plan, |offset| {
            missing += 1;
            if offsets.len() < 4 && !offsets.contains(&offset) {
                offsets.push(offset);
            }
        })?;
        if missing != 0 {
            self.missing.set(missing);
            let noun = if missing == 1 { "use" } else { "uses" };
            return Err(format!(
                "evaluator.body-unlinked: {missing} {noun} in hello.plan at code offsets {offsets:?} for executable {}. Ship a new binary or revert the edit.",
                self.links.executable_sha256
            ));
        }
        Ok(())
    }
}

pub(super) fn unchecked(mut out: Outcome) -> Outcome {
    out.result = json!({"ios_expressions":{"status":"not checked"},"plan_decoding":"pending"});
    out
}

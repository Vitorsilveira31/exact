#!/usr/bin/env python3
"""Compare the Rust and C `exact verify` CLIs on isolated copies of real apps."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import difflib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
APP_NAMES = (
    "hello", "notes", "stocktake", "studio", "shop", "navigation-forms",
    "product-tabs", "badge", "forma-starter", "form-check", "web-fixture", "caltrain",
)
NAVIGATION_DEPTHS = (1, 2, 6)
TIMEOUT_SECONDS = 240
CHECKPOINT_ID = re.compile(r"\d+\.[0-9a-fA-F]{16}\Z")
TEXT_CHECKPOINT = re.compile(r"(?m)(\bat\s+|^)(\d+\.[0-9a-fA-F]{16})(?=:|$)")
REPLAY_CHECKPOINT = re.compile(
    r"(?m)(?<= -> checkpoint )\d+\.[0-9a-fA-F]{16}(?=, replayed by a fresh session|$)"
)
WALK_TIME = re.compile(
    r"(\b\d+ states of at most \d+, depth \d+ of \d+, \d+ inputs, \d+ cut, [^;\n]+?, )"
    r"\d+(?= ms; from )"
)
RECEIPT_TIME = re.compile(r"(?m)^(\S+ \(exit \d+\) · exact \S+ · )\d+(?= ms\nreceipt: )")
PROGRESS_TIME = re.compile(
    r"(?m)^exact verify: [0-9a-f]{8}/verify-\d+ still running \(\d+ s\)\n"
)
STARTUP_FAILURE = re.compile(
    r"(?:failed|unable|could not|cannot|error)\s+(?:to\s+)?"
    r"(?:start(?:ing|up)?|launch(?:ing)?|initializ(?:e|ing)|"
    r"initialis(?:e|ing)|connect(?:ing)?)|"
    r"(?:startup|initialization|initialisation|connection)\s+(?:failed|error)|"
    r"\b(?:panic|segmentation fault|segfault|aborted|crashed)\b",
    re.I,
)
USAGE = re.compile(r"(?im)^\s*usage\s*:")


def make_cases() -> list[dict]:
    cases = []
    for name in APP_NAMES:
        for mode, args in (("text", ["verify"]), ("json", ["verify", "--json"])):
            cases.append({"label": f"{name}/{mode}", "app": name, "args": args})
    for depth in NAVIGATION_DEPTHS:
        for mode, suffix in (("text", []), ("json", ["--json"])):
            cases.append({
                "label": f"navigation-forms/depth{depth}/{mode}",
                "app": "navigation-forms",
                "args": ["verify", "--depth", str(depth), *suffix],
            })
    return cases


def executable(value: str, label: str) -> Path:
    path = Path(value)
    if not path.is_absolute():
        raise ValueError(f"{label} executable path must be absolute: {path}")
    resolved = path.resolve(strict=True)
    if not resolved.is_file() or not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} is not an executable file: {resolved}")
    return resolved


def digest(path: Path) -> str:
    hasher = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            hasher.update(chunk)
    return hasher.hexdigest()


def app_source(name: str) -> Path:
    root = (ROOT / "apps").resolve()
    source = root / name
    if source.resolve().parent != root or not source.is_dir():
        raise ValueError(f"missing or unsafe in-checkout app fixture: {source}")
    return source


def copy_app(source: Path, destination: Path) -> Path:
    for item in source.rglob("*"):
        if item.is_symlink():
            raise RuntimeError(f"app fixture contains a symbolic link: {item}")

    def ignore_state(directory: str, names: list[str]) -> set[str]:
        return {name for name in names if name in {".exact", ".exact3"}}

    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(source, destination, symlinks=False, ignore=ignore_state)
    return destination


def copy_fixture(source: Path, isolated_root: Path) -> Path:
    destination = isolated_root / "apps" / source.name
    if not any((source / path).is_file() for path in ("Cargo.toml", "data/Cargo.toml")):
        return copy_app(source, destination)

    import tomllib

    destination.parent.mkdir(parents=True)
    for filename in ("Cargo.toml", "Cargo.lock"):
        shutil.copy2(ROOT / filename, isolated_root / filename)
    with (ROOT / "Cargo.toml").open("rb") as manifest:
        members = tomllib.load(manifest)["workspace"]["members"]
    for member in members:
        path = Path(member)
        if path.is_absolute() or ".." in path.parts:
            raise ValueError(f"invalid workspace member: {member}")
        top = Path(*path.parts[:2]) if path.parts[0] == "apps" else Path(path.parts[0])
        link = isolated_root / top
        if link != destination and not link.is_symlink():
            link.symlink_to(ROOT / top, target_is_directory=True)
    return copy_app(source, destination)


def invoke(binary: Path, app: Path, args: list[str], env: dict[str, str],
           timeout: int) -> dict:
    started = time.monotonic()
    try:
        process = subprocess.run(
            [str(binary), *args], cwd=app, env=env, capture_output=True,
            timeout=timeout, check=False,
        )
        return {
            "exit": process.returncode,
            "stdout": process.stdout.decode(errors="replace"),
            "stderr": process.stderr.decode(errors="replace"),
            "wall_ms": round((time.monotonic() - started) * 1000),
            "timed_out": False,
            "timeout": timeout,
            "launch_error": None,
        }
    except subprocess.TimeoutExpired as error:
        return {
            "exit": None,
            "stdout": (error.stdout or b"").decode(errors="replace"),
            "stderr": (error.stderr or b"").decode(errors="replace"),
            "wall_ms": round((time.monotonic() - started) * 1000),
            "timed_out": True,
            "timeout": timeout,
            "launch_error": None,
        }
    except OSError as error:
        return {
            "exit": None, "stdout": "", "stderr": "",
            "wall_ms": round((time.monotonic() - started) * 1000),
            "timed_out": False,
            "timeout": timeout,
            "launch_error": f"{type(error).__name__}: {error}",
        }


def close_owned_session(binary: Path, app: Path, env: dict[str, str]) -> None:
    process = subprocess.run(
        [str(binary), "close", "--json"], cwd=app, env=env,
        capture_output=True, timeout=25, check=False,
    )
    if process.returncode == 0:
        return
    try:
        document = json.loads(process.stdout)
    except (json.JSONDecodeError, UnicodeDecodeError):
        document = {}
    findings = document.get("findings", []) if isinstance(document, dict) else []
    finding_ids = {
        finding.get("id")
        for finding in findings
        if isinstance(finding, dict) and isinstance(finding.get("id"), str)
    } if isinstance(findings, list) else set()
    if process.returncode == 2 and finding_ids == {"session.not-running"}:
        return
    raise RuntimeError(
        f"close failed for {app.name} (exit {process.returncode}): "
        f"{process.stdout.decode(errors='replace')[:500]} "
        f"{process.stderr.decode(errors='replace')[:500]}"
    )


def run_owned(binary: Path, app: Path, args: list[str], env: dict[str, str],
              timeout: int) -> dict:
    close_owned_session(binary, app, env)
    try:
        return invoke(binary, app, args, env, timeout)
    finally:
        close_owned_session(binary, app, env)


def checkpoint_id(value: str, ids: dict[str, str]) -> str:
    if CHECKPOINT_ID.fullmatch(value):
        return ids.setdefault(value, f"CHECKPOINT_{len(ids) + 1}")
    return value


def normalize_replay(value: str, ids: dict[str, str]) -> str:
    return REPLAY_CHECKPOINT.sub(lambda match: checkpoint_id(match[0], ids), value)


def normalize_json(value: object, ids: dict[str, str], parent: str = "") -> object:
    if isinstance(value, dict):
        result = {}
        for name in sorted(value):
            child = value[name]
            if name in {"checkpoint", "checkpoint_id", "checkpointId"} and isinstance(child, str):
                child = checkpoint_id(child, ids)
            elif name == "actual" and value.get("id") == "verify.false" and isinstance(child, str):
                child = normalize_replay(child, ids)
            elif name == "elapsed_ms" and parent in {"walk", "receipt"} and type(child) in (int, float):
                child = 0
            else:
                child = normalize_json(child, ids, name)
            result[name] = child
        return result
    if isinstance(value, list):
        return [normalize_json(child, ids, parent) for child in value]
    return value


def normalized_output(value: str, ids: dict[str, str], json_mode: bool) -> dict:
    if not json_mode:
        value = normalize_replay(value, ids)
        value = WALK_TIME.sub(r"\g<1>0", value)
        value = RECEIPT_TIME.sub(r"\g<1>0", value)
        return {"kind": "text", "value": TEXT_CHECKPOINT.sub(
            lambda match: match.group(1) + checkpoint_id(match.group(2), ids), value,
        )}
    try:
        document = json.loads(value)
    except json.JSONDecodeError as error:
        raise ValueError(f"--json produced invalid JSON: {error}") from error
    if not isinstance(document, dict):
        raise ValueError("--json output must be a JSON object")
    normalized = normalize_json(document, ids)
    return {
        "kind": "json",
        "value": json.dumps(normalized, ensure_ascii=False, indent=2, sort_keys=True),
    }


def blocked_reason(run: dict, json_mode: bool) -> str | None:
    if run["launch_error"]:
        return f"launch/infrastructure error: {run['launch_error']}"
    if run["timed_out"]:
        return f"timeout after {run['timeout']}s"
    if run["exit"] is not None and run["exit"] < 0:
        return f"terminated by signal {-run['exit']}"
    if not run["stdout"].strip() and not run["stderr"].strip():
        return "empty stdout and stderr"
    if STARTUP_FAILURE.search(run["stdout"] + "\n" + run["stderr"]):
        return "runtime initialization or startup failure"
    if USAGE.search(run["stdout"] + "\n" + run["stderr"]):
        return "CLI usage output"
    if "session.refused" in run["stdout"] or "session.refused" in run["stderr"]:
        return "generic session.refused"
    if json_mode:
        try:
            document = json.loads(run["stdout"])
        except json.JSONDecodeError:
            return "invalid JSON output"
        if not isinstance(document, dict):
            return "JSON output is not an object"
        if document.get("verdict") == "refused":
            return "generic refused JSON result"
        findings = document.get("findings", [])
        if any(
            isinstance(finding, dict) and finding.get("id") == "session.refused"
            for finding in (findings if isinstance(findings, list) else [])
        ):
            return "generic session.refused"
    return None


def compare_runs(rust: dict, c: dict, json_mode: bool) -> tuple[str, dict]:
    reasons = {
        "rust": blocked_reason(rust, json_mode),
        "c": blocked_reason(c, json_mode),
    }
    blocked = {side: reason for side, reason in reasons.items() if reason}
    if blocked:
        return "blocked", {"blocked": blocked}

    rust_ids: dict[str, str] = {}
    c_ids: dict[str, str] = {}
    try:
        left = {
            "exit": rust["exit"],
            "stdout": normalized_output(rust["stdout"], rust_ids, json_mode),
            "stderr": normalized_output(PROGRESS_TIME.sub("", rust["stderr"]), rust_ids, False),
        }
        right = {
            "exit": c["exit"],
            "stdout": normalized_output(c["stdout"], c_ids, json_mode),
            "stderr": normalized_output(PROGRESS_TIME.sub("", c["stderr"]), c_ids, False),
        }
    except ValueError as error:
        return "blocked", {"blocked": {"json": str(error)}}
    if left == right:
        return "equal", {}
    differences = {}
    for key in ("exit", "stdout", "stderr"):
        if left[key] != right[key]:
            if key == "exit":
                differences[key] = {"rust": left[key], "c": right[key]}
                continue
            a, b = left[key]["value"], right[key]["value"]
            differences[key] = {
                "kind": {"rust": left[key]["kind"], "c": right[key]["kind"]}
                if left[key]["kind"] != right[key]["kind"] else None,
                "text": "".join(difflib.unified_diff(
                    a.splitlines(True), b.splitlines(True),
                    fromfile=f"rust/{key}", tofile=f"c/{key}",
                )),
            }
    return "divergent", {"differences": differences}


def run_case(case: dict, rust_bin: Path, c_bin: Path,
             rust_env: dict[str, str], c_env: dict[str, str],
             case_dir: Path, timeout: int) -> dict:
    json_mode = "--json" in case["args"]
    try:
        source = app_source(case["app"])
        rust_app = copy_fixture(source, case_dir / "rust")
        c_app = copy_fixture(source, case_dir / "c")
        rust = run_owned(rust_bin, rust_app, case["args"], rust_env, timeout)
        c = run_owned(c_bin, c_app, case["args"], c_env, timeout)
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        return {
            "label": case["label"],
            "app": case["app"],
            "args": case["args"],
            "status": "blocked",
            "detail": {"blocked": {"infrastructure": str(error)}},
            "runs": {},
        }
    status, detail = compare_runs(rust, c, json_mode)
    return {
        "label": case["label"],
        "app": case["app"],
        "args": case["args"],
        "status": status,
        "detail": detail,
        "runs": {"rust": rust, "c": c},
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rust-bin",
                        help="absolute path to the Rust exact executable")
    parser.add_argument("--c-bin",
                        help="absolute path to the exact-c executable")
    parser.add_argument("--toolchain-root", type=Path, default=ROOT.resolve(),
                        help="absolute toolchain root (default: this checkout)")
    parser.add_argument("--case", action="append", dest="selected",
                        help="case label; repeat to select several (default: all)")
    parser.add_argument("--list-cases", action="store_true",
                        help="list fixture case labels and exit")
    parser.add_argument("--report", type=Path,
                        help="JSON report path (default: c23/build/verify-conformance/report.json)")
    parser.add_argument("--timeout", type=int, default=TIMEOUT_SECONDS,
                        help="per-invocation timeout in seconds")
    parser.add_argument("-j", "--jobs", type=int, default=1,
                        help="number of independent fixture pairs to compare concurrently")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be greater than zero")
    if args.timeout <= 0:
        parser.error("--timeout must be greater than zero")

    cases = make_cases()
    if args.list_cases:
        print("\n".join(case["label"] for case in cases))
        return 0
    if not args.rust_bin or not args.c_bin:
        parser.error("--rust-bin and --c-bin are required unless --list-cases is used")
    labels = {case["label"] for case in cases}
    selected = args.selected or sorted(labels)
    unknown = sorted(set(selected) - labels)
    if unknown:
        parser.error("unknown case label(s): " + ", ".join(unknown))

    try:
        rust_bin = executable(args.rust_bin, "Rust")
        c_bin = executable(args.c_bin, "C")
        toolchain_root = args.toolchain_root
        if not toolchain_root.is_absolute() or not toolchain_root.is_dir():
            raise ValueError("--toolchain-root must be an existing absolute directory")
        toolchain_root = toolchain_root.resolve()
        if rust_bin == c_bin or os.path.samefile(rust_bin, c_bin):
            raise ValueError("Rust and C executable paths must identify distinct files")
        rust_hash, c_hash = digest(rust_bin), digest(c_bin)
        if rust_hash == c_hash:
            raise ValueError("Rust and C executable contents must be distinct")
    except (OSError, ValueError) as error:
        parser.error(str(error))

    rust_env = os.environ.copy()
    for key in ("EXACT_SESSION_BINARY", "EXACT_TOOLCHAIN_ROOT", "EXACT_VERIFY_TEST_BINARY",
                "EXACT_SESSION_TEST_PREBUILT", "EXACT_VERIFY_SEED", "EXACT_WEB_BAKE"):
        rust_env.pop(key, None)
    c_env = rust_env.copy()
    if helper := os.environ.get("EXACT_WEB_BAKE"):
        try:
            rust_env["EXACT_WEB_BAKE"] = str(executable(helper, "Rust web bake"))
        except (OSError, ValueError) as error:
            parser.error(str(error))
    c_env["EXACT_TOOLCHAIN_ROOT"] = str(toolchain_root)
    report = args.report or ROOT / "c23/build/verify-conformance/report.json"
    report = report.expanduser().resolve()
    protected = ((ROOT / "apps").resolve(), (ROOT / "c23/tests").resolve())
    if any(report.is_relative_to(directory) for directory in protected):
        parser.error("report must not be written into app or test sources")
    report.parent.mkdir(parents=True, exist_ok=True)
    selected_cases = [case for case in cases if case["label"] in set(selected)]

    def compare_case(case: dict) -> dict:
        with tempfile.TemporaryDirectory(prefix="exact-verify-compare-") as temporary:
            return run_case(case, rust_bin, c_bin, rust_env, c_env, Path(temporary), args.timeout)

    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for result in pool.map(compare_case, selected_cases):
            results.append(result)
            print(f"{result['status'].upper():9} {result['label']}", flush=True)

    totals = {
        status: sum(result["status"] == status for result in results)
        for status in ("equal", "divergent", "blocked")
    }
    payload = {
        "executables": {
            "rust": {"path": str(rust_bin), "sha256": rust_hash},
            "c": {"path": str(c_bin), "sha256": c_hash},
            "toolchain_root_c_only": str(toolchain_root),
        },
        "selection": [case["label"] for case in selected_cases],
        "totals": {**totals, "total": len(results)},
        "normalization": (
            "walk and receipt elapsed milliseconds in JSON and text, plus opaque checkpoint "
            "IDs consistently renamed by first occurrence; arrays and text order retained"
        ),
        "results": results,
    }
    report.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n")
    print(
        f"SUMMARY equal={totals['equal']} divergent={totals['divergent']} "
        f"blocked={totals['blocked']} total={len(results)}"
    )
    print(f"JSON {report}")
    return 0 if totals["divergent"] == 0 and totals["blocked"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import verify_mutations


def fail(message):
    print(f"verify_cli: {message}", file=sys.stderr)
    raise SystemExit(2)


def cargo_harness(checkout):
    command = [
        "cargo",
        "test",
        "--offline",
        "--locked",
        "--no-run",
        "--message-format=json-render-diagnostics",
        "-p",
        "exact-session-verify",
        "--test",
        "cli",
    ]
    result = subprocess.run(
        command,
        cwd=checkout,
        env=clean_env(),
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if result.returncode:
        sys.stderr.write(result.stderr)
        sys.stdout.write(result.stdout)
        fail(f"Cargo harness build failed ({result.returncode})")
    harnesses = []
    for line in result.stdout.splitlines():
        try:
            message = json.loads(line)
        except json.JSONDecodeError:
            continue
        target = message.get("target", {})
        if (
            message.get("reason") == "compiler-artifact"
            and target.get("name") == "cli"
            and "test" in target.get("kind", [])
            and message.get("executable")
        ):
            harnesses.append(message["executable"])
    if not harnesses:
        sys.stderr.write(result.stderr)
        fail("Cargo succeeded but did not report the cli test harness")
    return absolute_executable(harnesses[-1], "test harness")


def absolute_executable(value, label):
    path = Path(value)
    if not path.is_absolute():
        fail(f"{label} must be an absolute path: {value}")
    if not path.is_file() or not os.access(path, os.X_OK):
        fail(f"{label} is not an executable file: {path}")
    return path


def run(command, env, cwd):
    return subprocess.run(command, env=env, cwd=cwd, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, check=False)


def clean_env():
    env = os.environ.copy()
    for key in (
        "EXACT_SESSION_BINARY",
        "EXACT_TOOLCHAIN_ROOT",
        "EXACT_VERIFY_TEST_BINARY",
        "EXACT_SESSION_TEST_PREBUILT",
        "EXACT_VERIFY_SEED",
        "VERIFY_MUTATION_LOG",
    ):
        env.pop(key, None)
    return env


def test_names(output):
    return [line[:-6] for line in output.splitlines() if line.endswith(": test")]


def harness_env(checkout, cwd, temporary, label):
    env = clean_env()
    temporary.mkdir(parents=True, exist_ok=True)
    env["TMPDIR"] = str(temporary)
    env["CARGO_MANIFEST_DIR"] = str(cwd)
    if label == "C":
        env["EXACT_TOOLCHAIN_ROOT"] = str(checkout)
    return env


def run_suite(harness, binary, label, names, cwd, env, selection):
    if not names:
        return {}, True
    env["EXACT_VERIFY_TEST_BINARY"] = str(binary)
    result = run(
        [str(harness), *selection, "--format", "pretty", "--color", "never"],
        env,
        cwd,
    )
    statuses = {}
    for name in names:
        prefix = f"test {name} ... "
        matches = [
            words
            for line in result.stdout.splitlines()
            if line.startswith(prefix)
            and (words := line[len(prefix):].split(",", 1)[0].strip().split())
        ]
        statuses[name] = {"ok": "passed", "failed": "failed", "ignored": "ignored"}.get(
            matches[-1][-1].lower() if matches else "failed", "failed"
        )
    if result.returncode:
        print(f"{label} harness exit status: {result.returncode}", file=sys.stderr)
    if result.returncode or "failed" in statuses.values():
        print(f"{label} harness output (including diagnostics):\n{result.stdout}", file=sys.stderr)
    return statuses, result.returncode == 0


def comparison(rust, c):
    if rust == "blocked" or c == "blocked":
        return "blocked"
    if rust == "ignored" and c == "ignored":
        return "ignored"
    if rust == "failed" and c == "failed":
        return "both fail"
    if rust == "passed" and c == "passed":
        return "same/pass"
    return "diverge"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("RUST_EXACT")
    parser.add_argument("C_EXACT")
    parser.add_argument("--harness")
    parser.add_argument("--rust-checkout", type=Path)
    parser.add_argument("--hourly", action="store_true")
    parser.add_argument("--case")
    args = parser.parse_args()
    rust = absolute_executable(args.RUST_EXACT, "Rust exact")
    c_binary = absolute_executable(args.C_EXACT, "C exact")
    case = args.case
    if os.path.samefile(rust, c_binary):
        fail("Rust and C binaries must be distinct paths")

    # Nested session directories under macOS's per-user TMPDIR can exceed sun_path.
    parent = "/tmp" if sys.platform == "darwin" else None
    with tempfile.TemporaryDirectory(prefix="ev-", dir=parent) as temporary:
        checkout = Path(__file__).resolve().parents[2]
        rust_checkout = (args.rust_checkout or checkout).resolve()
        cwd = rust_checkout / "session" / "verify"
        if not (cwd / "tests" / "cli.rs").is_file():
            fail(f"missing Verify CLI tests in {rust_checkout}")
        harness = (
            absolute_executable(args.harness, "test harness")
            if args.harness
            else cargo_harness(rust_checkout)
        )
        root = Path(temporary)
        env = clean_env()
        env["TMPDIR"] = str(root)
        listed = run([str(harness), "--list"], env, cwd)
        if listed.returncode:
            print(listed.stdout, end="", file=sys.stderr)
            fail(f"original Rust test harness --list failed ({listed.returncode})")
        names = test_names(listed.stdout)
        if not names:
            print(listed.stdout, end="", file=sys.stderr)
            fail("original Rust test harness --list returned no tests")
        absent = sorted(verify_mutations.SEEDS.keys() - set(names))
        if absent:
            fail("seeded test names missing from --list: " + ", ".join(absent))
        if case and case not in names:
            fail(f"unknown test case: {case}")
        selected = [case] if case else names
        ordinary = [name for name in selected if name not in verify_mutations.SEEDS]
        seeded = [name for name in selected if name in verify_mutations.SEEDS]
        selection = [case, "--exact"] if case else [
            arg for name in verify_mutations.SEEDS for arg in ("--skip", name)
        ]
        if args.hourly or case:
            selection.append("--include-ignored")
        rust_status, rust_ok = run_suite(
            harness, rust, "Rust", ordinary, cwd, harness_env(checkout, cwd, root / "rust", "Rust"), selection
        )
        c_status, c_ok = run_suite(
            harness, c_binary, "C", ordinary, cwd, harness_env(checkout, cwd, root / "c", "C"), selection
        )
        if seeded:
            compiler = checkout / "c23/build/ported/compiler"
            if (compiler / "exact-c").resolve() != c_binary.resolve():
                print("Seeded tests require the local compiler build.", file=sys.stderr)
                rust_status.update(dict.fromkeys(seeded, "blocked"))
                c_status.update(dict.fromkeys(seeded, "blocked"))
            else:
                mutated = verify_mutations.build(checkout, root / "overlay")
                for label, binary, statuses in (("Rust", rust, rust_status), ("C", mutated, c_status)):
                    folder = root / f"{label.lower()}-seed"
                    env = harness_env(checkout, cwd, folder, label)
                    statuses.update(verify_mutations.run_seeded(
                        harness, binary, label, seeded, folder, cwd, env))

        totals = {"same/pass": 0, "diverge": 0, "both fail": 0, "ignored": 0, "blocked": 0}
        print("test | Rust | C | comparison")
        for name in selected:
            outcome = comparison(rust_status[name], c_status[name])
            totals[outcome] += 1
            print(f"{name} | {rust_status[name]} | {c_status[name]} | {outcome}")
        print("totals: " + " ".join(f"{key}={value}" for key, value in totals.items()))
        if (
            totals["diverge"]
            or totals["both fail"]
            or totals["blocked"]
            or not totals["same/pass"]
            or not rust_ok
            or not c_ok
        ):
            raise SystemExit(1)


if __name__ == "__main__":
    main()

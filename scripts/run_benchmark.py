#!/usr/bin/env python3
"""Deterministic verification, Callgrind Ir profiling, and SHA-256 receipt generator."""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import platform
import re
import signal
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

CHALLENGE_CONFIG = {
    "01-matmul-f32": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_matmul_f32",
        "primary": "ir_count",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "02-aes-sbox-circuit": {
        "kind": "circuit",
        "solution_file": "solution.circuit",
        "symbol": None,
        "primary": "gate_count",
        "secondary": "and_count",
        "tertiary": "circuit_depth",
    },
    "03-pqc-ntt-mlkem": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_mlkem_ntt",
        "primary": "ir_count",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
}


def run_cmd(cmd: list[str], cwd: Path, timeout_s: int = 120) -> tuple[int, str, str]:
    proc = subprocess.Popen(
        cmd,
        cwd=str(cwd),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        start_new_session=True,
    )
    try:
        out, err = proc.communicate(timeout=timeout_s)
        return proc.returncode, out, err
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        proc.communicate()
        raise RuntimeError(f"Command timed out after {timeout_s}s: {' '.join(cmd)}")


def parse_last_json_line(output: str) -> dict:
    for line in reversed(output.splitlines()):
        s = line.strip()
        if s.startswith("{") and s.endswith("}"):
            return json.loads(s)
    raise RuntimeError(f"No JSON output line found in:\n{output}")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def parse_callgrind_ir(cg_file: Path) -> int:
    text = cg_file.read_text(encoding="utf-8", errors="replace")
    m = re.search(r"^summary:\s+(\d+)", text, re.MULTILINE)
    if not m:
        raise RuntimeError(f"Failed to parse Callgrind summary from {cg_file}")
    return int(m.group(1))


def run_sanitizer_verify(ch_dir: Path, sol_path: Path) -> None:
    with tempfile.NamedTemporaryFile(prefix="strassen_asan_", delete=False) as tmp:
        asan_bin = Path(tmp.name)

    try:
        rc, out, err = run_cmd(
            [
                "cc", "-std=c17", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fno-fast-math",
                "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                "harness.c", str(sol_path.resolve()), "-o", str(asan_bin), "-lm",
            ],
            cwd=ch_dir,
            timeout_s=60,
        )
        if rc != 0:
            raise RuntimeError(f"Sanitizer build failed:\n{out}\n{err}")

        san_env = os.environ.copy()
        san_env["ASAN_OPTIONS"] = "detect_leaks=0:halt_on_error=1"
        san_env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
        proc = subprocess.run(
            [str(asan_bin), "--mode=verify"],
            cwd=str(ch_dir),
            env=san_env,
            capture_output=True,
            text=True,
            timeout=60,
        )
        if proc.returncode != 0:
            raise RuntimeError(f"ASan/UBSan verification failed:\n{proc.stdout}\n{proc.stderr}")
        res = parse_last_json_line(proc.stdout)
        if res.get("status") != "PASS":
            raise RuntimeError(f"Sanitizer verify status not PASS: {res}")
    finally:
        asan_bin.unlink(missing_ok=True)


def benchmark_c(challenge: str, sol_path: Path, cfg: dict) -> tuple[dict, str]:
    ch_dir = ROOT / "challenges" / challenge

    run_sanitizer_verify(ch_dir, sol_path)

    rc, out, err = run_cmd(
        ["make", "-s", "build", f"SOLUTION={sol_path.resolve()}"],
        cwd=ch_dir,
        timeout_s=60,
    )
    if rc != 0:
        raise RuntimeError(f"Compilation failed:\n{out}\n{err}")

    harness = ch_dir / "build" / "harness"

    rc, out, err = run_cmd([str(harness), "--mode=verify"], cwd=ch_dir, timeout_s=60)
    if rc != 0:
        raise RuntimeError(f"Correctness verification failed:\n{out}\n{err}")
    verify_res = parse_last_json_line(out)
    if verify_res.get("status") != "PASS":
        raise RuntimeError(f"Verify status not PASS: {verify_res}")

    rc, out, err = run_cmd([str(harness), "--mode=bench"], cwd=ch_dir, timeout_s=90)
    if rc != 0:
        raise RuntimeError(f"Benchmark run failed:\n{out}\n{err}")
    bench_res = parse_last_json_line(out)

    with tempfile.NamedTemporaryFile(prefix="strassen_cg_", suffix=".out", delete=False) as tmp:
        cg_path = Path(tmp.name)

    try:
        cg_cmd = [
            "valgrind",
            "--tool=callgrind",
            "--collect-atstart=no",
            f"--toggle-collect={cfg['symbol']}",
            f"--callgrind-out-file={cg_path}",
            str(harness),
            "--mode=callgrind",
        ]
        rc, out, err = run_cmd(cg_cmd, cwd=ch_dir, timeout_s=180)
        if rc != 0:
            raise RuntimeError(f"Valgrind Callgrind failed:\n{out}\n{err}")
        cg_res = parse_last_json_line(out)
        ir_count = parse_callgrind_ir(cg_path)
    finally:
        cg_path.unlink(missing_ok=True)

    if ir_count <= 0:
        raise RuntimeError(f"Callgrind collected 0 instructions for symbol {cfg['symbol']}")

    if cg_res.get("checksum") != bench_res.get("checksum"):
        raise RuntimeError(
            f"Checksum mismatch between bench ({bench_res.get('checksum')}) and callgrind ({cg_res.get('checksum')})"
        )

    metrics = {
        "ir_count": ir_count,
        "median_ns": int(bench_res["median_ns"]),
        "min_ns": int(bench_res["min_ns"]),
        "max_ns": int(bench_res["max_ns"]),
        "peak_rss_kb": int(bench_res["peak_rss_kb"]),
    }
    if "gflops" in bench_res:
        metrics["gflops"] = float(bench_res["gflops"])
    if "ns_per_ntt" in bench_res:
        metrics["ns_per_ntt"] = float(bench_res["ns_per_ntt"])

    return metrics, str(bench_res["checksum"])


def benchmark_circuit(challenge: str, sol_path: Path) -> tuple[dict, str]:
    ch_dir = ROOT / "challenges" / challenge

    rc, out, err = run_cmd(["make", "-s", "build"], cwd=ch_dir, timeout_s=60)
    if rc != 0:
        raise RuntimeError(f"Verifier build failed:\n{out}\n{err}")

    verifier = ch_dir / "build" / "verifier"
    rc, out, err = run_cmd([str(verifier), str(sol_path.resolve())], cwd=ch_dir, timeout_s=60)
    if rc != 0:
        raise RuntimeError(f"Circuit verification failed:\n{out}\n{err}")
    res = parse_last_json_line(out)
    if res.get("status") != "PASS":
        raise RuntimeError(f"Circuit status not PASS: {res}")

    metrics = {
        "gate_count": int(res["gate_count"]),
        "and_count": int(res["and_count"]),
        "xor_count": int(res["xor_count"]),
        "not_count": int(res["not_count"]),
        "circuit_depth": int(res["circuit_depth"]),
        "and_depth": int(res["and_depth"]),
    }
    return metrics, str(res["checksum"])


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify & benchmark a Strassen submission.")
    parser.add_argument("submission_dir", help="Path like submissions/<challenge>/<handle>")
    parser.add_argument("--output", "-o", default=None, help="Optional path to write JSON receipt")
    args = parser.parse_args()

    sub_path = Path(args.submission_dir).resolve()
    rel_parts = sub_path.relative_to(ROOT).parts
    if len(rel_parts) != 3 or rel_parts[0] != "submissions":
        print(f"ERROR: Submission must be at submissions/<challenge>/<handle>, got {sub_path}", file=sys.stderr)
        return 1

    challenge, handle = rel_parts[1], rel_parts[2]
    if challenge not in CHALLENGE_CONFIG:
        print(f"ERROR: Unknown challenge '{challenge}'", file=sys.stderr)
        return 1

    rc, out, err = run_cmd(
        [sys.executable, str(ROOT / "scripts" / "check_submission.py"), str(sub_path.relative_to(ROOT))],
        cwd=ROOT,
        timeout_s=30,
    )
    if rc != 0:
        print(f"ANTI-CHEAT REJECTED:\n{out}\n{err}", file=sys.stderr)
        return 1

    cfg = CHALLENGE_CONFIG[challenge]
    meta = json.loads((sub_path / "meta.json").read_text(encoding="utf-8"))
    sol_path = sub_path / cfg["solution_file"]
    sol_sha256 = sha256_bytes(sol_path.read_bytes())

    try:
        if cfg["kind"] == "c":
            metrics, checksum = benchmark_c(challenge, sol_path, cfg)
        else:
            metrics, checksum = benchmark_circuit(challenge, sol_path)
    except Exception as exc:
        print(f"BENCHMARK FAILED: {exc}", file=sys.stderr)
        return 1

    primary_val = metrics[cfg["primary"]]
    secondary_val = metrics[cfg["secondary"]]
    tertiary_val = metrics[cfg["tertiary"]]

    receipt_core = {
        "challenge": challenge,
        "handle": handle,
        "solution_sha256": sol_sha256,
        "checksum": checksum,
        "primary_metric": cfg["primary"],
        "primary_value": primary_val,
        "metrics": metrics,
    }
    receipt_sha256 = sha256_bytes(
        json.dumps(receipt_core, sort_keys=True, separators=(",", ":")).encode("utf-8")
    )

    receipt = {
        "schema_version": "1.0",
        "status": "VERIFIED",
        "challenge": challenge,
        "handle": handle,
        "author_type": meta["author_type"],
        "model_or_team": meta["model_or_team"],
        "approach": meta["approach"],
        "repo_url": meta["repo_url"],
        "primary_metric": cfg["primary"],
        "primary_value": primary_val,
        "secondary_metric": cfg["secondary"],
        "secondary_value": secondary_val,
        "tertiary_metric": cfg["tertiary"],
        "tertiary_value": tertiary_val,
        "metrics": metrics,
        "checksum": checksum,
        "solution_sha256": sol_sha256,
        "receipt_sha256": receipt_sha256,
        "runner": f"{platform.system()}-{platform.machine()}",
        "verified_at": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    }

    payload = json.dumps(receipt, indent=2)
    if args.output:
        Path(args.output).write_text(payload + "\n", encoding="utf-8")
    print(payload)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Verify correctness (ASan/UBSan + checksum) and benchmark a Strassen submission."""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import platform
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCHEMA_VERSION = "1.2"

CALLGRIND_CACHE_FLAGS = [
    "--cache-sim=yes",
    "--I1=32768,8,64",
    "--D1=32768,8,64",
    "--LL=8388608,16,64",
]

CHALLENGE_CONFIG = {
    "01-matmul-f32": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_matmul_f32",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "02-aes-sbox-circuit": {
        "kind": "circuit",
        "solution_file": "solution.circuit",
        "symbol": "",
        "primary": "gate_count",
        "secondary": "and_count",
        "tertiary": "circuit_depth",
    },
    "03-pqc-ntt-mlkem": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_mlkem_ntt",
        "constant_time": True,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "04-keccak-f1600": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_keccak_f1600",
        "constant_time": True,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "05-rmsnorm-f32": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_rmsnorm_f32",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "06-chacha20-block": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_chacha20_block",
        "constant_time": True,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "07-utf8-validate": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_utf8_validate",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "08-radix-sort-u32": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_radix_sort_u32",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "09-base64-encode": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_base64_encode",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "10-crc32c": {
        "kind": "c",
        "solution_file": "solution.c",
        "symbol": "strassen_crc32c",
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def run_cmd(cmd: list[str], cwd: Path, timeout_s: int = 120) -> tuple[int, str, str]:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=timeout_s,
    )
    return proc.returncode, proc.stdout, proc.stderr


def parse_last_json_line(output: str) -> dict:
    for line in reversed(output.splitlines()):
        stripped = line.strip()
        if stripped.startswith("{") and stripped.endswith("}"):
            return json.loads(stripped)
    raise RuntimeError(f"Expected JSON line in output, got:\n{output}")


def get_toolchain_info() -> dict[str, str]:
    def first_line(cmd: list[str]) -> str:
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
            raw = (proc.stdout or proc.stderr or "").strip()
            return raw.splitlines()[0].strip() if raw else "unknown"
        except Exception:
            return "unknown"

    return {
        "gcc": first_line(["gcc", "--version"]),
        "valgrind": first_line(["valgrind", "--version"]),
        "arch": first_line(["uname", "-m"]),
    }


def parse_callgrind_stats(cg_path: Path) -> dict[str, int]:
    events: list[str] = []
    summary_vals: list[int] = []
    totals_vals: list[int] = []

    for raw_line in cg_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if line.startswith("events:"):
            events = line.split(":", 1)[1].strip().split()
        elif line.startswith("summary:"):
            summary_vals = [int(x) for x in line.split(":", 1)[1].strip().split()]
        elif line.startswith("totals:"):
            totals_vals = [int(x) for x in line.split(":", 1)[1].strip().split()]

    vals = summary_vals if summary_vals else totals_vals
    if not events or not vals:
        raise RuntimeError(f"Failed to parse Callgrind events/summary from {cg_path}")

    counts = {name: (vals[idx] if idx < len(vals) else 0) for idx, name in enumerate(events)}
    required = ("Ir", "I1mr", "D1mr", "D1mw", "ILmr", "DLmr", "DLmw")
    missing = [k for k in required if k not in counts]
    if missing:
        raise RuntimeError(f"Callgrind output missing required cache events {missing}; found {events}")

    ir = counts["Ir"]
    l1_misses = counts["I1mr"] + counts["D1mr"] + counts["D1mw"]
    ll_misses = counts["ILmr"] + counts["DLmr"] + counts["DLmw"]
    weighted_cost = ir + 10 * l1_misses + 100 * ll_misses

    return {
        "weighted_cost": weighted_cost,
        "ir": ir,
        "l1_misses": l1_misses,
        "ll_misses": ll_misses,
        "i1mr": counts["I1mr"],
        "d1mr": counts["D1mr"],
        "d1mw": counts["D1mw"],
        "ilmr": counts["ILmr"],
        "dlmr": counts["DLmr"],
        "dlmw": counts["DLmw"],
    }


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


def run_ct_verify(ch_dir: Path, harness: Path) -> None:
    ct_cmd = [
        "valgrind",
        "--tool=memcheck",
        "--error-exitcode=42",
        "--track-origins=yes",
        "--leak-check=no",
        str(harness),
        "--mode=ct",
    ]
    rc, out, err = run_cmd(ct_cmd, cwd=ch_dir, timeout_s=120)
    if rc != 0:
        raise RuntimeError(
            f"Constant-time Memcheck taint violation detected (exit={rc}):\n{out}\n{err}"
        )
    res = parse_last_json_line(out)
    if res.get("status") != "PASS":
        raise RuntimeError(f"Constant-time verify status not PASS: {res}")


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

    if cfg.get("constant_time"):
        run_ct_verify(ch_dir, harness)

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
            *CALLGRIND_CACHE_FLAGS,
            "--collect-atstart=no",
            f"--toggle-collect={cfg['symbol']}",
            f"--callgrind-out-file={cg_path}",
            str(harness),
            "--mode=callgrind",
        ]
        rc, out, err = run_cmd(cg_cmd, cwd=ch_dir, timeout_s=240)
        if rc != 0:
            raise RuntimeError(f"Valgrind Callgrind failed:\n{out}\n{err}")
        cg_res = parse_last_json_line(out)
        cg_stats = parse_callgrind_stats(cg_path)
    finally:
        cg_path.unlink(missing_ok=True)

    if cg_stats["ir"] <= 0:
        raise RuntimeError(f"Callgrind collected 0 instructions for symbol {cfg['symbol']}")

    if cg_res.get("checksum") != bench_res.get("checksum"):
        raise RuntimeError(
            f"Checksum mismatch between bench ({bench_res.get('checksum')}) and callgrind ({cg_res.get('checksum')})"
        )

    metrics = {
        "weighted_cost": cg_stats["weighted_cost"],
        "ir": cg_stats["ir"],
        "l1_misses": cg_stats["l1_misses"],
        "ll_misses": cg_stats["ll_misses"],
        "i1mr": cg_stats["i1mr"],
        "d1mr": cg_stats["d1mr"],
        "d1mw": cg_stats["d1mw"],
        "ilmr": cg_stats["ilmr"],
        "dlmr": cg_stats["dlmr"],
        "dlmw": cg_stats["dlmw"],
        "median_ns": int(bench_res["median_ns"]),
        "min_ns": int(bench_res["min_ns"]),
        "max_ns": int(bench_res["max_ns"]),
        "peak_rss_kb": int(bench_res["peak_rss_kb"]),
    }
    if "gflops" in bench_res:
        metrics["gflops"] = float(bench_res["gflops"])
    if "ns_per_ntt" in bench_res:
        metrics["ns_per_ntt"] = float(bench_res["ns_per_ntt"])
    if "ns_per_perm" in bench_res:
        metrics["ns_per_perm"] = float(bench_res["ns_per_perm"])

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
    toolchain = get_toolchain_info()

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
        "schema_version": SCHEMA_VERSION,
        "challenge": challenge,
        "handle": handle,
        "solution_sha256": sol_sha256,
        "checksum": checksum,
        "primary_metric": cfg["primary"],
        "primary_value": primary_val,
        "metrics": metrics,
        "toolchain": toolchain,
    }
    if cfg.get("constant_time"):
        receipt_core["constant_time"] = "PASS"

    receipt_sha256 = sha256_bytes(
        json.dumps(receipt_core, sort_keys=True, separators=(",", ":")).encode("utf-8")
    )

    receipt = {
        "schema_version": SCHEMA_VERSION,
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
        "toolchain": toolchain,
        "runner": f"{platform.system()}-{toolchain['arch']}",
        "verified_at": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    }

    if cfg.get("constant_time"):
        receipt["constant_time"] = "PASS"

    payload = json.dumps(receipt, indent=2)
    if args.output:
        Path(args.output).write_text(payload + "\n", encoding="utf-8")
    print(payload)
    return 0


if __name__ == "__main__":
    sys.exit(main())

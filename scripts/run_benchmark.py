#!/usr/bin/env python3
from __future__ import annotations
import os
try:
    from scripts.fuzz_gate import get_fuzz_seed, run_local_perf
except ImportError:
    from fuzz_gate import get_fuzz_seed, run_local_perf
os.environ.setdefault('STRASSEN_FUZZ_SEED', str(get_fuzz_seed()))
"""Verify correctness (ASan/UBSan + checksum) and benchmark a Strassen submission."""


import argparse
import datetime as dt
import hashlib
import json
import os
import platform
import shlex
import shutil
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

X86_ONLY_FLAG_PREFIXES = (
    "-mavx", "-msse", "-mfma", "-mpclmul", "-mbmi", "-mpopcnt",
    "-maes", "-msha", "-march=x86-64", "-march=haswell", "-march=skylake",
)

LOCAL_FALLBACK_NOTICE = (
    "Local correctness passed. Valgrind is Linux-only, so open a Pull Request "
    "and GitHub Actions will run your official x86_64 Callgrind and constant-time score automatically."
)

CHALLENGE_CONFIG = {
    "01-matmul-f32": {
        "kind": "c",
        "tier": "GOLD",
        "title": "AI Matrix Math",
        "solution_file": "solution.c",
        "symbol": "strassen_matmul_f32",
        "math_lib": True,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "02-aes-sbox-circuit": {
        "kind": "circuit",
        "tier": "GOLD",
        "title": "HTTPS Encryption Gate",
        "solution_file": "solution.circuit",
        "symbol": "",
        "math_lib": False,
        "primary": "gate_count",
        "secondary": "and_count",
        "tertiary": "circuit_depth",
    },
    "03-pqc-ntt-mlkem": {
        "kind": "c",
        "tier": "GOLD",
        "title": "Quantum-Safe Web Lock",
        "solution_file": "solution.c",
        "symbol": "strassen_mlkem_ntt",
        "constant_time": True,
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "04-keccak-f1600": {
        "kind": "c",
        "tier": "GOLD",
        "title": "SHA-3 Data Fingerprint",
        "solution_file": "solution.c",
        "symbol": "strassen_keccak_f1600",
        "constant_time": True,
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "05-rmsnorm-f32": {
        "kind": "c",
        "tier": "PURPLE",
        "title": "AI Layer Normalizer",
        "solution_file": "solution.c",
        "symbol": "strassen_rmsnorm_f32",
        "math_lib": True,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "06-chacha20-block": {
        "kind": "c",
        "tier": "PURPLE",
        "title": "Mobile & VPN Encryption",
        "solution_file": "solution.c",
        "symbol": "strassen_chacha20_block",
        "constant_time": True,
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "07-utf8-validate": {
        "kind": "c",
        "tier": "PURPLE",
        "title": "Web Text Checker",
        "solution_file": "solution.c",
        "symbol": "strassen_utf8_validate",
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "08-radix-sort-u32": {
        "kind": "c",
        "tier": "GREEN",
        "title": "High-Speed Number Sorter",
        "solution_file": "solution.c",
        "symbol": "strassen_radix_sort_u32",
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "09-base64-encode": {
        "kind": "c",
        "tier": "GREEN",
        "title": "Web Data Encoder",
        "solution_file": "solution.c",
        "symbol": "strassen_base64_encode",
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
    "10-crc32c": {
        "kind": "c",
        "tier": "GREEN",
        "title": "Storage Error Checker",
        "solution_file": "solution.c",
        "symbol": "strassen_crc32c",
        "math_lib": False,
        "primary": "weighted_cost",
        "secondary": "median_ns",
        "tertiary": "peak_rss_kb",
    },
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def detect_arch() -> str:
    raw = (platform.machine() or "unknown").lower()
    if raw in ("amd64", "x86_64"):
        return "x86_64"
    if raw in ("arm64", "aarch64"):
        return "arm64"
    return raw


def detect_compiler() -> str | None:
    env_cc = os.environ.get("CC", "").strip()
    candidates = [env_cc] if env_cc else []
    candidates.extend(["cc", "gcc", "clang"])
    for cand in candidates:
        if not cand:
            continue
        found = shutil.which(cand)
        if found:
            return found
    return None


def safe_arch_flags(arch: str) -> list[str]:
    raw = os.environ.get("ARCH_FLAGS", "").strip()
    if not raw:
        return []
    flags = shlex.split(raw)
    if arch == "x86_64":
        return flags
    filtered = [f for f in flags if not f.startswith(X86_ONLY_FLAG_PREFIXES)]
    if len(filtered) != len(flags):
        print(
            f"NOTE: Skipping x86-only ARCH_FLAGS on {arch} for portable local verification.",
            file=sys.stderr,
        )
    return filtered


def has_valgrind(force_local: bool = False) -> bool:
    if force_local:
        return False
    if os.environ.get("STRASSEN_SKIP_VALGRIND", "").strip().lower() in {"1", "true", "yes"}:
        return False
    if platform.system() != "Linux":
        return False
    return shutil.which("valgrind") is not None


def run_cmd(cmd: list[str], cwd: Path, timeout_s: int = 120, env: dict[str, str] | None = None) -> tuple[int, str, str]:
    try:
        proc = subprocess.run(
            cmd,
            cwd=str(cwd),
            env=env,
            capture_output=True,
            text=True,
            timeout=timeout_s,
        )
        return proc.returncode, proc.stdout, proc.stderr
    except subprocess.TimeoutExpired:
        raise RuntimeError(
            f"Command timed out after {timeout_s}s (possible infinite loop or excessive runtime): {' '.join(cmd[:3])}"
        ) from None
    except FileNotFoundError:
        raise RuntimeError(f"Required executable not found: {cmd[0]}") from None


def parse_last_json_line(output: str) -> dict:
    for line in reversed(output.splitlines()):
        stripped = line.strip()
        if stripped.startswith("{") and stripped.endswith("}"):
            return json.loads(stripped)
    raise RuntimeError(f"Expected JSON line in harness output, got:\n{output}")


def get_toolchain_info(compiler: str | None, valgrind_available: bool) -> dict[str, str]:
    def first_line(cmd: list[str]) -> str:
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
            raw = (proc.stdout or proc.stderr or "").strip()
            return raw.splitlines()[0].strip() if raw else "unknown"
        except Exception:
            return "unknown"

    cc_ver = first_line([compiler, "--version"]) if compiler else "missing"
    vg_ver = first_line(["valgrind", "--version"]) if valgrind_available else "unavailable"
    return {
        "gcc": cc_ver,
        "valgrind": vg_ver,
        "arch": detect_arch(),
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


def run_sanitizer_verify(
    compiler: str,
    ch_dir: Path,
    sol_path: Path,
    arch_flags: list[str],
    require_sanitizers: bool,
) -> str:
    suffix = ".exe" if platform.system() == "Windows" else ""
    with tempfile.TemporaryDirectory(prefix="strassen_asan_") as tmpdir:
        asan_bin = Path(tmpdir) / f"harness_asan{suffix}"
        cmd = [
            compiler, "-std=c17", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-fno-fast-math",
            *arch_flags,
            "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
            "harness.c", str(sol_path.resolve()), "-o", str(asan_bin),
        ]
        if platform.system() != "Windows":
            cmd.append("-lm")

        rc, out, err = run_cmd(cmd, cwd=ch_dir, timeout_s=60)
        if rc != 0:
            combined = f"{out}\n{err}"
            missing_rt = any(
                tok in combined.lower()
                for tok in ("cannot find -lasan", "cannot find -lubsan", "libasan", "unsupported option", "sanitizer")
            )
            if not require_sanitizers and missing_rt:
                print(
                    "NOTE: ASan/UBSan runtime not available in this local toolchain; skipping local sanitizer pass (CI enforces ASan/UBSan on Linux).",
                    file=sys.stderr,
                )
                return "SKIPPED_LOCAL"
            raise RuntimeError(f"Sanitizer build failed:\n{out}\n{err}")

        san_env = os.environ.copy()
        san_env["ASAN_OPTIONS"] = "detect_leaks=0:halt_on_error=1"
        san_env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
        rc, out, err = run_cmd([str(asan_bin), "--mode=verify"], cwd=ch_dir, timeout_s=60, env=san_env)
        if rc != 0:
            raise RuntimeError(f"ASan/UBSan verification failed:\n{out}\n{err}")
        res = parse_last_json_line(out)
        if res.get("status") != "PASS":
            raise RuntimeError(f"Sanitizer verify status not PASS: {res}")
        return "PASS"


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


def benchmark_c(
    challenge: str,
    sol_path: Path,
    cfg: dict,
    compiler: str,
    use_valgrind: bool,
    require_official: bool,
) -> tuple[dict, str, str]:
    ch_dir = ROOT / "challenges" / challenge
    arch = detect_arch()
    arch_flags = safe_arch_flags(arch)

    san_status = run_sanitizer_verify(
        compiler=compiler,
        ch_dir=ch_dir,
        sol_path=sol_path,
        arch_flags=arch_flags,
        require_sanitizers=(require_official or platform.system() == "Linux"),
    )

    suffix = ".exe" if platform.system() == "Windows" else ""
    with tempfile.TemporaryDirectory(prefix="strassen_build_") as tmpdir:
        harness = Path(tmpdir) / f"harness{suffix}"
        build_cmd = [
            compiler, "-std=c17", "-O3", "-Wall", "-Wextra", "-Werror", "-fno-fast-math",
            *arch_flags, "-g",
            "harness.c", str(sol_path.resolve()), "-o", str(harness),
        ]
        if cfg.get("math_lib") and platform.system() != "Windows":
            build_cmd.append("-lm")

        rc, out, err = run_cmd(build_cmd, cwd=ch_dir, timeout_s=60)
        if rc != 0:
            raise RuntimeError(f"Compilation failed:\n{out}\n{err}")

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

        if not use_valgrind:
            metrics = {
                "median_ns": int(bench_res["median_ns"]),
                "min_ns": int(bench_res["min_ns"]),
                "max_ns": int(bench_res["max_ns"]),
                "peak_rss_kb": int(bench_res["peak_rss_kb"]),
                "sanitizers": san_status,
            }
            if "gflops" in bench_res:
                metrics["gflops"] = float(bench_res["gflops"])
            if "ns_per_ntt" in bench_res:
                metrics["ns_per_ntt"] = float(bench_res["ns_per_ntt"])
            if "ns_per_perm" in bench_res:
                metrics["ns_per_perm"] = float(bench_res["ns_per_perm"])
            return metrics, str(bench_res["checksum"]), "LOCAL_PASS"

        if cfg.get("constant_time"):
            run_ct_verify(ch_dir, harness)

        cg_path = Path(tmpdir) / "callgrind.out"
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

    return metrics, str(bench_res["checksum"]), "VERIFIED"


def benchmark_circuit(challenge: str, sol_path: Path, compiler: str) -> tuple[dict, str, str]:
    ch_dir = ROOT / "challenges" / challenge
    suffix = ".exe" if platform.system() == "Windows" else ""

    with tempfile.TemporaryDirectory(prefix="strassen_circuit_") as tmpdir:
        verifier = Path(tmpdir) / f"verifier{suffix}"
        rc, out, err = run_cmd(
            [compiler, "-std=c17", "-O3", "-Wall", "-Wextra", "-Werror", "verifier.c", "-o", str(verifier)],
            cwd=ch_dir,
            timeout_s=60,
        )
        if rc != 0:
            raise RuntimeError(f"Verifier build failed:\n{out}\n{err}")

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
    return metrics, str(res["checksum"]), "VERIFIED"


def print_challenge_list() -> None:
    print(f"{'ID':22s} {'TIER':8s} {'FILE':18s} {'CT':4s} TITLE")
    print("-" * 78)
    for cid, cfg in sorted(CHALLENGE_CONFIG.items()):
        ct = "yes" if cfg.get("constant_time") else "no"
        print(f"{cid:22s} {cfg['tier']:8s} {cfg['solution_file']:18s} {ct:4s} {cfg['title']}")


def resolve_submission_path(args: argparse.Namespace) -> Path | None:
    if args.submission:
        sub_p = Path(args.submission)
        if args.challenge and not sub_p.exists():
            candidate = ROOT / "submissions" / args.challenge / args.submission
            if candidate.exists():
                sub_p = candidate
        return sub_p.resolve()
    if args.submission_dir:
        return Path(args.submission_dir).resolve()
    return None


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Verify correctness and benchmark a Strassen submission (Linux, macOS, Windows/WSL).",
        epilog=(
            "Examples:\n"
            "  python3 scripts/run_benchmark.py --list\n"
            "  python3 scripts/run_benchmark.py submissions/01-matmul-f32/baseline\n"
            "  python3 scripts/run_benchmark.py --challenge 01-matmul-f32 --submission submissions/01-matmul-f32/baseline"
        ),
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("submission_dir", nargs="?", default=None, help="Path like submissions/<challenge>/<handle>")
    parser.add_argument("--list", action="store_true", help="List all 10 active Strassen challenges and exit")
    parser.add_argument("--challenge", default=None, help="Target challenge ID (optional when passing --submission)")
    parser.add_argument("--submission", default=None, help="Submission directory path or handle")
    parser.add_argument("--output", "-o", default=None, help="Optional path to write JSON receipt")
    parser.add_argument("--local-only", action="store_true", help="Force local correctness + wall-clock mode without Valgrind")
    parser.add_argument("--require-official", action="store_true", help="Require Linux Valgrind Callgrind + Memcheck CT scoring (used in CI)")
    args = parser.add_argument('--perf', action='store_true', help='Report local perf stat cycles/IPC') or parser.parse_args()

    if args.list:
        print_challenge_list()
        return 0

    sub_path = resolve_submission_path(args)
    if sub_path is None:
        parser.print_help(sys.stderr)
        return 2

    try:
        rel_parts = sub_path.relative_to(ROOT).parts
    except ValueError:
        print(
            f"ERROR: Submission path must be inside this repository under submissions/<challenge>/<handle>, got: {sub_path}",
            file=sys.stderr,
        )
        return 1

    if len(rel_parts) != 3 or rel_parts[0] != "submissions":
        print(
            f"ERROR: Submission must be at submissions/<challenge>/<handle>, got: {Path(*rel_parts)}",
            file=sys.stderr,
        )
        return 1

    challenge, handle = rel_parts[1], rel_parts[2]
    if args.challenge and args.challenge != challenge:
        print(
            f"ERROR: --challenge '{args.challenge}' does not match submission directory challenge '{challenge}'.",
            file=sys.stderr,
        )
        return 1

    if challenge not in CHALLENGE_CONFIG:
        print(
            f"ERROR: Unknown challenge '{challenge}'. Run --list to see valid challenge IDs.",
            file=sys.stderr,
        )
        return 1

    compiler = detect_compiler()
    if not compiler:
        print(
            "ERROR: No C compiler (cc, gcc, or clang) found in PATH. "
            "On macOS run 'xcode-select --install'; on Linux/WSL run 'sudo apt install build-essential'.",
            file=sys.stderr,
        )
        return 1

    if platform.system() == "Windows" and CHALLENGE_CONFIG[challenge]["kind"] == "c":
        print(
            "NOTE: Native Windows detected. For best results with POSIX timing headers, run inside WSL2 (Ubuntu) or open a PR for automatic Linux CI scoring.",
            file=sys.stderr,
        )

    rc, out, err = run_cmd(
        [sys.executable, str(ROOT / "scripts" / "check_submission.py"), str(sub_path.relative_to(ROOT))],
        cwd=ROOT,
        timeout_s=60,
    )
    if rc != 0:
        print(f"SUBMISSION CHECK FAILED:\n{out}{err}", file=sys.stderr)
        return 1

    cfg = CHALLENGE_CONFIG[challenge]
    meta = json.loads((sub_path / "meta.json").read_text(encoding="utf-8"))
    sol_path = sub_path / cfg["solution_file"]
    sol_sha256 = sha256_bytes(sol_path.read_bytes())

    use_valgrind = has_valgrind(force_local=args.local_only)
    if cfg["kind"] == "c" and args.require_official and not use_valgrind:
        print(
            "ERROR: --require-official set, but Linux Valgrind is unavailable in this environment.",
            file=sys.stderr,
        )
        return 1

    toolchain = get_toolchain_info(compiler, use_valgrind)

    try:
        if cfg["kind"] == "c":
            metrics, checksum, status = benchmark_c(
                challenge=challenge,
                sol_path=sol_path,
                cfg=cfg,
                compiler=compiler,
                use_valgrind=use_valgrind,
                require_official=args.require_official,
            )
        else:
            metrics, checksum, status = benchmark_circuit(challenge, sol_path, compiler)
    except Exception as exc:
        print(f"BENCHMARK FAILED: {exc}", file=sys.stderr)
        return 1

    if status == "LOCAL_PASS":
        local_receipt = {
            "schema_version": SCHEMA_VERSION,
            "status": "LOCAL_PASS",
            "challenge": challenge,
            "handle": handle,
            "author_type": meta["author_type"],
            "model_or_team": meta["model_or_team"],
            "approach": meta["approach"],
            "repo_url": meta.get("repo_url", ""),
            "metrics": metrics,
            "checksum": checksum,
            "solution_sha256": sol_sha256,
            "toolchain": toolchain,
            "runner": f"{platform.system()}-{toolchain['arch']}",
            "verified_at": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "notice": LOCAL_FALLBACK_NOTICE,
        }
        payload = json.dumps(local_receipt, indent=2)
        if args.output:
            Path(args.output).write_text(payload + "\n", encoding="utf-8")
        print(payload)
        print(f"\n{LOCAL_FALLBACK_NOTICE}", file=sys.stderr)
        return 0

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
        "repo_url": meta.get("repo_url", ""),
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

    if meta.get("upstream_pr", "").strip():
        receipt["upstream_pr"] = meta["upstream_pr"].strip()

    if cfg.get("constant_time"):
        receipt["constant_time"] = "PASS"

    payload = json.dumps(receipt, indent=2)
    if args.output:
        Path(args.output).write_text(payload + "\n", encoding="utf-8")
    print(payload)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
import os, random, shutil, subprocess

DEFAULT_DEV_SEED = 0x57A55E11

def get_fuzz_seed() -> int:
    raw = os.environ.get("STRASSEN_FUZZ_SEED", "").strip()
    if not raw:
        return DEFAULT_DEV_SEED
    try:
        return int(raw, 0)
    except ValueError:
        return abs(hash(raw)) & 0xFFFFFFFF

def generate_edge_sizes(rng: random.Random, count: int = 1024) -> list[int]:
    fixed = [0, 1, 2, 3, 5, 7, 13, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 255, 257, 1021, 1024, 1025]
    out = list(fixed)
    while len(out) < count:
        out.append(rng.randint(1, 4096))
    return out

def run_local_perf(cmd: list[str]) -> None:
    if not shutil.which("perf"):
        print("[perf] perf binary not installed; skipping PMU counters.")
        return
    res = subprocess.run(["perf", "stat", "-e", "cycles,instructions", "--"] + cmd, capture_output=True, text=True, check=False)
    if res.returncode != 0 or "<not supported>" in res.stderr:
        print("[perf] PMU counters unavailable in VM/WSL; Callgrind remains authoritative.")
    else:
        print("[perf] Local Hardware Counters:\n" + res.stderr.strip())

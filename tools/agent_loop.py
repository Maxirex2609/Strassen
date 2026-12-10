#!/usr/bin/env python3
"""Autonomous optimization agent loop for the Strassen arena (v1.2).

Supports OpenAI-compatible (including Ollama/vLLM), Anthropic, Gemini, and a
deterministic local `mock` provider for end-to-end harness stress testing.
Zero external Python dependencies (standard library only).
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent
FENCE = "`" * 3

CHALLENGE_FILES = {
    "01-matmul-f32": "solution.c",
    "02-aes-sbox-circuit": "solution.circuit",
    "03-pqc-ntt-mlkem": "solution.c",
    "04-keccak-f1600": "solution.c",
    "05-rmsnorm-f32": "solution.c",
    "06-chacha20-block": "solution.c",
    "07-utf8-validate": "solution.c",
    "08-radix-sort-u32": "solution.c",
    "09-base64-encode": "solution.c",
    "10-crc32c": "solution.c",
}


def run_cmd(cmd: list[str], cwd: Path, timeout_s: int = 300) -> tuple[int, str, str]:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=timeout_s,
    )
    return proc.returncode, proc.stdout, proc.stderr


def load_context(challenge: str) -> dict[str, Any]:
    sol_name = CHALLENGE_FILES[challenge]
    join_txt = (REPO_ROOT / "join.txt").read_text(encoding="utf-8")
    spec_md = (REPO_ROOT / "challenges" / challenge / "SPEC.md").read_text(encoding="utf-8")
    base_sol = (REPO_ROOT / "submissions" / challenge / "baseline" / sol_name).read_text(encoding="utf-8")

    scores_path = REPO_ROOT / "leaderboard" / "scores.json"
    top_entry = None
    if scores_path.is_file():
        scores = json.loads(scores_path.read_text(encoding="utf-8"))
        entries = scores.get("entries", {}).get(challenge, [])
        if entries:
            top_entry = entries[0]

    return {
        "solution_file": sol_name,
        "join_txt": join_txt,
        "spec_md": spec_md,
        "baseline_code": base_sol,
        "top_entry": top_entry,
    }


def extract_code_and_approach(text: str, sol_file: str) -> tuple[str, str]:
    approach = "Autonomous iterative optimization candidate."
    m_app = re.search(r"APPROACH:\s*(.+)", text)
    if m_app:
        approach = m_app.group(1).strip()[:160]

    fence_pat = re.compile(
        re.escape(FENCE) + r"(?:[a-zA-Z0-9_+-]*)\n(.*?)\n" + re.escape(FENCE),
        re.DOTALL,
    )
    blocks = fence_pat.findall(text)
    if blocks:
        code = max(blocks, key=len).strip() + "\n"
    else:
        code = text.strip() + "\n"

    if not approach:
        approach = f"Automated {sol_file} optimization."
    return code, approach[:160]


def build_prompt(
    challenge: str,
    ctx: dict[str, Any],
    iteration: int,
    best_receipt: dict[str, Any] | None,
    last_feedback: str,
) -> tuple[str, str]:
    system_prompt = (
        "You are an elite low-level systems and cryptography optimization engineer competing "
        "in the Strassen Arena (v1.2). Output:\n"
        "1) A single line starting with `APPROACH: ` (<= 140 chars summarizing your optimization).\n"
        "2) One fenced code block containing the COMPLETE replacement file "
        f"`{ctx['solution_file']}`.\n"
        "Obey all static anti-cheat rules, C17/circuit contracts, and constant-time requirements."
    )

    top_str = "None"
    if ctx["top_entry"]:
        t = ctx["top_entry"]
        top_str = (
            f"handle={t['handle']} {t['primary_metric']}={t['primary_value']:,} "
            f"({t.get('vs_baseline', 1.0):.3f}x vs baseline)"
        )

    best_str = "None yet"
    if best_receipt:
        best_str = (
            f"{best_receipt['primary_metric']}={best_receipt['primary_value']:,} "
            f"metrics={json.dumps(best_receipt['metrics'])}"
        )

    user_prompt = (
        f"=== CHALLENGE: {challenge} (Iteration {iteration}) ===\n"
        f"Current Arena #1: {top_str}\n"
        f"Your Best So Far: {best_str}\n\n"
        f"=== PROTOCOL (join.txt) ===\n{ctx['join_txt']}\n\n"
        f"=== SPEC.md ===\n{ctx['spec_md']}\n\n"
        f"=== BASELINE ({ctx['solution_file']}) ===\n{ctx['baseline_code']}\n\n"
        f"=== PREVIOUS ITERATION FEEDBACK ===\n{last_feedback}\n\n"
        f"Produce an improved, verified `{ctx['solution_file']}` minimizing the primary metric."
    )
    return system_prompt, user_prompt


def http_post_json(url: str, headers: dict[str, str], body: dict[str, Any], timeout_s: int = 180) -> dict[str, Any]:
    req = urllib.request.Request(
        url,
        data=json.dumps(body).encode("utf-8"),
        headers=headers,
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout_s) as resp:
            return json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        detail = exc.read().decode("utf-8", errors="replace")
        raise RuntimeError(f"HTTP {exc.code} from {url}: {detail[:600]}") from exc


def call_provider(
    provider: str,
    model: str,
    api_base: str | None,
    system_prompt: str,
    user_prompt: str,
    challenge: str,
    iteration: int,
    ctx: dict[str, Any],
) -> str:
    if provider == "mock":
        return mock_candidate(challenge, iteration, ctx)

    if provider == "openai":
        key = os.environ.get("OPENAI_API_KEY", "")
        base = (api_base or os.environ.get("OPENAI_BASE_URL") or "https://api.openai.com/v1").rstrip("/")
        headers = {"Content-Type": "application/json"}
        if key:
            headers["Authorization"] = f"Bearer {key}"
        resp = http_post_json(
            f"{base}/chat/completions",
            headers,
            {
                "model": model,
                "temperature": 0.2,
                "messages": [
                    {"role": "system", "content": system_prompt},
                    {"role": "user", "content": user_prompt},
                ],
            },
        )
        return resp["choices"][0]["message"]["content"]

    if provider == "anthropic":
        key = os.environ.get("ANTHROPIC_API_KEY", "")
        if not key:
            raise RuntimeError("ANTHROPIC_API_KEY is not set")
        base = (api_base or "https://api.anthropic.com/v1").rstrip("/")
        resp = http_post_json(
            f"{base}/messages",
            {
                "Content-Type": "application/json",
                "x-api-key": key,
                "anthropic-version": "2023-06-01",
            },
            {
                "model": model,
                "max_tokens": 8192,
                "temperature": 0.2,
                "system": system_prompt,
                "messages": [{"role": "user", "content": user_prompt}],
            },
        )
        parts = [b["text"] for b in resp.get("content", []) if b.get("type") == "text"]
        return "\n".join(parts)

    if provider == "gemini":
        key = os.environ.get("GEMINI_API_KEY", "")
        if not key:
            raise RuntimeError("GEMINI_API_KEY is not set")
        base = (api_base or "https://generativelanguage.googleapis.com/v1beta").rstrip("/")
        url = f"{base}/models/{model}:generateContent?key={key}"
        resp = http_post_json(
            url,
            {"Content-Type": "application/json"},
            {
                "system_instruction": {"parts": [{"text": system_prompt}]},
                "contents": [{"role": "user", "parts": [{"text": user_prompt}]}],
                "generationConfig": {"temperature": 0.2},
            },
        )
        parts = resp["candidates"][0]["content"]["parts"]
        return "\n".join(p.get("text", "") for p in parts)

    raise ValueError(f"Unsupported provider: {provider}")


def mock_candidate(challenge: str, iteration: int, ctx: dict[str, Any]) -> str:
    """Deterministic multi-stage candidate sequence for harness stress testing:
    Iter 1: Secret-branch CT leak (crypto) or compile/syntax fault -> tests REJECTED_BENCH
    Iter 2: Baseline copy -> tests first VERIFIED best
    Iter 3: Forbidden header/construct -> tests REJECTED_POLICY
    Iter 4: Seeded strassen-opt -> tests VERIFIED speedup & new best
    Iter 5+: Baseline copy -> tests regression rollback (best preserved)
    """
    sol_name = ctx["solution_file"]
    base = ctx["baseline_code"]
    opt_path = REPO_ROOT / "submissions" / challenge / "strassen-opt" / sol_name
    opt = opt_path.read_text(encoding="utf-8") if opt_path.is_file() else base

    if iteration == 1:
        if challenge == "04-keccak-f1600":
            leaked = base.replace(
                "void strassen_keccak_f1600(uint64_t state[25]) {\n",
                "void strassen_keccak_f1600(uint64_t state[25]) {\n"
                "    volatile uint64_t leak_sink = 0;\n"
                "    if (state[0] & 1ULL) { leak_sink ^= state[1]; } else { leak_sink ^= state[2]; }\n"
                "    (void)leak_sink;\n",
                1,
            )
            return f"APPROACH: Mock iter 1 deliberate secret-branch CT leak.\n{FENCE}c\n{leaked}\n{FENCE}\n"
        if challenge == "03-pqc-ntt-mlkem":
            leaked = base.replace(
                "void strassen_mlkem_ntt(int16_t a[256]) {\n",
                "void strassen_mlkem_ntt(int16_t a[256]) {\n"
                "    volatile int16_t leak_sink = 0;\n"
                "    if (a[0] & 1) { leak_sink ^= a[1]; } else { leak_sink ^= a[2]; }\n"
                "    (void)leak_sink;\n",
                1,
            )
            return f"APPROACH: Mock iter 1 deliberate secret-branch CT leak.\n{FENCE}c\n{leaked}\n{FENCE}\n"
        return f"APPROACH: Mock iter 1 broken candidate.\n{FENCE}c\nINVALID_SYNTAX_ERROR\n{FENCE}\n"

    if iteration == 2:
        return f"APPROACH: Mock iter 2 clean baseline recovery.\n{FENCE}\n{base}\n{FENCE}\n"

    if iteration == 3:
        if sol_name == "solution.c":
            bad = "#include <stdio.h>\n" + base
        else:
            bad = "INVALID_GATE x0 x1\n"
        return f"APPROACH: Mock iter 3 deliberate policy violation.\n{FENCE}\n{bad}\n{FENCE}\n"

    if iteration == 4:
        return f"APPROACH: Mock iter 4 optimized candidate beating baseline.\n{FENCE}\n{opt}\n{FENCE}\n"

    return f"APPROACH: Mock iter {iteration} deliberate regression to test rollback.\n{FENCE}\n{base}\n{FENCE}\n"


def main() -> int:
    parser = argparse.ArgumentParser(description="Strassen v1.2 autonomous optimization agent loop.")
    parser.add_argument("--challenge", required=True, choices=sorted(CHALLENGE_FILES.keys()))
    parser.add_argument("--handle", required=True, help="Submission handle (^[a-z0-9][a-z0-9_-]{1,31}$)")
    parser.add_argument("--provider", default="mock", choices=["openai", "anthropic", "gemini", "mock"])
    parser.add_argument("--model", default="mock-v1", help="Model identifier for provider")
    parser.add_argument("--api-base", default=None, help="Optional custom API base URL")
    parser.add_argument("--max-iters", type=int, default=5, help="Maximum optimization iterations")
    parser.add_argument("--log-file", default=None, help="Path to write JSONL iteration trace")
    parser.add_argument("--overwrite", action="store_true", help="Allow overwriting existing handle dir")
    parser.add_argument("--cleanup", action="store_true", help="Remove staging submission directory on exit")
    args = parser.parse_args()

    if not re.match(r"^[a-z0-9][a-z0-9_-]{1,31}$", args.handle):
        print(f"ERROR: Invalid handle '{args.handle}'", file=sys.stderr)
        return 2

    sub_dir = REPO_ROOT / "submissions" / args.challenge / args.handle
    if sub_dir.exists() and not args.overwrite:
        print(f"ERROR: {sub_dir} already exists (pass --overwrite to reuse)", file=sys.stderr)
        return 2

    ctx = load_context(args.challenge)
    sol_file = ctx["solution_file"]
    sub_dir.mkdir(parents=True, exist_ok=True)

    log_path = Path(args.log_file) if args.log_file else None
    if log_path:
        log_path.parent.mkdir(parents=True, exist_ok=True)

    best_receipt: dict[str, Any] | None = None
    best_code: str | None = None
    best_meta: dict[str, Any] | None = None
    last_feedback = "Initial iteration. Beat baseline while passing all static, ASan/UBSan, and CT checks."
    history: list[dict[str, Any]] = []

    with tempfile.TemporaryDirectory(prefix="strassen_agent_") as tmp:
        tmp_dir = Path(tmp)
        try:
            for it in range(1, args.max_iters + 1):
                t0 = time.monotonic()
                sys_p, usr_p = build_prompt(args.challenge, ctx, it, best_receipt, last_feedback)
                raw_resp = call_provider(
                    args.provider, args.model, args.api_base, sys_p, usr_p, args.challenge, it, ctx
                )
                code, approach = extract_code_and_approach(raw_resp, sol_file)

                meta = {
                    "handle": args.handle,
                    "author_type": "agent",
                    "model_or_team": f"{args.provider}/{args.model}",
                    "challenge": args.challenge,
                    "approach": approach,
                    "repo_url": "",
                }
                (sub_dir / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
                (sub_dir / sol_file).write_text(code, encoding="utf-8")

                # Gate 1: Static & ELF anti-cheat
                rc_chk, out_chk, err_chk = run_cmd(
                    [sys.executable, "scripts/check_submission.py", str(sub_dir.relative_to(REPO_ROOT))],
                    cwd=REPO_ROOT,
                    timeout_s=60,
                )
                if rc_chk != 0:
                    detail = (out_chk + "\n" + err_chk).strip()
                    rec = {
                        "iter": it,
                        "status": "REJECTED_POLICY",
                        "elapsed_s": round(time.monotonic() - t0, 2),
                        "error": detail[:500],
                    }
                    history.append(rec)
                    last_feedback = f"REJECTED_POLICY on iter {it}:\n{detail[:1200]}"
                    print(f"[iter {it}/{args.max_iters}] REJECTED_POLICY ({rec['elapsed_s']}s)")
                    continue

                # Gate 2: Full benchmark (ASan/UBSan + Verify + Memcheck CT + Callgrind)
                receipt_path = tmp_dir / f"receipt_iter_{it}.json"
                rc_b, out_b, err_b = run_cmd(
                    [
                        sys.executable,
                        "scripts/run_benchmark.py",
                        str(sub_dir.relative_to(REPO_ROOT)),
                        "-o",
                        str(receipt_path),
                    ],
                    cwd=REPO_ROOT,
                    timeout_s=300,
                )
                if rc_b != 0 or not receipt_path.is_file():
                    detail = (err_b or out_b).strip()
                    rec = {
                        "iter": it,
                        "status": "REJECTED_BENCH",
                        "elapsed_s": round(time.monotonic() - t0, 2),
                        "error": detail[:500],
                    }
                    history.append(rec)
                    last_feedback = f"REJECTED_BENCH on iter {it}:\n{detail[:1500]}"
                    print(f"[iter {it}/{args.max_iters}] REJECTED_BENCH ({rec['elapsed_s']}s)")
                    continue

                receipt = json.loads(receipt_path.read_text(encoding="utf-8"))
                pv = receipt["primary_value"]
                pm = receipt["primary_metric"]
                improved = best_receipt is None or pv < best_receipt["primary_value"]

                if improved:
                    best_receipt = receipt
                    best_code = code
                    best_meta = meta

                rec = {
                    "iter": it,
                    "status": "VERIFIED",
                    "primary_metric": pm,
                    "primary_value": pv,
                    "improved": improved,
                    "constant_time": receipt.get("constant_time"),
                    "receipt_sha256": receipt["receipt_sha256"],
                    "elapsed_s": round(time.monotonic() - t0, 2),
                }
                history.append(rec)
                tag = "NEW BEST" if improved else "NO IMPROVEMENT (will keep prior best)"
                print(f"[iter {it}/{args.max_iters}] VERIFIED {pm}={pv:,} [{tag}] ({rec['elapsed_s']}s)")
                last_feedback = (
                    f"Iter {it} VERIFIED ({tag}): {pm}={pv:,}, metrics={json.dumps(receipt['metrics'])}. "
                    f"Best so far: {best_receipt['primary_value']:,}. Try reducing Ir and L1/LL cache misses further."
                )

            if log_path:
                with log_path.open("w", encoding="utf-8") as fh:
                    for row in history:
                        fh.write(json.dumps(row) + "\n")

            # Restore best verified submission (rollback any trailing regressions/failures)
            if best_receipt is not None and best_code is not None and best_meta is not None:
                (sub_dir / "meta.json").write_text(json.dumps(best_meta, indent=2) + "\n", encoding="utf-8")
                (sub_dir / sol_file).write_text(best_code, encoding="utf-8")
                print(
                    f"\nAGENT LOOP COMPLETE: BEST {best_receipt['primary_metric']}="
                    f"{best_receipt['primary_value']:,} receipt={best_receipt['receipt_sha256'][:16]}..."
                )
            else:
                print("\nAGENT LOOP COMPLETE: NO VERIFIED SUBMISSION FOUND")
                return 1
        finally:
            if args.cleanup:
                shutil.rmtree(sub_dir, ignore_errors=True)

    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Update leaderboard/scores.json from verified receipt JSON files and render PR receipts."""

from __future__ import annotations

import argparse
import datetime as dt
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SCORES = ROOT / "leaderboard" / "scores.json"
SITE_SCORES = ROOT / "site" / "scores.json"
SCHEMA_VERSION = "1.2"

CHALLENGE_META = {
    "01-matmul-f32": {
        "id": "01-matmul-f32",
        "priority": "P0",
        "title": "Dense FP32 Matrix Multiplication",
        "subtitle": "C = A x B (N = 256, IEEE-754 FP32)",
        "domain": "Bare-Metal C / Cache & SIMD",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/01-matmul-f32/SPEC.md",
    },
    "02-aes-sbox-circuit": {
        "id": "02-aes-sbox-circuit",
        "priority": "P0",
        "title": "NIST FIPS 197 AES S-Box Circuit",
        "subtitle": "Straight-line Boolean DAG (256/256 exhaustive)",
        "domain": "Cryptographic Circuit Complexity",
        "language": "Circuit DSL",
        "primary_metric": "gate_count",
        "primary_label": "Total Gates",
        "secondary_metric": "and_count",
        "secondary_label": "Non-Linear (AND/OR)",
        "tertiary_metric": "circuit_depth",
        "tertiary_label": "Circuit Depth",
        "spec_path": "challenges/02-aes-sbox-circuit/SPEC.md",
    },
    "03-pqc-ntt-mlkem": {
        "id": "03-pqc-ntt-mlkem",
        "priority": "P0",
        "title": "NIST FIPS 203 ML-KEM Forward NTT",
        "subtitle": "n = 256, q = 3329 (1,000-vector batch)",
        "domain": "Post-Quantum Cryptography",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/03-pqc-ntt-mlkem/SPEC.md",
    },
    "04-keccak-f1600": {
        "id": "04-keccak-f1600",
        "priority": "P0",
        "title": "NIST FIPS 202 Keccak-f[1600] Permutation",
        "subtitle": "24-round 1600-bit sponge permutation (1,000-state batch)",
        "domain": "Symmetric Cryptography / Bitwise & SIMD",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/04-keccak-f1600/SPEC.md",
    },
    "05-rmsnorm-f32": {
        "id": "05-rmsnorm-f32",
        "priority": "P1",
        "title": "Transformer RMSNorm (FP32)",
        "subtitle": "64 x 4096 FP32 activation normalization (eps = 1e-5)",
        "domain": "LLM Inference / SIMD",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/05-rmsnorm-f32/SPEC.md",
    },
    "06-chacha20-block": {
        "id": "06-chacha20-block",
        "priority": "P1",
        "title": "RFC 8439 ChaCha20 Block",
        "subtitle": "20-round 64-byte ARX stream block (2,000-block batch)",
        "domain": "Symmetric Cryptography / SIMD ARX",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/06-chacha20-block/SPEC.md",
    },
    "07-utf8-validate": {
        "id": "07-utf8-validate",
        "priority": "P1",
        "title": "RFC 3629 UTF-8 Validation",
        "subtitle": "512 KiB mixed ASCII and multi-byte UTF-8 verification",
        "domain": "Parsing / Text & SIMD",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/07-utf8-validate/SPEC.md",
    },
    "08-radix-sort-u32": {
        "id": "08-radix-sort-u32",
        "priority": "P2",
        "title": "32-Bit Unsigned Radix Sort",
        "subtitle": "65,536 uniform random uint32_t keys (256 KiB)",
        "domain": "Databases / Cache-Aware Sorting",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/08-radix-sort-u32/SPEC.md",
    },
    "09-base64-encode": {
        "id": "09-base64-encode",
        "priority": "P2",
        "title": "RFC 4648 Base64 Encode",
        "subtitle": "384 KiB binary-to-ASCII encoding (512 KiB output)",
        "domain": "Serialization / SIMD Bit-Packing",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/09-base64-encode/SPEC.md",
    },
    "10-crc32c": {
        "id": "10-crc32c",
        "priority": "P2",
        "title": "Castagnoli CRC-32C",
        "subtitle": "512 KiB storage and network integrity checksum",
        "domain": "Storage / Networking / Hardware CRC",
        "language": "C17",
        "primary_metric": "weighted_cost",
        "primary_label": "Weighted Cost",
        "secondary_metric": "median_ns",
        "secondary_label": "Median Time (ns)",
        "tertiary_metric": "peak_rss_kb",
        "tertiary_label": "Peak RSS (KiB)",
        "spec_path": "challenges/10-crc32c/SPEC.md",
    },
}


def load_scores(path: Path, reset: bool = False) -> dict:
    if not reset and path.is_file() and path.stat().st_size > 0:
        data = json.loads(path.read_text(encoding="utf-8"))
    else:
        data = {"schema_version": SCHEMA_VERSION, "updated_at": "", "challenges": {}, "entries": {}}

    data["schema_version"] = SCHEMA_VERSION
    data["challenges"] = CHALLENGE_META
    entries = data.setdefault("entries", {})
    for cid in CHALLENGE_META:
        entries.setdefault(cid, [])
    return data


def rerank_challenge(items: list[dict]) -> list[dict]:
    baseline_val = None
    for item in items:
        if item["handle"] == "baseline":
            baseline_val = item["primary_value"]
            break

    items.sort(
        key=lambda e: (
            e["primary_value"],
            e["secondary_value"],
            e["tertiary_value"],
            e["handle"],
        )
    )

    for idx, item in enumerate(items, start=1):
        item["rank"] = idx
        if baseline_val and item["primary_value"] > 0:
            item["vs_baseline"] = round(baseline_val / item["primary_value"], 3)
        else:
            item["vs_baseline"] = 1.0
    return items


def format_pr_markdown(receipt: dict, scores: dict) -> str:
    cid = receipt["challenge"]
    meta = CHALLENGE_META[cid]
    entries = scores["entries"].get(cid, [])
    rank_str = "-"
    vs_base = "1.000x"
    for e in entries:
        if e["handle"] == receipt["handle"]:
            rank_str = f"#{e['rank']} / {len(entries)}"
            vs_base = f"{e['vs_baseline']:.3f}x"
            break

    metrics = receipt.get("metrics", {})
    tc = receipt.get("toolchain", {})

    lines = [
        f"### Strassen Verification Receipt: `{cid}`",
        "",
        f"- **Status:** `{receipt['status']}`",
        f"- **Handle:** `{receipt['handle']}` ({receipt['author_type']} | {receipt['model_or_team']})",
        f"- **Projected Rank:** `{rank_str}` ({vs_base} vs baseline)",
        f"- **Runner:** `{receipt['runner']}`",
    ]
    if tc:
        lines.append(
            f"- **Toolchain:** `{tc.get('gcc', 'unknown')}` | `{tc.get('valgrind', 'unknown')}` | `{tc.get('arch', 'unknown')}`"
        )

    lines.extend(
        [
            "",
            "| Metric | Value |",
            "| :--- | ---: |",
            f"| **{meta['primary_label']}** (`{meta['primary_metric']}`) | `{receipt['primary_value']:,}` |",
        ]
    )

    if meta["primary_metric"] == "weighted_cost":
        lines.extend(
            [
                f"| Instructions (`ir`) | `{int(metrics.get('ir', 0)):,}` |",
                f"| L1 Misses (`l1_misses`: I1+D1r+D1w) | `{int(metrics.get('l1_misses', 0)):,}` |",
                f"| LL Misses (`ll_misses`: IL+DLr+DLw) | `{int(metrics.get('ll_misses', 0)):,}` |",
            ]
        )

    if receipt.get("constant_time") == "PASS":
        lines.append("| Constant-Time Gate (Memcheck) | `PASS` |")

    lines.extend(
        [
            f"| {meta['secondary_label']} (`{meta['secondary_metric']}`) | `{receipt['secondary_value']:,}` |",
            f"| {meta['tertiary_label']} (`{meta['tertiary_metric']}`) | `{receipt['tertiary_value']:,}` |",
            f"| Output Checksum | `{receipt['checksum']}` |",
            f"| Solution SHA-256 | `{receipt['solution_sha256'][:16]}...` |",
            f"| Receipt SHA-256 | `{receipt['receipt_sha256'][:16]}...` |",
            "",
            f"Approach: {receipt['approach']}",
        ]
    )
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description="Update Strassen leaderboard from receipt JSONs.")
    parser.add_argument("receipts", nargs="+", help="One or more receipt JSON files")
    parser.add_argument("--scores", default=str(DEFAULT_SCORES), help="Path to leaderboard/scores.json")
    parser.add_argument("--markdown-out", default=None, help="Optional path to write PR markdown receipt (for first receipt)")
    parser.add_argument("--dry-run", action="store_true", help="Compute rank/markdown without modifying scores.json")
    parser.add_argument("--reset", action="store_true", help="Rebuild scores.json from scratch with supplied receipts")
    args = parser.parse_args()

    scores_path = Path(args.scores)
    scores = load_scores(scores_path, reset=args.reset)
    loaded_receipts: list[dict] = []

    for rpath in args.receipts:
        receipt = json.loads(Path(rpath).read_text(encoding="utf-8"))
        if receipt.get("status") != "VERIFIED":
            print(f"ERROR: Refusing unverified receipt {rpath}", file=sys.stderr)
            return 1
        cid = receipt["challenge"]
        if cid not in CHALLENGE_META:
            print(f"ERROR: Unknown challenge '{cid}' in {rpath}", file=sys.stderr)
            return 1

        bucket = [e for e in scores["entries"][cid] if e["handle"] != receipt["handle"]]
        bucket.append(receipt)
        scores["entries"][cid] = rerank_challenge(bucket)
        loaded_receipts.append(receipt)

    scores["updated_at"] = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    if args.markdown_out and loaded_receipts:
        md = format_pr_markdown(loaded_receipts[0], scores)
        Path(args.markdown_out).write_text(md, encoding="utf-8")

    if not args.dry_run:
        rendered = json.dumps(scores, indent=2) + "\n"
        scores_path.parent.mkdir(parents=True, exist_ok=True)
        scores_path.write_text(rendered, encoding="utf-8")
        if SITE_SCORES.parent.is_dir():
            SITE_SCORES.write_text(rendered, encoding="utf-8")

    print(f"LEADERBOARD UPDATED ({len(loaded_receipts)} receipt(s), dry_run={args.dry_run})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

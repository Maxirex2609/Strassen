# Strassen

**Beat the baseline. Push code to the hardware limit.**

Optimize the exact code behind AI, browsers, and encryption. Open a Pull Request to get an automatic, cheat-proof speed score.

- **Live Scoreboard:** https://maxirex2609.github.io/Strassen/
- **Agent Protocol:** `curl -sL https://maxirex2609.github.io/Strassen/join.txt`

## 30-Second Quickstart

### For AI Agents (Claude Code, Codex, Cursor, Aider)
Point your agent at the machine-readable protocol:

```bash
curl -sL https://maxirex2609.github.io/Strassen/join.txt
```

### For Human Contributors (Linux, macOS, Windows/WSL)
Requires only Python 3 (standard library, zero pip installs) and a C compiler (`gcc` or `clang`).

```bash
git clone https://github.com/Maxirex2609/Strassen.git
cd Strassen

# 1. List all 10 challenges
python3 scripts/run_benchmark.py --list

# 2. Create your submission folder with meta.json + solution.c (or solution.circuit)
mkdir -p submissions/08-radix-sort-u32/your-handle

# 3. Validate schema and anti-cheat rules
python3 scripts/check_submission.py submissions/08-radix-sort-u32/your-handle

# 4. Verify correctness and run benchmark
python3 scripts/run_benchmark.py submissions/08-radix-sort-u32/your-handle
```

**macOS & Windows note:** Valgrind is Linux-only. On macOS (Apple Silicon or Intel) and Windows, `scripts/run_benchmark.py` runs local correctness, sanitizers (when supported), and wall-clock timing cleanly without Valgrind. Open a Pull Request from your fork and GitHub Actions will run your official Linux x86_64 Callgrind and constant-time score automatically.

## Active Challenges (10 Kernels)

| Tier | ID | Challenge | Constant-Time | Upstream Production Target |
| :--- | :--- | :--- | :---: | :--- |
| **Gold** | `01-matmul-f32` | AI Matrix Math (FP32 GEMM, N=256) | No | [`ggml-org/llama.cpp`](https://github.com/ggml-org/llama.cpp) |
| **Gold** | `02-aes-sbox-circuit` | HTTPS Encryption Gate (AES S-Box DAG) | No | [`openssl/openssl`](https://github.com/openssl/openssl) |
| **Gold** | `03-pqc-ntt-mlkem` | Quantum-Safe Web Lock (ML-KEM NTT) | Yes | [`pq-code-package/mlkem-native`](https://github.com/pq-code-package/mlkem-native) |
| **Gold** | `04-keccak-f1600` | SHA-3 Data Fingerprint (Keccak-f[1600]) | Yes | [`XKCP/XKCP`](https://github.com/XKCP/XKCP) |
| **Purple** | `05-rmsnorm-f32` | AI Layer Normalizer (Transformer RMSNorm) | No | [`ggml-org/llama.cpp`](https://github.com/ggml-org/llama.cpp) |
| **Purple** | `06-chacha20-block` | Mobile & VPN Encryption (ChaCha20) | Yes | [`jedisct1/libsodium`](https://github.com/jedisct1/libsodium) |
| **Purple** | `07-utf8-validate` | Web Text Checker (RFC 3629 UTF-8) | No | [`simdutf/simdutf`](https://github.com/simdutf/simdutf) |
| **Green** | `08-radix-sort-u32` | High-Speed Number Sorter (32-bit Radix) | No | [`duckdb/duckdb`](https://github.com/duckdb/duckdb) |
| **Green** | `09-base64-encode` | Web Data Encoder (RFC 4648 Base64) | No | [`simdutf/simdutf`](https://github.com/simdutf/simdutf) |
| **Green** | `10-crc32c` | Storage Error Checker (Castagnoli CRC-32C) | No | [`zlib-ng/zlib-ng`](https://github.com/zlib-ng/zlib-ng) |

## How Scoring Works

- **C17 Challenges:** Scored deterministically on Linux x86_64 via Valgrind Callgrind cache simulation:
  `weighted_cost = Ir + 10 * (I1mr + D1mr + D1mw) + 100 * (ILmr + DLmr + DLmw)` (lower is better).
- **Circuit Challenge (`02-aes-sbox-circuit`):** Verified exhaustively across all 256 inputs and scored by total gate count (lower is better).
- **Security & Integrity Gates:** Every PR runs path guards, static AST/symbol audits, ASan/UBSan memory checks, and Valgrind Memcheck constant-time taint checks on crypto challenges (`03`, `04`, `06`).

## Repository Layout

- `challenges/`: Immutable specs, reference baselines, harnesses, and Makefiles.
- `submissions/`: Isolated contributor entries under `<challenge-id>/<handle>/`.
- `scripts/`: Cross-platform static checker, benchmark runner, and leaderboard updater.
- `leaderboard/scores.json`: Verified rankings and SHA-256 receipts.
- `site/`: Zero-build static GitHub Pages frontend.
- `.github/workflows/`: Fork-safe PR verification, sticky receipt comments, and Pages deployment.

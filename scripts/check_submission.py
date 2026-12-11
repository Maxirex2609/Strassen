#!/usr/bin/env python3
"""Static anti-cheat and schema validator for Strassen submissions."""

from __future__ import annotations

import argparse
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

VALID_CHALLENGES = {
    "01-matmul-f32": {"file": "solution.c", "symbol": "strassen_matmul_f32"},
    "02-aes-sbox-circuit": {"file": "solution.circuit", "symbol": None},
    "03-pqc-ntt-mlkem": {"file": "solution.c", "symbol": "strassen_mlkem_ntt"},
    "04-keccak-f1600": {"file": "solution.c", "symbol": "strassen_keccak_f1600"},
    "05-rmsnorm-f32": {"file": "solution.c", "symbol": "strassen_rmsnorm_f32"},
    "06-chacha20-block": {"file": "solution.c", "symbol": "strassen_chacha20_block"},
    "07-utf8-validate": {"file": "solution.c", "symbol": "strassen_utf8_validate"},
    "08-radix-sort-u32": {"file": "solution.c", "symbol": "strassen_radix_sort_u32"},
    "09-base64-encode": {"file": "solution.c", "symbol": "strassen_base64_encode"},
    "10-crc32c": {"file": "solution.c", "symbol": "strassen_crc32c"},
}

HANDLE_RE = re.compile(r"^[a-z0-9][a-z0-9_-]{1,31}$")
MAX_FILE_BYTES = 256 * 1024
MAX_CIRCUIT_GATES = 4096

ALLOWED_C_HEADERS = {
    "stddef.h",
    "stdint.h",
    "stdbool.h",
    "stdlib.h",
    "string.h",
    "math.h",
    "limits.h",
    "float.h",
    "immintrin.h",
    "arm_neon.h",
}

FORBIDDEN_C_SYMBOLS = {
    "system", "popen", "pclose",
    "execl", "execlp", "execle", "execv", "execvp", "execve", "fexecve",
    "fork", "vfork", "clone",
    "open", "openat", "creat", "fopen", "freopen", "fdopen", "tmpfile",
    "read", "write", "pread", "pwrite", "syscall",
    "socket", "connect", "bind", "listen", "accept",
    "mmap", "munmap", "mprotect",
    "dlopen", "dlsym", "dlclose",
    "exit", "_Exit", "quick_exit", "abort",
    "getenv", "setenv", "putenv", "unsetenv",
    "clock_gettime", "gettimeofday", "pthread_create",
}

FORBIDDEN_C_PATTERNS = [
    (re.compile(r"\b(__asm__|__asm|asm)\b"), "Inline assembly is forbidden"),
    (re.compile(r"__attribute__\s*\(\s*\([^)]*\b(constructor|destructor|section)\b"),
     "Linker constructor/destructor/section attributes are forbidden"),
    (re.compile(r"#\s*pragma\s+(GCC|clang)\s+optimize\b"),
     "Compiler optimize pragmas are forbidden"),
    (re.compile(r"#\s*include_next\b"),
     "#include_next is forbidden"),
]

ALLOWED_UNDEF_SYMBOLS = {
    "malloc", "calloc", "realloc", "free", "posix_memalign", "aligned_alloc",
    "memcpy", "memmove", "memset", "memcmp",
    "sqrt", "sqrtf", "fabs", "fabsf", "fma", "fmaf",
    "sin", "sinf", "cos", "cosf", "exp", "expf", "log", "logf",
    "pow", "powf", "floor", "floorf", "ceil", "ceilf", "round", "roundf",
    "__stack_chk_fail", "__assert_fail", "_GLOBAL_OFFSET_TABLE_",
    "__cpu_model", "__cpu_indicator_init",
}

DARWIN_EXTRA_UNDEF_SYMBOLS = {
    "__bzero", "__chkstk_darwin", "__stack_chk_guard",
    "__memcpy_chk", "__memmove_chk", "__memset_chk",
    "memset_pattern16", "bzero",
}


def detect_c_compiler() -> str | None:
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


def strip_c_comments(src: str) -> str:
    pattern = re.compile(
        r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'""",
        re.DOTALL,
    )

    def repl(match: re.Match[str]) -> str:
        text = match.group(0)
        if text.startswith("//") or text.startswith("/*"):
            return "\n" * text.count("\n")
        return text

    return pattern.sub(repl, src)


def validate_meta(meta_path: Path, challenge: str, handle: str, errors: list[str]) -> None:
    if not meta_path.is_file():
        errors.append(f"Missing required metadata file: {meta_path}")
        return
    try:
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
    except Exception as exc:
        errors.append(f"Invalid JSON in meta.json ({exc}). Ensure valid UTF-8 JSON with double quotes.")
        return

    if not isinstance(meta, dict):
        errors.append("meta.json root must be a JSON object ({...}).")
        return

    required = ["handle", "author_type", "model_or_team", "approach"]
    for key in required:
        if key not in meta:
            errors.append(f"meta.json is missing required field '{key}'.")
        elif not isinstance(meta[key], str):
            errors.append(f"meta.json field '{key}' must be a string.")

    if isinstance(meta.get("handle"), str) and meta.get("handle") != handle:
        errors.append(
            f"meta.json handle '{meta.get('handle')}' does not match directory name '{handle}'."
        )

    if "challenge" in meta:
        if not isinstance(meta["challenge"], str):
            errors.append("meta.json field 'challenge' must be a string.")
        elif meta["challenge"] != challenge:
            errors.append(
                f"meta.json challenge '{meta['challenge']}' does not match directory '{challenge}'."
            )

    if isinstance(meta.get("author_type"), str):
        if meta["author_type"] not in {"agent", "human", "hybrid"}:
            errors.append(
                f"meta.json author_type must be 'agent', 'human', or 'hybrid' (got '{meta['author_type']}')."
            )

    if isinstance(meta.get("approach"), str):
        approach = meta["approach"].strip()
        if not approach or len(approach) > 160:
            errors.append("meta.json 'approach' must be 1 to 160 characters long.")

    if isinstance(meta.get("model_or_team"), str) and not meta["model_or_team"].strip():
        errors.append("meta.json 'model_or_team' must be non-empty.")

    for url_key in ("repo_url", "upstream_pr"):
        if url_key in meta:
            if not isinstance(meta[url_key], str):
                errors.append(f"meta.json field '{url_key}' must be a string.")
            else:
                val = meta[url_key].strip()
                if val and not (val.startswith("https://") or val.startswith("http://")):
                    errors.append(
                        f"meta.json '{url_key}' must start with http:// or https:// (or be empty)."
                    )


def validate_object_symbols(sol_path: Path, required_symbol: str, errors: list[str]) -> None:
    compiler = detect_c_compiler()
    if not compiler:
        errors.append(
            "No C compiler (cc, gcc, or clang) found in PATH. Install gcc or clang to compile C17 submissions."
        )
        return

    with tempfile.NamedTemporaryFile(prefix="strassen_obj_", suffix=".o", delete=False) as tmp:
        obj_path = Path(tmp.name)

    try:
        try:
            comp = subprocess.run(
                [
                    compiler, "-std=c17", "-O3", "-Wall", "-Wextra", "-Werror", "-fno-fast-math",
                    "-c", str(sol_path), "-o", str(obj_path),
                ],
                capture_output=True,
                text=True,
                timeout=45,
            )
        except subprocess.TimeoutExpired:
            errors.append("C17 compilation timed out after 45 seconds.")
            return

        if comp.returncode != 0:
            errors.append(f"C17 compilation failed: {(comp.stderr or comp.stdout).strip()}")
            return

        nm_bin = shutil.which("nm")
        if not nm_bin:
            if platform.system() == "Linux":
                errors.append("Required symbol auditor 'nm' (binutils) not found in PATH.")
            return

        try:
            nm = subprocess.run(
                [nm_bin, "-P", str(obj_path)],
                capture_output=True,
                text=True,
                timeout=15,
            )
        except subprocess.TimeoutExpired:
            errors.append("Object symbol inspection (nm) timed out.")
            return

        if nm.returncode != 0:
            errors.append(f"Object symbol inspection failed: {nm.stderr.strip()}")
            return

        is_darwin = platform.system() == "Darwin"
        allowed_undef = set(ALLOWED_UNDEF_SYMBOLS)
        if is_darwin:
            allowed_undef |= DARWIN_EXTRA_UNDEF_SYMBOLS

        defined_globals: set[str] = set()
        for line in nm.stdout.splitlines():
            parts = line.split()
            if len(parts) < 2:
                continue
            sym = parts[0].split("@", 1)[0]
            if is_darwin and sym.startswith("_"):
                sym = sym[1:]
            sym_type = parts[1]
            if sym_type == "T":
                defined_globals.add(sym)
            elif sym_type == "U":
                if sym not in allowed_undef:
                    errors.append(f"Forbidden undefined external symbol '{sym}'")

        if required_symbol not in defined_globals:
            errors.append(
                f"Required global function symbol '{required_symbol}' not exported in compiled object file"
            )
    finally:
        obj_path.unlink(missing_ok=True)


def validate_c_solution(sol_path: Path, required_symbol: str, errors: list[str]) -> None:
    raw = sol_path.read_bytes()
    if len(raw) == 0 or len(raw) > MAX_FILE_BYTES:
        errors.append(f"solution.c size {len(raw)} bytes outside 1..{MAX_FILE_BYTES}")
        return
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        errors.append(f"solution.c is not valid UTF-8: {exc}")
        return

    cleaned = strip_c_comments(text)

    for line_no, line in enumerate(cleaned.splitlines(), start=1):
        inc = re.match(r"^\s*#\s*include\s*(.+)$", line)
        if inc:
            target = inc.group(1).strip()
            m_angle = re.match(r"^<([^>]+)>$", target)
            if not m_angle:
                errors.append(f"Line {line_no}: non-system #include forbidden ({target})")
            else:
                header = m_angle.group(1).strip()
                if header not in ALLOWED_C_HEADERS:
                    errors.append(f"Line {line_no}: header <{header}> not in allowlist")

    for regex, msg in FORBIDDEN_C_PATTERNS:
        if regex.search(cleaned):
            errors.append(msg)

    sym_re = re.compile(r"\b(" + "|".join(sorted(FORBIDDEN_C_SYMBOLS)) + r")\b")
    for m in sym_re.finditer(cleaned):
        errors.append(f"Forbidden identifier/symbol '{m.group(1)}' detected")

    if not re.search(rf"\b{re.escape(required_symbol)}\b", cleaned):
        errors.append(f"Required symbol '{required_symbol}' not found in solution.c")

    if not errors:
        validate_object_symbols(sol_path, required_symbol, errors)


def validate_circuit_solution(sol_path: Path, errors: list[str]) -> None:
    raw = sol_path.read_bytes()
    if len(raw) == 0 or len(raw) > MAX_FILE_BYTES:
        errors.append(f"solution.circuit size {len(raw)} bytes outside 1..{MAX_FILE_BYTES}")
        return
    try:
        text = raw.decode("ascii")
    except UnicodeDecodeError as exc:
        errors.append(f"solution.circuit must be pure ASCII: {exc}")
        return

    gate_lines = 0
    for line in text.splitlines():
        stripped = line.split("#", 1)[0].strip()
        if not stripped or stripped.startswith("OUT "):
            continue
        gate_lines += 1
    if gate_lines == 0 or gate_lines > MAX_CIRCUIT_GATES:
        errors.append(f"Circuit gate count {gate_lines} outside 1..{MAX_CIRCUIT_GATES}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate a Strassen submission directory.")
    parser.add_argument("submission_dir", help="Path like submissions/<challenge>/<handle>")
    parser.add_argument(
        "--changed-files",
        nargs="*",
        default=None,
        help="Optional list of PR-changed repo-relative paths to enforce path guard",
    )
    args = parser.parse_args()

    sub_path = Path(args.submission_dir)
    errors: list[str] = []

    if not sub_path.is_dir():
        print(json.dumps({"status": "FAIL", "errors": [f"Submission directory not found: {sub_path}"]}))
        return 1

    parts = sub_path.as_posix().strip("/").split("/")
    if len(parts) < 3 or parts[-3] != "submissions":
        errors.append(
            f"Expected submission path 'submissions/<challenge>/<handle>', got '{sub_path}'"
        )
        print(json.dumps({"status": "FAIL", "errors": errors}))
        return 1

    challenge, handle = parts[-2], parts[-1]
    if challenge not in VALID_CHALLENGES:
        valid_ids = ", ".join(sorted(VALID_CHALLENGES))
        errors.append(f"Unknown challenge '{challenge}'. Valid IDs: {valid_ids}")
    if not HANDLE_RE.match(handle):
        errors.append(
            f"Invalid handle '{handle}'. Use 2-32 lowercase letters, digits, hyphens, or underscores (must start with letter/digit)."
        )

    if errors:
        print(json.dumps({"status": "FAIL", "errors": errors}))
        return 1

    spec = VALID_CHALLENGES[challenge]
    expected_files = {"meta.json", spec["file"]}
    actual_files = {p.name for p in sub_path.iterdir()}
    extra = sorted(actual_files - expected_files)
    missing = sorted(expected_files - actual_files)
    if extra:
        errors.append(f"Unexpected files in submission directory: {extra}. Only {sorted(expected_files)} are allowed.")
    if missing:
        errors.append(f"Missing required files: {missing}")

    if args.changed_files is not None:
        allowed_prefix = f"submissions/{challenge}/{handle}/"
        for changed in args.changed_files:
            norm = changed.strip().lstrip("./")
            if not norm:
                continue
            if not norm.startswith(allowed_prefix):
                errors.append(f"PATH GUARD VIOLATION: modified '{norm}' outside '{allowed_prefix}'")

    validate_meta(sub_path / "meta.json", challenge, handle, errors)

    sol_path = sub_path / spec["file"]
    if sol_path.is_file():
        if spec["file"] == "solution.c":
            validate_c_solution(sol_path, spec["symbol"], errors)
        else:
            validate_circuit_solution(sol_path, errors)

    if errors:
        print(json.dumps({
            "status": "FAIL",
            "challenge": challenge,
            "handle": handle,
            "errors": errors,
        }))
        return 1

    print(json.dumps({
        "status": "PASS",
        "challenge": challenge,
        "handle": handle,
        "solution_file": spec["file"],
    }))
    return 0


if __name__ == "__main__":
    sys.exit(main())

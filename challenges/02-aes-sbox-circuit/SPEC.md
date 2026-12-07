# Challenge 02: NIST FIPS 197 AES S-Box Boolean Circuit (`02-aes-sbox-circuit`)

## Problem Statement

Construct a straight-line combinational Boolean circuit (DAG) computing the exact 8-bit NIST FIPS 197 AES S-Box transformation `y = SBox(x)` for all 256 input bytes `x in 0x00..0xFF`.

## Circuit Grammar (`solution.circuit`)

- **Predefined inputs:** `x0` (LSB) through `x7` (MSB), plus constants `0` and `1`.
- **Gate assignment (SSA — each destination wire defined once):**
  ```text
  <dst> = XOR <in1> <in2>
  <dst> = XNOR <in1> <in2>
  <dst> = AND <in1> <in2>
  <dst> = OR <in1> <in2>
  <dst> = NOT <in1>
  ```
- **Output bindings (all 8 bits required):**
  ```text
  OUT y0 <wire>
  ...
  OUT y7 <wire>
  ```
- **Comments:** `#` to end of line.
- **Limits:** Maximum `4096` gates, maximum file size `256 KB`, strict topological order (no cycles).

## Scoring

- **Primary:** `gate_count` — Total gates (`AND + OR + XOR + XNOR + NOT`), lower is better.
- **Secondary:** `and_count` — Non-linear gates (`AND + OR`), lower is better (critical for MPC/FHE/masking).
- **Tertiary:** `circuit_depth` — Longest gate path from `x0..x7` to `y0..y7`, lower is better.

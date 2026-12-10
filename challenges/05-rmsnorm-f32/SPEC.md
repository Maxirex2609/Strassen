# Challenge 05: Transformer RMSNorm (`05-rmsnorm-f32`)

**Priority:** P1 - High Impact
**Domain:** LLM Inference & Memory-Bound SIMD
**Language:** C17 (single translation unit: `solution.c`)

## ABI Contract

```c
void strassen_rmsnorm_f32(
    size_t rows,
    size_t cols,
    const float * restrict x,
    const float * restrict weight,
    float * restrict out,
    float eps
);
```

## Scoring & Verification
- **Primary Metric:** Cache-Weighted Callgrind Cost (`weighted_cost`, lower is better) on `64 x 4096` FP32 activations (`eps = 1e-5f`).
- **Accuracy:** All outputs must be finite and within `1e-4 * max(1, |ref|)` of FP64 reference across edge shapes and `64x4096`.
- **Anti-Cheat:** Standard C17 headers (`<immintrin.h>`, `<math.h>` allowed), `-fno-fast-math`, ASan/UBSan clean.

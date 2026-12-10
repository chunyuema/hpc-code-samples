# Vectorization with and without `restrict`

## Vector triad benchmark

[restrict_benchmark.c](restrict_benchmark.c) times two versions of a vector triad on a single Cirrus CPU core. Both variants use the same inputs and write to separate output arrays. We built with GCC 14.2.1 and `-O3 -std=c11 -march=native -fno-fast-math`. Each variant reports the fastest of 12 timed trials after two warmups.

With 16,777,216 floats and one call per trial, the kernel took 3.895 ms without `restrict` and 3.851 ms with it (1.01×). With 256 floats and one million calls per timed batch, the fastest batches averaged 5.291 and 4.890 ns per call, respectively (1.08×). Both modes reported a maximum output difference of zero.

GCC generated a vector path and a scalar fallback for the ordinary-pointer triad. Two runtime alias checks select the path. The separate arrays pass both checks, so both timed kernels use vector instructions. The restricted triad goes straight to its vector path. In the large build, both variants execute the same vector instruction sequence for 1,048,576 iterations, spreading the check cost over the entire call. In the small build, each call processes 16 fully unrolled 64-byte vector chunks. The checks are a larger share of the work, and GCC also schedules the vector instructions differently. The measurements do not isolate the cost of the checks.

## Overlapping pointers example

[restrict_overlap.c](restrict_overlap.c) runs `dst[i] = src[i] + 1` with `dst = src + 1`. We built it on arm64 macOS with Apple Clang 17.0.0 and the same optimization flags. With ordinary pointers, Clang emits ordered scalar reads and writes. Writing `dst[0] = 1` changes `src[1]` from `10` to `1` before the next iteration reads it. The destination becomes `[1, 2, 3, 4]`.

With `restrict`, Clang emits a four-lane vector load, add, and store without a runtime alias check. It loads the original `10` before writing `dst[0]`, so this build produced `[1, 11, 21, 31]`. The overlapping call violates the `restrict` promise and has undefined behavior. The ordinary-pointer version needs no check here because its single scalar path already handles the overlap.

### How the same memory produces two outputs

Each column is one slot in the shared array. For example, `dst[0]` and `src[1]` both name `a[1]`.

```text
Memory slot   | a[0]   | a[1]   | a[2]   | a[3]   | a[4]
Initial value | 0      | 10     | 20     | 30     | 40
Read as       | src[0] | src[1] | src[2] | src[3] | —
Written as    | —      | dst[0] | dst[1] | dst[2] | dst[3]
```

| Step | Scalar, ordinary pointers | Vector, overlapping `restrict` call as observed |
| --- | --- | --- |
| 1 | Read `a[0] = 0`, write `a[1] = 1`. | Load `a[0..3]` together as `[0, 10, 20, 30]`. |
| 2 | Read the updated `a[1] = 1`, write `a[2] = 2`. | Add one to each loaded value, giving `[1, 11, 21, 31]`. |
| 3 | Read the updated `a[2] = 2`, write `a[3] = 3`. | Store all four results to `a[1..4]`. |
| 4 | Read the updated `a[3] = 3`, write `a[4] = 4`. | |
| Destination `a[1..4]` | `[1, 2, 3, 4]` | `[1, 11, 21, 31]` |

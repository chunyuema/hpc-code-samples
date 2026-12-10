# Vector triad with and without `restrict`

**Purpose and environment.** This benchmark tests whether C's `restrict` changes how GCC compiles and times a vector triad. Both variants use the same inputs and write to separate output arrays. We ran on a single Cirrus CPU core with GCC 14.2.1, using `-O3 -std=c11 -march=native -fno-fast-math`. Each variant reports the fastest of 12 timed trials after two warmups.

**Results.** With 16,777,216 floats and one call per trial, the kernel took 3.895 ms without `restrict` and 3.851 ms with it (1.01×). With 256 floats and one million calls per timed batch, the fastest batches averaged 5.291 and 4.890 ns per call, respectively (1.08×). Both benchmark modes reported a maximum output difference of zero.

**Analysis.** The large-build disassembly shows two runtime alias checks before the ordinary-pointer vector loop, one for each input. The separate arrays pass both checks, and both variants then execute the same vector instruction sequence for 1,048,576 iterations. The fixed check cost is spread over all that work. In the small build, each call processes just 16 fully unrolled 64-byte vector chunks, so the checks are a larger share of the work. GCC also schedules the vector instructions differently in the restricted kernel. The observed 0.401 ns per-call gap measures the combined effect of the generated code in the small-array test.

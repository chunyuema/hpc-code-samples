/*
 * Compare a vector triad with and without C's restrict contract.
 *
 * Both kernels read the same inputs and write to separate output arrays.
 */
#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef SMALL_BATCH
#define N ((size_t)256)
#define CALLS_PER_TRIAL 1000000
#else
#define N ((size_t)(16 * 1024 * 1024))
#define CALLS_PER_TRIAL 1
#endif
#define WARMUP 2
#define REPEATS 12

#define NOINLINE __attribute__((noinline))

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}

static float *aligned_floats(size_t n)
{
    void *p = NULL;
    // Allocate n floats and write the 64-byte-aligned starting address into p.
    if (posix_memalign(&p, 64, n * sizeof(float)) != 0)
        return NULL;
    return p;
}

static void initialise(float *x, float *y)
{
    for (size_t i = 0; i < N; ++i)
    {
        x[i] = 0.125f + (float)(i % 113) * 0.001f;
        y[i] = 0.250f + (float)(i % 97) * 0.001f;
    }
}

/*
 * The compiler must preserve correct behaviour even if out overlaps x or y.
 * It may need conservative dependence handling or a runtime alias check.
 */
NOINLINE static void triad_no_restrict(float *out, const float *x, const float *y)
{
    for (size_t i = 0; i < N; ++i)
        out[i] = 1.25f * x[i] - 0.75f * y[i];
}

/*
 * Contract: storage accessed through out, x, and y does not overlap during
 * this call. That lets the compiler assume a store to out[i] cannot alter a
 * later load from x[] or y[].
 */
NOINLINE static void triad_restrict(float *restrict out, const float *restrict x,
                                    const float *restrict y)
{
    for (size_t i = 0; i < N; ++i)
        out[i] = 1.25f * x[i] - 0.75f * y[i];
}

typedef void (*triad_fn)(float *, const float *, const float *);

static double time_kernel(triad_fn volatile kernel,
                          float *out, const float *x, const float *y)
{
    double best = 1.0e100;
    for (int trial = 0; trial < WARMUP + REPEATS; ++trial)
    {
        /* Read the volatile pointer once before timing to keep calls indirect. */
        triad_fn run = kernel;
        const double start = seconds();
        for (int call = 0; call < CALLS_PER_TRIAL; ++call)
            run(out, x, y);
        const double elapsed = seconds() - start;
        if (trial >= WARMUP && elapsed < best)
            best = elapsed;
    }
    return best / CALLS_PER_TRIAL;
}

static double max_error(const float *a, const float *b)
{
    double error = 0.0;
    for (size_t i = 0; i < N; ++i)
    {
        const double difference = fabs((double)a[i] - (double)b[i]);
        if (difference > error)
            error = difference;
    }
    return error;
}

int main(void)
{
    // Give both variants the same alignment so each 64-byte vector access
    // starts on a cache-line boundary on the tested Cirrus nodes.
    float *x = aligned_floats(N);
    float *y = aligned_floats(N);
    float *out_no_restrict = aligned_floats(N);
    float *out_restrict = aligned_floats(N);
    if (!x || !y || !out_no_restrict || !out_restrict)
    {
        fputs("allocation failed\n", stderr);
        free(x);
        free(y);
        free(out_no_restrict);
        free(out_restrict);
        return 1;
    }

    initialise(x, y);
    const double no_restrict_time = time_kernel(triad_no_restrict, out_no_restrict, x, y);
    const double restrict_time = time_kernel(triad_restrict, out_restrict, x, y);
    const double error = max_error(out_no_restrict, out_restrict);

    printf("N=%zu floats; %d calls per trial; best of %d timed trials after %d warmups\n",
           N, CALLS_PER_TRIAL, REPEATS, WARMUP);
#ifdef SMALL_BATCH
    printf("no restrict %.3f ns/call, restrict %.3f ns/call, speedup %.2fx, max error %.9g\n",
           no_restrict_time * 1.0e9, restrict_time * 1.0e9,
           no_restrict_time / restrict_time, error);
#else
    printf("no restrict %.6f s, restrict %.6f s, speedup %.2fx, max error %.9g\n",
           no_restrict_time, restrict_time, no_restrict_time / restrict_time, error);
#endif

    free(x);
    free(y);
    free(out_no_restrict);
    free(out_restrict);
    return 0;
}

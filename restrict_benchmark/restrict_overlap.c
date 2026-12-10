#include <stdio.h>

// Keep both kernels separate so their instructions can be inspected.

// With Apple Clang at -O3, this uses one vector load, add, and store.
// All four inputs are loaded before any write. The restrict contract lets
// the compiler assume the writes cannot change those inputs, so it emits
// no runtime alias check.
__attribute__((noinline)) static void pass_restrict_when_overlap(const int *restrict src, int *restrict dst)
{
    for (int i = 0; i < 4; ++i)
        dst[i] = src[i] + 1;
}

// With Apple Clang at -O3, this uses four scalar read-write pairs in order.
// Each read sees any earlier write to the same slot. With only this scalar
// path, the compiler needs no runtime alias check.
__attribute__((noinline)) static void donot_pass_restrict_when_overlap(const int *src, int *dst)
{
    for (int i = 0; i < 4; ++i)
        dst[i] = src[i] + 1;
}

int main(void)
{
    {
        int a[] = {0, 10, 20, 30, 40};
        int *src = &a[0];
        int *dst = &a[1];
        // dst[0] and src[1] both refer to a[1], so writing one changes the other.
        donot_pass_restrict_when_overlap(src, dst);
        printf("Ordinary pointers: dst = [%d, %d, %d, %d]\n",
               dst[0], dst[1], dst[2], dst[3]);
    }

    {
        int a[] = {0, 10, 20, 30, 40};
        int *src = &a[0];
        int *dst = &a[1];
        // Intentional undefined behavior: dst[0] and src[1] share a[1].
        pass_restrict_when_overlap(src, dst);
        printf("Overlapping restrict pointers (undefined behavior): dst = [%d, %d, %d, %d]\n",
               dst[0], dst[1], dst[2], dst[3]);
    }
    return 0;
}

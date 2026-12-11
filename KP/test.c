#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>
#include <unistd.h>
#include "allocator.h"

#define MIN_BLOCK_POW 4
#define MAX_BLOCK_POW 10
#define MIN_BLOCK_SIZE (1u << MIN_BLOCK_POW)
#define MAX_BLOCK_SIZE (1u << MAX_BLOCK_POW)

#define N 50000

static double msNow() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec * 1e-6;
}

static void runTest(const char* name, size_t (*sizeFunc)(size_t i), size_t poolSize) {
    void* mem = mmap(NULL, poolSize, PROT_READ | PROT_WRITE,
                     MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    if (mem == MAP_FAILED) { 
        const char msg[] = "error: failed to map\n";
        write(STDERR_FILENO, msg, sizeof(msg));
        return;
    }

    Allocator* a = createMemoryAllocator(mem, poolSize);
    if (!a) { 
        const char msg[] = "error: failed to create allocator\n";
        write(STDERR_FILENO, msg, sizeof(msg));
        munmap(mem, poolSize); 
        return; 
    }

    static void*  ptrs[N];
    static size_t sizes[N];
    memset(ptrs, 0, sizeof(ptrs));

    double allocTime0 = msNow();
    size_t ok = 0, bytesAsked = 0;
    for (size_t i = 0; i < N; i++) {
        size_t s = sizeFunc(i);
        sizes[i] = s;
        ptrs[i] = alloc(a, s);
        if (ptrs[i]) {
            ok++;
            bytesAsked += s;
        }
    }
    double allocTime1 = msNow();

    double freeTime0 = msNow();
    for (size_t i = 0; i < N; i++) {
        if (ptrs[i]) 
            free(a, ptrs[i]);
    }
    double freeTime1 = msNow();

    double used = (double)bytesAsked / (double)poolSize;
    char msg[1024];
    ssize_t len = snprintf(msg, sizeof(msg), 
                "%s | alloc: %5.3f ms (%6.3f ns/op) | free: %5.3f ms (%5.3f ns/op) | ok=%5.zu | used=%.3f\n",
                name, (allocTime1 - allocTime0), (allocTime1 - allocTime0) / N * 1e6,
                (freeTime1 - freeTime0), (freeTime1 - freeTime0) / N * 1e6, ok, used);
    write(STDOUT_FILENO, msg, len);
    munmap(mem, poolSize);
}

static size_t sizeMin(size_t i) {
    return MIN_BLOCK_SIZE; 
}
static size_t sizeMax(size_t i) { 
    return MAX_BLOCK_SIZE; 
}

static size_t sizeMix(size_t i) {
    if (i % 5 == 0)
        return 257 + (i % (MAX_BLOCK_SIZE - 256));
    return 1 + (i % 256);
}

int main(void) {
    const size_t poolSize = 8 * 1024u * 1024u;
    char msg[1024];
    ssize_t len = snprintf(msg, sizeof(msg), "pool=%zu bytes, n=%d\n", poolSize, N);
    write(STDOUT_FILENO, msg, len);

    runTest("1", sizeMin, poolSize);
    runTest("2", sizeMax, poolSize);
    runTest("3", sizeMix, poolSize);

    return 0;
}
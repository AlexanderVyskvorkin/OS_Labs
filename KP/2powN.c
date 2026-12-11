#include <string.h>
#include <stdint.h>
#include "allocator.h"

#define MIN_BLOCK_POW 4
#define MAX_BLOCK_POW 10
#define MIN_BLOCK_SIZE (1u << MIN_BLOCK_POW)
#define MAX_BLOCK_SIZE (1u << MAX_BLOCK_POW)
#define BLOCK_TYPE_NUM (MAX_BLOCK_POW - MIN_BLOCK_POW + 1)

typedef struct FreeBlock {
    struct FreeBlock* next;
} FreeBlock;

typedef struct UsedBlock {
    FreeBlock** freeBlockListHead;
} UsedBlock;

typedef struct Allocator {
    void* pool;
    size_t poolSize;
    FreeBlock* freeBlockLists[BLOCK_TYPE_NUM];
} Allocator;

static int SizeToBlockType(size_t size) {
    if (size == 0) size = 1;
    if (size > MAX_BLOCK_SIZE) return -1;

    int type = 0;
    size_t blockSize = MIN_BLOCK_SIZE;
    while (blockSize < size) {
        blockSize <<= 1;
        type++;
    }
    return type;
}

static void pushBlock(Allocator* a, int type, void* block) {
    FreeBlock* newHead = (FreeBlock*)block;
    newHead->next = a->freeBlockLists[type];
    a->freeBlockLists[type] = newHead;
}

Allocator* createMemoryAllocator(void *realMemory, size_t memory_size) {
    if (!realMemory || memory_size < sizeof(Allocator) + MIN_BLOCK_SIZE)
        return NULL;

    Allocator* a = (Allocator*)realMemory;
    memset(a, 0, sizeof(Allocator));

    uintptr_t memStart = (uintptr_t)realMemory + sizeof(Allocator);
    uintptr_t memEnd = (uintptr_t)realMemory + memory_size;

    uintptr_t offset = memStart % MIN_BLOCK_SIZE;
    if (offset != 0)
        memStart += MIN_BLOCK_SIZE - offset;

    if (memStart + MIN_BLOCK_SIZE > memEnd)
        return NULL;

    a->pool = (void*)memStart;
    a->poolSize = (size_t)(memEnd - memStart);

    uintptr_t cur = memStart;
    size_t bytes = a->poolSize / BLOCK_TYPE_NUM;
    for (int type = 0; type < BLOCK_TYPE_NUM; type++) {
        size_t blockSize = (size_t)MIN_BLOCK_SIZE << type;

        if (type == BLOCK_TYPE_NUM - 1)
            bytes += a->poolSize % BLOCK_TYPE_NUM;

        uintptr_t start = cur;
        uintptr_t end = cur + bytes;

        uintptr_t offset = (start - memStart) % blockSize;
        if (offset != 0)
            start += blockSize - offset;

        for (uintptr_t p = start; p + blockSize <= end; p += blockSize)
            pushBlock(a, type, (void*)p);

        cur = end;
    }

    return a;
}

void* alloc(Allocator* allocator, size_t block_size) {
    if (!allocator || block_size > MAX_BLOCK_SIZE)
        return NULL;

    int type = SizeToBlockType(block_size);
    if (type < 0 || type >= BLOCK_TYPE_NUM)
        return NULL;

    FreeBlock* fb = allocator->freeBlockLists[type];
    if (!fb)
        return NULL;

    allocator->freeBlockLists[type] = fb->next;

    UsedBlock* ub = (UsedBlock*)fb;
    ub->freeBlockListHead = &allocator->freeBlockLists[type];
        
    return (void *)(ub + 1);
}

void* free(Allocator* allocator, void* block) {
    if (!allocator || !block)
        return NULL;

    UsedBlock* ub = ((UsedBlock*)block) - 1;
    FreeBlock** head = ub->freeBlockListHead;
    if (!head)
        return NULL;

    FreeBlock* fb = (FreeBlock*)ub;
    fb->next = *head;
    *head = fb;

    return block;
}
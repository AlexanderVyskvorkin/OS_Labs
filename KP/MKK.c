#include <string.h>
#include <stdint.h>
#include "allocator.h"

#define MIN_BLOCK_POW 4
#define MAX_BLOCK_POW 10
#define MIN_BLOCK_SIZE (1u << MIN_BLOCK_POW)
#define MAX_BLOCK_SIZE (1u << MAX_BLOCK_POW)
#define BLOCK_TYPE_NUM (MAX_BLOCK_POW - MIN_BLOCK_POW + 1)
#define PAGE_SIZE 4096u

#define PAGE_MAGIC 0x50414745u

typedef struct Page {
    struct Page* next;
    struct Page* prev;
    size_t blockSize;
    size_t blockCount;
    size_t freeBlockCount;
    void* freeBlockList;
    uint32_t magic;
} Page;

typedef struct Allocator {
    void* pool;
    size_t poolSize;
    Page* pages[BLOCK_TYPE_NUM];
    Page* fullPages;
    Page* freePages;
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

static void initPage(Page* page, size_t blockSize) {
    page->magic = PAGE_MAGIC;
    page->next = NULL;
    page->prev = NULL;
    page->blockSize = blockSize;

    uintptr_t memStart = (uintptr_t)page + sizeof(Page);
    
    uintptr_t offset = memStart % blockSize;
    if (offset != 0) 
        memStart += blockSize - offset;

    uintptr_t memEnd = (uintptr_t)page + PAGE_SIZE;

    page->blockCount = (memEnd - memStart) / blockSize;
    page->freeBlockCount  = page->blockCount;
    page->freeBlockList   = NULL;

    for (size_t i = 0; i < page->blockCount; i++) {
        void* block = (void*)(memStart + i * blockSize);
        *(void**)block = page->freeBlockList;
        page->freeBlockList = block;
    }
}

Allocator* createMemoryAllocator(void *realMemory, size_t memory_size) {
    if (!realMemory || memory_size < sizeof(Allocator) + MIN_BLOCK_SIZE)
        return NULL;

    Allocator* a = (Allocator*)realMemory;
    memset(a, 0, sizeof(Allocator));

    uintptr_t memStart = (uintptr_t)realMemory + sizeof(Allocator);
    uintptr_t memEnd = (uintptr_t)realMemory + memory_size;

    uintptr_t offset = memStart % PAGE_SIZE;
    if (offset != 0)
        memStart += PAGE_SIZE - offset;

    if (memStart + PAGE_SIZE > memEnd) 
        return NULL;

    a->pool = (void*)memStart;
    a->poolSize = (size_t)(memEnd - memStart);

    size_t pCount = a->poolSize / PAGE_SIZE;
    for (size_t i = 0; i < pCount; i++) {
        Page* p = (Page*)(memStart + i * PAGE_SIZE);
        p->next = a->freePages;
        a->freePages = p;
    }

    return a;
}

void* alloc(Allocator* allocator, size_t block_size) {
    if (!allocator || block_size > MAX_BLOCK_SIZE)
        return NULL;

    int type = SizeToBlockType(block_size);
    if (type < 0 || type >= BLOCK_TYPE_NUM)
        return NULL;

    Page* page = allocator->pages[type];
    if (!page) {
        if (!allocator->freePages) 
            return NULL;
        page = allocator->freePages;
        allocator->freePages = page->next;

        initPage(page, MIN_BLOCK_SIZE << type);
        page->next = allocator->pages[type];
        allocator->pages[type] = page;
    }

    void* block = page->freeBlockList;
    page->freeBlockList = *(void**)block;
    page->freeBlockCount--;

    if (page->freeBlockCount == 0) {
        page->prev = NULL;
        allocator->pages[type] = page->next;
        page->next = allocator->fullPages;
        if (allocator->fullPages)
            allocator->fullPages->prev = page;
        allocator->fullPages = page;
    }

    return block;
}

void* free(Allocator* allocator, void* block) {
    if (!allocator || !block)
        return NULL;

    Page* page = (Page*)((uintptr_t)block & ~(uintptr_t)(PAGE_SIZE - 1));
    if (page->magic != PAGE_MAGIC)
        return NULL;

    uintptr_t memStart = (uintptr_t)page + sizeof(Page);
    uintptr_t offset = memStart % page->blockSize;
    if (offset != 0)
        memStart += page->blockSize - offset;

    if ((uintptr_t)block < memStart || (uintptr_t)block >= (uintptr_t)page + PAGE_SIZE) 
        return NULL;

    int type = SizeToBlockType(page->blockSize);
    if (type < 0)
        return NULL;

    if (page->freeBlockCount == 0) {
        if (page->prev)
            page->prev->next = page->next;
        else
            allocator->fullPages = page->next;
        if (page->next)
            page->next->prev = page->prev;
        page->prev = NULL;

        page->next = allocator->pages[type];
        allocator->pages[type] = page;
    }

    *(void**)block = page->freeBlockList;
    page->freeBlockList = block;
    page->freeBlockCount++;

    return block;
}
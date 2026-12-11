#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>

typedef struct Allocator Allocator;

Allocator* createMemoryAllocator(void *realMemory, size_t memory_size);
void* alloc(Allocator* allocator, size_t block_size);
void* free(Allocator* allocator, void* block);

#endif
#ifndef EBI_MEMUTIL_H
#define EBI_MEMUTIL_H

/* This file contains auxillary function definitions for `memory.c'. 
   *** INTERNAL USE ONLY! ***
 */

#include <util/memory.h>
#include "region.h"
#include "sm.h"

#define PARTITION_SHIFT 21 // 2 MB for each parition
#define PARTITION_SIZE (1UL << PARTITION_SHIFT)

#define PARTITION_UP(addr) (ROUNDUP(addr, PARTITION_SIZE))
#define PARTITION_DOWN(addr) ((addr) & (~((PARTITION_SIZE)-1)))

// make sure these addresses are section aligned
#define MEMORY_POOL_START 0x140000000
// #define MEMORY_POOL_START 0x180000000
// #define MEMORY_POOL_END (0x280000000 - PARTITION_SIZE * 32)
#define MEMORY_POOL_SIZE 0x30000000
#define MEMORY_POOL_END (MEMORY_POOL_SIZE + MEMORY_POOL_START)
#define MEMORY_POOL_PARTITION_NUM \
	((MEMORY_POOL_END - MEMORY_POOL_START) >> PARTITION_SHIFT)

typedef struct section {
	uintptr_t pn; // partition number
	uintptr_t va;  // linearly mapped addr of the section
	int owner;     // enclave id of the owner. -1 if unused.
} partition_t;

extern partition_t memory_pool[MEMORY_POOL_PARTITION_NUM];

void free_regions(region_t* rgns, size_t n);

void dump_parition_ownership();
void flush_tlb(void);
void init_memory_pool(void);
uintptr_t alloc_parition_for_enclave(enclave_ctx_t *ectx, uintptr_t va);
void free_parition_for_enclave(int eid);
int parition_migration(uintptr_t src_pn, uintptr_t dst_pn);
void copy_from_user(uintptr_t maddr, uintptr_t uaddr, uintptr_t size);
			  
#ifdef EBI_DEBUG
void debug_memdump(uintptr_t addr, size_t size);
#endif


#endif // EBI_MEMUTIL_H
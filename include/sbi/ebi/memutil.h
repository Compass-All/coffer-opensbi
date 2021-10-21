#ifndef EBI_MEMUTIL_H
#define EBI_MEMUTIL_H

/* This file contains auxillary function definitions for `memory.c'. 
   *** INTERNAL USE ONLY! ***
 */

#include <util/memory.h>
#include "sm.h"


#define SECTION_SHIFT 23 // should be less than or equal to 26
#define SECTION_SIZE (1UL << SECTION_SHIFT)

#define SECTION_UP(addr) (ROUNDUP(addr, SECTION_SIZE))
#define SECTION_DOWN(addr) ((addr) & (~((SECTION_SIZE)-1)))

// make sure these addresses are section aligned
#define MEMORY_POOL_START 0x140000000
// #define MEMORY_POOL_START 0x180000000
// #define MEMORY_POOL_END (0x280000000 - SECTION_SIZE * 32)
#define MEMORY_POOL_SIZE 0x30000000
#define MEMORY_POOL_END (MEMORY_POOL_SIZE + MEMORY_POOL_START)
#define MEMORY_POOL_SECTION_NUM \
	((MEMORY_POOL_END - MEMORY_POOL_START) >> SECTION_SHIFT)

typedef struct section {
	uintptr_t sfn; // section frame number
	uintptr_t va;  // linearly mapped addr of the section
	int owner;     // enclave id of the owner. -1 if unused.
} section_t;

typedef struct {
	uintptr_t sfn;
	uint32_t cnt;
} region_t;

extern section_t memory_pool[MEMORY_POOL_SECTION_NUM];

void free_regions(region_t* rgns, size_t n);

void dump_section_ownership();
void flush_tlb(void);
void init_memory_pool(void);
uintptr_t alloc_section_for_enclave(enclave_ctx_t *ectx, uintptr_t va);
void free_section_for_enclave(int eid);
int section_migration(uintptr_t src_sfn, uintptr_t dst_sfn);
void copy_from_user(uintptr_t maddr, uintptr_t uaddr, uintptr_t size);
			  
#ifdef EBI_DEBUG
void debug_memdump(uintptr_t addr, size_t size);
#endif


#endif // EBI_MEMUTIL_H
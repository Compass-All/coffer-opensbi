// deprecated


// #ifndef EBI_MEMUTIL_H
// #define EBI_MEMUTIL_H

// /* This file contains auxillary function definitions for `memory.c'.
//  *** INTERNAL USE ONLY! ***
//  */

// #include "region.h"
// #include "sm.h"
// #include <util/memory.h>
// #include <memory/page_table.h>

// // make sure these addresses are section aligned
// #define MEMORY_POOL_START 0x140000000
// #ifdef EBI_DEBUG
// #define MEMORY_POOL_SIZE (200 * PARTITION_SIZE)
// #else
// #define MEMORY_POOL_SIZE 0x30000000
// #endif
// #define MEMORY_POOL_END (MEMORY_POOL_SIZE + MEMORY_POOL_START)
// #define MEMORY_POOL_PARTITION_NUM ((MEMORY_POOL_END - MEMORY_POOL_START) >> PARTITION_SHIFT)

// typedef struct {
//     uintptr_t pn; // partition number
//     uintptr_t va; // linearly mapped addr of the section
//     int owner; // enclave id of the owner. -1 if unused.
// } partition_t;

// extern partition_t memory_pool[MEMORY_POOL_PARTITION_NUM];
// inline bool is_free(int pn)
// {
//     return memory_pool[pn].owner == -1;
// }

// void free_regions(region_t* rgns, size_t n);

// void init_memory_pool(void);
// uintptr_t alloc_partitions_for_enclave(enclave_ctx_t* ectx, uintptr_t va, int num);
// void free_partition_for_enclave(int eid);
// int partition_migration(uintptr_t src_pn, uintptr_t dst_pn);
// int copy_from_user(uintptr_t maddr, uintptr_t uaddr, uintptr_t size);
// void free_enclave_memory(enclave_ctx_t* ectx);

// paddr_t get_pa(pte_t *table_root, vaddr_t va);

// #ifdef EBI_DEBUG
// void debug_memdump(uintptr_t addr, size_t size);
// #endif

// #endif // EBI_MEMUTIL_H
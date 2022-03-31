// #pragma once
// #include <sbi/ebi/memutil.h>
// #include <sbi/riscv_locks.h>

// extern partition_t memory_pool[MEMORY_POOL_PARTITION_NUM];
// extern spinlock_t memory_pool_lock;

// #define PN_TO_PA(pn) \
//     (MEMORY_POOL_START + ((uintptr_t)(pn) << PARTITION_SHIFT))
// #define PA_TO_PN(pa) \
//     ((((uintptr_t) (pa)) - MEMORY_POOL_START) >> PARTITION_SHIFT)

// region_t find_largest_free(uintptr_t pa_start, uintptr_t pa_end, int req_num);
// region_t find_largest_nearby(uintptr_t pn_start, int step, int req_num);
// void update_partition_info(uintptr_t pn, int owner, uintptr_t va);
// void init_memory_pool(void);
// // void free_regions(region_t* rgns, size_t n);
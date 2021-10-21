#include <sbi/ebi/memutil.h>
#include <sbi/riscv_locks.h>

section_t memory_pool[MEMORY_POOL_SECTION_NUM];
spinlock_t memory_pool_lock;

#define sfn_to_section(sfn) \
    (&memory_pool[((sfn) - (MEMORY_POOL_START >> SECTION_SHIFT))])

void init_memory_pool(void)
{
}

void free_regions(region_t* rgns, size_t n)
{
    spin_lock(&memory_pool_lock);
    uint32_t cnt;
    int i, j;
    for (i = 0; i < n; ++i) {
        cnt = rgns[i].cnt;
        for (j = 0; j < cnt; ++j) {
            sfn_to_section(rgns[i].sfn + j)->owner = -1;
        }
    }
    spin_unlock(&memory_pool_lock);
}
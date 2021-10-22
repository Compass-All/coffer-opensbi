#include <sbi/ebi/memutil.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_types.h>

#include <sbi/ebi/memutil.h>
// #define FOR_EACH_PARITION(i, pt, pool) for( i = 0, pt=*pool)

partition_t memory_pool[MEMORY_POOL_PARTITION_NUM];
spinlock_t memory_pool_lock;

#define PN_TO_PARTITION(pn) memory_pool[((pn) - (MEMORY_POOL_START >> PARTITION_SHIFT))]

inline void flush_tlb(void)
{
    asm volatile("sfence.vma");
}

// find the largest continuous free paritions, O(N)
// maybe we can add some data structute to maintain relavant info
static region_t find_largest_free()
{
    int i;
    partition_t* ptn;
    uintptr_t head = 0, tail = 0;
    int hit = 0;
    int max_len = 0;
    int len;
    region_t ret = { 0 };

    // for_each_partition_in_pool(memory_pool, ptn, i)
    for (i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
        if (ptn->owner >= 0 && hit) {
            len = (int)(tail - head + 1);
            if (len > max_len) {
                max_len = len;
                ret.pn = head;
                ret.cnt = max_len;
            }
            hit = 0;
        }

        if (ptn->owner < 0 && !hit) {
            head = ptn->pn;
            tail = ptn->pn;
            hit = 1;
            continue;
        }

        if (ptn->owner < 0 && hit) {
            tail++;
        }
    }

    if (hit) {
        len = (int)(tail - head + 1);
        if (len > max_len) {
            max_len = len;
            ret.pn = head;
            ret.cnt = max_len;
        }
    }

    return ret;
}

static partition_t* find_avail_partition(int required_number)
{
    uintptr_t ret_pn = 0;
    partition_t* sec = NULL;
    region_t reg = find_largest_free();

    if (reg.cnt == 0) {
        return NULL;
    }
    ret_pn = reg.pn + (reg.cnt >> 1);
    return &PN_TO_PARTITION(ret_pn);
}

static void update_partition_info(uintptr_t pn, int owner, uintptr_t va)
{
    partition_t* ptn = &PN_TO_PARTITION(pn);
    ptn->owner = owner;
    ptn->va = va;
}

void init_memory_pool(void)
{
    int i;
    partition_t* pt = NULL;
    for (i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
        // pt = &memory_pool[i];
        memory_pool[i].pn = (MEMORY_POOL_START + i * PARTITION_SIZE) >> PARTITION_SHIFT;
        memory_pool[i].owner = -1;
    }

    SPIN_LOCK_INIT(&memory_pool_lock);
}



void free_regions(region_t* rgns, size_t n)
{
    spin_lock(&memory_pool_lock);
    int i, j;
    for (i = 0; i < n; ++i) {
        for (j = 0; j < rgns[i].cnt; ++j) {
            PN_TO_PARTITION(rgns[i].pn + j).owner = -1;
        }
    }
    spin_unlock(&memory_pool_lock);
}
#include <enclave/eid.h>
#include <memory/page_table.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/pmp.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_system.h>

typedef struct {
	paddr_t pa[NUM_REGIONS];
	usize size[NUM_REGIONS];
	int cnt;
} region_t;

static region_t mem_regions[NUM_ENCLAVE + 1];

static spinlock_t memory_pool_lock;

static const paddr_t base = 0x140000000UL; // TODO tmp

#define NUM_PARTITIONS 210

static u64 enclave_partition_pool[NUM_PARTITIONS];

void region_update_permission(u64 eid)
{
	int i;
	show(mem_regions[eid].cnt);
	for (i = 0; i < mem_regions[eid].cnt; i++) {
		pmp_enable(i, mem_regions[eid].pa[i], mem_regions[eid].size[i]);
	}
}

void get_partition_pool(void)
{
    spin_lock(&memory_pool_lock);
}

void release_partition_pool(void)
{
    spin_unlock(&memory_pool_lock);
}

static void update_partition_ownership(usize begin, usize end, u64 owner)
{
    usize i;
    if (owner == -1) {
        sbi_memset((void *)(enclave_partition_pool + begin), -1, PARTITION_SIZE * (end - begin));
    } else {
        for (i = begin; i < end; ++i) {
            enclave_partition_pool[i] = owner;
        }
    }
}

void enclave_memory_clear(u64 eid)
{
	int i;
    usize idx;
	for (i = 0; i < NUM_REGIONS; i++) {
		if (mem_regions[eid].size[i]) {
			sbi_memset((void *)mem_regions[eid].pa[i], 0, mem_regions[eid].size[i]);
            idx = (mem_regions[eid].pa[i] - base) >> PARTITION_SHIFT;
            update_partition_ownership(idx, idx + (mem_regions[eid].size[i] >> PARTITION_SHIFT), -1);
		}
	}
	sbi_memset(&mem_regions[eid], 0, sizeof(region_t));
}

static usize alloc_n_partitions(usize n)
{
    usize i = 0, ret_idx = -1;
    usize head = 0;
    u64 owner;
    bool scanning_free = false;
    usize max_len = n, len;

    for (; i < NUM_PARTITIONS; i++) {
        owner = enclave_partition_pool[i];
        if (owner != -1) {
            if (scanning_free) {
                len = i - head;
                if (max_len < len) {
                    max_len = len;
                    ret_idx = i;
                }
            }
        } else {
            if (!scanning_free) {
                head = i;
                scanning_free = true;
            }
        }
    }
    if (scanning_free) {
        len = i - head;
        if (max_len < len) {
            max_len = len;
            ret_idx = i;
        }
    }

    if (ret_idx != -1) {
        ret_idx += (max_len - n) >> 1;
    }
    return ret_idx;
}

static usize expand_region(u64 eid, usize region_idx, usize n)
{
    usize ret_idx = -1;
    usize bottom = (mem_regions[eid].pa[region_idx] - base) >> PARTITION_SHIFT;
    usize top = bottom + (mem_regions[eid].size[region_idx] >> PARTITION_SHIFT);
    usize left = bottom;
    usize right = top;

    --left;
    while (left >= 0 && enclave_partition_pool[left] == -1) {
        --left;
    }
    ++left;

    while (right < NUM_PARTITIONS && enclave_partition_pool[right] == -1) {
        ++right;
    }

    if (bottom - left > right - top) {
        if (bottom - left >= n) {
            ret_idx = bottom - n;
        }
    } else {
        if (right - top >= n) {
            ret_idx = top;
        }
    }

    return ret_idx;
}

static void region_migration(u64 eid, usize src_idx, usize dst_idx, usize n)
{
    // TODO Implementation
}

paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions)
{
    bool compacted = false;
    usize min_idx = 0;
    usize i, ret_idx;

    if (eid == HOST_EID) {
        panic("Error: Not supporting alloction for host OS\n");
    }

    get_partition_pool();
retry:
    // Expand current region
    for (i = 0; i < mem_regions[eid].cnt; i++) {
        ret_idx = expand_region(eid, i, number_of_partitions);
        if (ret_idx != -1) {
            update_partition_ownership(ret_idx, ret_idx + number_of_partitions, eid);
            if (ret_idx < ((mem_regions[eid].pa[i] - base) >> PAGE_SHIFT)) {
                mem_regions[eid].pa[i] -= number_of_partitions << PARTITION_SHIFT;
            }
            mem_regions[eid].size[i] += number_of_partitions << PARTITION_SHIFT;
            goto alloc_return;
        }
        if (mem_regions[eid].size[i] < mem_regions[eid].size[min_idx]) {
            min_idx = i;
        }
    }

    // New region (or new enclave)
    if (mem_regions[eid].cnt < NUM_REGIONS) {
        ret_idx = alloc_n_partitions(number_of_partitions);
        if (ret_idx != -1) {
            update_partition_ownership(ret_idx, ret_idx + number_of_partitions, eid);
            mem_regions[eid].pa[mem_regions[eid].cnt] = base + (ret_idx << PARTITION_SHIFT);
            mem_regions[eid].size[mem_regions[eid].cnt] = number_of_partitions << PARTITION_SHIFT;
            mem_regions[eid].cnt++;
            goto alloc_return;
        }
    }

    // Migrate smallest region
    if (mem_regions[eid].cnt > 0) {
        ret_idx = alloc_n_partitions((mem_regions[eid].size[min_idx] >> PARTITION_SHIFT) + number_of_partitions);
        if (ret_idx != -1) {
            region_migration(eid, (mem_regions[eid].pa[min_idx] - base) >> PARTITION_SHIFT, ret_idx, number_of_partitions);
            mem_regions[eid].pa[min_idx] = ret_idx;
            mem_regions[eid].size[min_idx] += number_of_partitions;
            ret_idx += number_of_partitions;
            goto alloc_return;
        }
    }

    if (!compacted) {
        // TODO Compaction
        /* 
        wait_for_init_enclaves();
        ipi_send_ebi_halt(~(1UL << current_hartid()));
        page_compaction();
        ipi_send_ebi_resume(~(1UL << current_hartid()));
        flush_tlb();
        */
        compacted = true;
        goto retry;
    } else {
        panic("Error: Out of memory!\n");
    }
    __builtin_unreachable();

alloc_return:
    flush_tlb();
    release_partition_pool();
    return (paddr_t)(base + (ret_idx << PARTITION_SHIFT));
}

int init_partition_pool(void)
{
    sbi_memset((void*)base, 0, PARTITION_SIZE * NUM_PARTITIONS);
    sbi_memset(enclave_partition_pool, -1, sizeof(enclave_partition_pool));
    sbi_memset(mem_regions, 0, (NUM_ENCLAVE + 1) * sizeof(region_t));
    SPIN_LOCK_INIT(&memory_pool_lock);
    return 0;
}
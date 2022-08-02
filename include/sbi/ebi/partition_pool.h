#pragma once

#include <types.h>
#include <memory/memory.h>
#include <sbi/sbi_trap.h>
#include <util/gnu_attribute.h>

// #define POOL_SIZE   0x240000000UL
#define POOL_SIZE   0x2000000UL
#define NUM_PARTITIONS (POOL_SIZE / PARTITION_SIZE)

usize get_pool_base();
void enclave_memory_clear(u64 eid);
void region_update_permission(u64 eid);
void wait_for_compaction(void);
paddr_t alloc_partitions_for_enclave(u64 eid,
	usize number_of_partitions);
void addr_record(paddr_t emod_manager_start_pa_ptr,
	paddr_t umode_pool_pa_aligned_ptr);
int init_partition_pool(void);

__unused void stop_other_harts();
__unused void resume_other_harts();
__unused void dump_partition_ownership();
__unused void dump_region();
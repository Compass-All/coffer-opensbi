#pragma once

#include <types.h>
#include <memory/memory.h>
#include <sbi/sbi_trap.h>

void enclave_memory_init(u64 eid);
paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions);
void partition_update_permission(u64 eid);
int init_partition_pool(void);
int ebi_mem_alloc_handler(struct sbi_trap_regs *regs);
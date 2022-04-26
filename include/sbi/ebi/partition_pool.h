#pragma once

#include <types.h>
#include <memory/memory.h>
#include <sbi/sbi_trap.h>

paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions);
void partition_grant_permission(u64 eid);
int init_partition_pool(void);
int ebi_mem_alloc_handler(struct sbi_trap_regs *regs);
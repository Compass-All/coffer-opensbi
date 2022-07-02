#ifndef EBI_MEMNGR_H
#define EBI_MEMNGR_H

#include <sbi/sbi_trap.h>
#include <types.h>

paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions);
int ebi_mem_alloc_handler(struct sbi_trap_regs *regs);
int ebi_addr_record_handler(struct sbi_trap_regs *regs);

#endif // !EBI_MEMNGR_H